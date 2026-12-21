module;

#include "stdafx.h"
#ifdef DEBUG
#include "FixSettings.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#include "MouseInput.hpp"

#pragma comment(lib, "version.lib")
#endif

export module DeveloperOverlay;

#ifdef DEBUG
// Debug tools: the free camera and the debug menu. When the scene's current camera sets up the view for drawing, its
// world transform is read once per frame; while the camera flies, that read gives the flown transform instead until the
// frame is shown, so the view, the projection's frustum and the sky follow it while the game's camera, its logic and
// its sound keep their own.
namespace OverdoseDebug
{
    using asi_debug::Vector;

    SafetyHookMid CameraHook, TransformHook, KeyboardHook;
    uint8_t** Scene = nullptr;                  // the scene: +108 its current camera, +0x114 its time multiplier
    uintptr_t TransformReturn = 0;
    float* (__thiscall* Transform)(uint8_t*, float*) = nullptr;
    void(__thiscall* SetTimeMultiplier)(uint8_t*, float) = nullptr;
    uint8_t* Flying = nullptr;                  // the camera that gives the flown transform until the frame is shown
    float Flown[16]{};

    // The current camera sets up the view: the free camera from its transform (rows: right, up, forward, position)
    void Camera(SafetyHookContext& regs)
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        const auto camera = reinterpret_cast<uint8_t*>(regs.ecx);
        const auto scene = *Scene;
        if (!scene || camera != *reinterpret_cast<uint8_t**>(scene + 108))
            return;
        Flying = nullptr;
        float m[16]{};
        Transform(camera, m);
        const Vector right{ m[0], m[1], m[2] }, up{ m[4], m[5], m[6] }, forward{ m[8], m[9], m[10] };
        Vector eye{ m[12], m[13], m[14] };
        Vector f = forward;
        Vector world{ 0, 1, 0 };
        if (!asi_debug::FreeCamera::Update(dt, eye, f, world))
            return;

        // The same handedness as the game's camera
        const float rightSign = world.Cross(forward).Dot(right) < 0.0f ? -1.0f : 1.0f;
        const float upSign = forward.Cross(right).Dot(up) < 0.0f ? -1.0f : 1.0f;
        f = f.Normalized();
        const auto r = world.Cross(f).Normalized() * rightSign;
        const auto u = f.Cross(r) * upSign;
        std::memcpy(Flown, m, sizeof(Flown));
        const Vector rows[4]{ r, u, f, eye };
        for (int i = 0; i < 4; ++i)
        {
            Flown[i * 4 + 0] = rows[i].x;
            Flown[i * 4 + 1] = rows[i].y;
            Flown[i * 4 + 2] = rows[i].z;
        }
        Flying = camera;
    }

    // The frame was shown: the camera's transform is the game's again
    void Frame()
    {
        Flying = nullptr;
    }

    void Install()
    {
        auto scene = hook::pattern("8B 0D ? ? ? ? 8B 49 6C 83 EC 40 8D 04 24 50 E8");
        Scene = *scene.get_first<uint8_t**>(2);
        CameraHook = safetyhook::create_mid(hook::get_pattern("81 EC F0 00 00 00 8B 15 ? ? ? ? 56 57 8B F1 8B 86 BC 00 00 00 8B 8E B8 00 00 00 6A FF"), Camera);

        // An entity's world transform: the flown one for the flying camera
        auto transform = hook::pattern("8B 49 3C 85 C9 74 05 E9 ? ? ? ? 8B 15 ? ? ? ? 8B 44 24 04 8B C8 89 11 8B 15 ? ? ? ? 89 51 04 8B 15 ? ? ? ? 89 51 08 8B 15 ? ? ? ? 89 51 0C 8B 15 ? ? ? ? 8D 48 10 89 11 8B 15 ? ? ? ? 89 51 04 8B 15 ? ? ? ? 89 51 08 8B 15 ? ? ? ? 89 51 0C 8B 15 ? ? ? ? 8D 48 20 89 11 8B 15 ? ? ? ? 89 51 04 8B 15 ? ? ? ? 89 51 08 8B 15 ? ? ? ? 89 51 0C 8B 0D ? ? ? ? 83 C0 30 89 08 8B 15 ? ? ? ? 89 50 04 8B 0D ? ? ? ? 89 48 08 8B 15 ? ? ? ? 89 50 0C C2 04 00");
        Transform = reinterpret_cast<decltype(Transform)>(transform.get_first());
        TransformReturn = reinterpret_cast<uintptr_t>(transform.get_first(167));
        TransformHook = safetyhook::create_mid(transform.get_first(), [](SafetyHookContext& regs)
        {
            if (!Flying || regs.ecx != reinterpret_cast<uintptr_t>(Flying))
                return;
            const auto out = *reinterpret_cast<float**>(regs.esp + 4);
            std::memcpy(out, Flown, sizeof(Flown));
            regs.eax = reinterpret_cast<uintptr_t>(out + 12);
            regs.eip = TransformReturn;
        });

        // The keyboard state right after the game read it: cleared while the free camera flies
        KeyboardHook = safetyhook::create_mid(hook::get_pattern("8A 86 00 02 00 00 84 C0 74 25 8A 86 38 01 00 00"), [](SafetyHookContext& regs)
        {
            if (asi_debug::FreeCamera::BlocksGameInput())
                std::memset(reinterpret_cast<void*>(regs.esi), 0, 512);
        });
        OverdoseMouse::blockedMovement = [](LONG x, LONG y)
        {
            if (asi_debug::FreeCamera::Active())
                asi_debug::FreeCamera::AddMouse(x, y);
        };

        // The scene's time multiplier, which the game's own slow motion sets too
        SetTimeMultiplier = reinterpret_cast<decltype(SetTimeMultiplier)>(hook::get_pattern("A1 ? ? ? ? 56 50 8D B1 14 01 00 00 56 6A 0A E8"));
        asi_debug::Menu::SetSpeed({ []()
        {
            const auto scene = *Scene;
            return scene ? *reinterpret_cast<float*>(scene + 0x114) : 1.0f;
        }, [](float speed)
        {
            if (const auto scene = *Scene)
                SetTimeMultiplier(scene, std::clamp(speed, 0.1f, 4.0f));
        } });
        asi_debug::FreeCamera::rightHanded = false;
        asi_debug::FreeCamera::speed = 10.0f;
        asi_debug::FreeCamera::maxSpeed = 100.0f;
        asi_debug::AddMenuPage();
    }
}
#endif

export namespace OverdoseOverlay
{
#ifdef DEBUG
    inline asi_overlay::D3D9Overlay Overlay;
    inline IDirect3DDevice9* CurrentDevice = nullptr;
    inline bool HotkeyDown = false;

    inline HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    inline std::string BuildTime()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(ThisModule(), path, DWORD(std::size(path)));
        DWORD ignored = 0;
        const auto size = GetFileVersionInfoSizeW(path, &ignored);
        std::vector<uint8_t> data(size);
        if (!size || !GetFileVersionInfoW(path, 0, size, data.data()))
            return "Unknown";
        wchar_t* value = nullptr;
        UINT length = 0;
        if (!VerQueryValueW(data.data(), L"\\StringFileInfo\\040004b0\\BuildTimeUtc", reinterpret_cast<void**>(&value), &length) || !value)
            return "Unknown";
        return asi_settings::text::Narrow(value);
    }

    inline bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        // The hotkey itself is read at the frame boundary: the game's DirectInput keyboard can take the key messages
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            result = 0;
            return true;
        }
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
        return false;
    }

    inline bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    inline void Keyboard(HWND window)
    {
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down && !HotkeyDown)
            Overlay.SetOpen(!Overlay.IsOpen());
        HotkeyDown = down;
    }

    inline void BeforeReset(IDirect3DDevice9* device)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
    }

    inline void Present(IDirect3DDevice9* device, HWND window)
    {
        if (!device)
            return;
        static const bool page = []()
        {
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 9");
                IDirect3DSurface9* surface = nullptr;
                if (CurrentDevice && SUCCEEDED(CurrentDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
                {
                    D3DSURFACE_DESC desc{};
                    surface->GetDesc(&desc);
                    surface->Release();
                    ui.Value("Resolution", std::to_string(desc.Width) + " x " + std::to_string(desc.Height));
                }
            });
            OverdoseDebug::Install();
            return true;
        }();
        Keyboard(window);
        OverdoseDebug::Frame();
        asi_debug::FreeCamera::window = window;
        CurrentDevice = device;
        Overlay.Present(device, ThisModule());
    }
#else
    inline bool BlocksInput()
    {
        return false;
    }
#endif
}

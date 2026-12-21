module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

import ComVars;

// Debug tools: the free camera and the debug menu. The world is drawn from its views; a view starts with the camera's
// object matrix (x, y, z axes and position rows; z up, the camera looks down -y). The flown camera is put in the main
// view for the drawing and the game's own put back after it, so nothing of the game sees it.
namespace KongDebug
{
    using asi_debug::Vector;

    SafetyHookInline RenderHook;
    SafetyHookMid SpeedHook;
    std::atomic<float> Speed{ 1.0f };
    uint8_t*** MainActors = nullptr;        // the game's main actors; the first is the player
    void(__cdecl* SetPosition)(uint8_t* object, const Vector* position) = nullptr;

    // The object's world matrix (its position in the last row)
    inline float* Matrix(uint8_t* object)
    {
        return *reinterpret_cast<float**>(object + 12);
    }

    inline uint8_t* Player()
    {
        return *MainActors ? (*MainActors)[0] : nullptr;
    }

    void __cdecl Render(uint8_t* world, void* display)
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        const auto views = world ? *reinterpret_cast<float**>(world + 112) : nullptr;
        if (!views || !*reinterpret_cast<uint32_t*>(world + 4))
            return RenderHook.ccall(world, display);

        auto m = views;
        Vector eye{ m[12], m[13], m[14] };
        Vector forward{ -m[4], -m[5], -m[6] };
        Vector up{ 0, 0, 1 };
        if (!asi_debug::FreeCamera::Update(dt, eye, forward, up))
            return RenderHook.ccall(world, display);

        float saved[15];
        std::memcpy(saved, m, sizeof(saved));
        const auto y = Vector{ -forward.x, -forward.y, -forward.z }.Normalized();
        const auto x = y.Cross(Vector{ 0, 0, 1 }).Normalized();
        const auto z = x.Cross(y);
        m[0] = x.x; m[1] = x.y; m[2] = x.z;
        m[4] = y.x; m[5] = y.y; m[6] = y.z;
        m[8] = z.x; m[9] = z.y; m[10] = z.z;
        m[12] = eye.x; m[13] = eye.y; m[14] = eye.z;
        RenderHook.ccall(world, display);
        std::memcpy(m, saved, sizeof(saved));
    }

    void Install()
    {
        if (!Screen.bSignatureEdition)
            RenderHook = safetyhook::create_inline(hook::pattern("55 8B EC 81 EC B0 00 00 00 E8 ? ? ? ? 89 45 C8 8B 4D C8 E8").get_first(), Render);
        else
            RenderHook = safetyhook::create_inline(hook::pattern("55 8B EC 81 EC A0 00 00 00 8B 45 0C 8B 88 ? ? ? ? 89 4D AC").get_first(), Render);

        // The game time of a frame, after the game's own speed factor
        auto step = hook::pattern("D9 1D ? ? ? ? 8B 0D ? ? ? ? 89 0D ? ? ? ? DD D8");
        static auto time = *step.get_first<float*>(8);
        SpeedHook = safetyhook::create_mid(step.get_first(6), [](SafetyHookContext&)
        {
            *time *= Speed.load();
        });
        // The player is placed as the game's scripts place objects: physics and animation follow the new position
        MainActors = *hook::get_pattern<uint8_t***>("55 8B EC 8B 45 08 8B 0D ? ? ? ? 8B 04 81 5D C3", 8);
        SetPosition = reinterpret_cast<decltype(SetPosition)>(hook::get_pattern("55 8B EC 51 8B 45 08 8B 08 81 E1 00 00 40 00 89 4D FC 74 15 "
            "6A 01 8B 55 08 8B 42 0C 50 8B 4D 08 51 E8 ? ? ? ? 83 C4 0C 8B 55 0C 52 8B 45 08 50 E8 ? ? ? ? 83 C4 08 83 7D FC 00 74 0C "
            "8B 4D 08 51 E8 ? ? ? ? 83 C4 04 BA 01 00 00 00"));
        asi_debug::Menu::SetTeleport({ [](Vector& position)
        {
            const auto player = Player();
            if (!player || !Matrix(player))
                return false;
            const auto m = Matrix(player);
            position = { m[12], m[13], m[14] };
            return true;
        }, [](const Vector& position)
        {
            if (const auto player = Player())
                SetPosition(player, &position);
        } });
        asi_debug::Menu::SetSpeed({ []() { return Speed.load(); }, [](float speed) { Speed = std::clamp(speed, 0.1f, 4.0f); } });

        asi_debug::FreeCamera::speed = 8.0f;
        asi_debug::FreeCamera::maxSpeed = 200.0f;
        asi_debug::AddMenuPage();
    }

    bool BlocksGameInput()
    {
        return asi_debug::FreeCamera::BlocksGameInput();
    }
}

// Ctrl+F10 overlay
export namespace KongOverlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    bool HotkeyDown = false;

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    std::string BuildTime()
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

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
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

    bool BlocksInput()
    {
        return WFP::DeveloperOverlay && Overlay.BlocksInput();
    }

    // The overlay or the free camera has the keyboard, mouse and pad
    bool BlocksGameInput()
    {
        return BlocksInput() || KongDebug::BlocksGameInput();
    }

    void Keyboard(HWND window)
    {
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down && !HotkeyDown)
            Overlay.SetOpen(!Overlay.IsOpen());
        HotkeyDown = down;
    }

    void BeforeReset(IDirect3DDevice9* device)
    {
        if (WFP::DeveloperOverlay && device == CurrentDevice)
            Overlay.BeforeReset();
    }

    void Present(IDirect3DDevice9* device, HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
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
            return true;
        }();
        Keyboard(window);
        static PadInput::ActivePad controller;
        XINPUT_STATE pad{};
        if (window && GetForegroundWindow() == window)
            controller.Read(pad);
        else
            controller.Reset();
        PadInput::ToOverlay(Overlay, pad.Gamepad);
        CurrentDevice = device;
        asi_debug::FreeCamera::window = window;
        Overlay.Present(device, ThisModule());
    }

    // The game reads keyboard and mouse through DirectInput; nothing reaches it while the overlay has input
    SafetyHookInline DeviceStateHook{};
    SafetyHookInline DeviceDataHook{};
    SafetyHookInline CreateDeviceHook{};
    HRESULT(WINAPI* NativeInputCreate)(HINSTANCE, DWORD, const IID*, void**, void*) = nullptr;

    HRESULT WINAPI DeviceState(void* device, DWORD size, void* data)
    {
        const auto result = DeviceStateHook.stdcall<HRESULT>(device, size, data);
        if (SUCCEEDED(result) && data && BlocksInput())
            std::memset(data, 0, size);
        return result;
    }

    HRESULT WINAPI DeviceData(void* device, DWORD size, void* data, DWORD* count, DWORD flags)
    {
        const auto result = DeviceDataHook.stdcall<HRESULT>(device, size, data, count, flags);
        if (SUCCEEDED(result) && count && BlocksInput())
            *count = 0;
        return result;
    }

    HRESULT WINAPI CreateInputDevice(void* input, const GUID* guid, void** device, void* outer)
    {
        const auto result = CreateDeviceHook.stdcall<HRESULT>(input, guid, device, outer);
        if (SUCCEEDED(result) && device && *device && !DeviceStateHook)
        {
            auto table = *reinterpret_cast<void***>(*device);
            DeviceStateHook = safetyhook::create_inline(table[9], DeviceState);
            DeviceDataHook = safetyhook::create_inline(table[10], DeviceData);
        }
        return result;
    }

    HRESULT WINAPI InputCreate(HINSTANCE instance, DWORD version, const IID* iid, void** output, void* outer)
    {
        const auto result = NativeInputCreate(instance, version, iid, output, outer);
        if (SUCCEEDED(result) && output && *output && !CreateDeviceHook)
            CreateDeviceHook = safetyhook::create_inline((*reinterpret_cast<void***>(*output))[3], CreateInputDevice);
        return result;
    }

    // The game's keyboard and mouse read, right after both states came from DirectInput: the keyboard state (esi) and
    // the mouse state on the stack are cleared while the free camera flies; its mouse movement turns the camera
    SafetyHookMid ReadHook{};
    void GameRead(SafetyHookContext& ctx)
    {
        if (!asi_debug::FreeCamera::Active())
            return;
        const auto mouse = reinterpret_cast<LONG*>(ctx.esp + 0x18);
        if (!BlocksInput())
            asi_debug::FreeCamera::AddMouse(mouse[0], mouse[1]);
        if (!KongDebug::BlocksGameInput())
            return;
        std::memset(mouse, 0, 5 * sizeof(LONG));
        std::memset(reinterpret_cast<void*>(ctx.esi), 0, 256);
    }

    void InitInput()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        KongDebug::Install();
        ReadHook = safetyhook::create_mid(hook::get_pattern("56 68 00 01 00 00 50 FF 52 24 8B F8 81 FF 1E 00 07 80", 10), GameRead);
        NativeInputCreate = reinterpret_cast<decltype(NativeInputCreate)>(GetProcAddress(GetModuleHandleW(L"dinput8.dll"), "DirectInput8Create"));
        if (NativeInputCreate)
            IATHook::Replace(GetModuleHandleW(nullptr), "DINPUT8.DLL", std::forward_as_tuple("DirectInput8Create", InputCreate));
    }
}

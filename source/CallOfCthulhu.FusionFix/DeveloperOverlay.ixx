module;

#include <stdafx.h>
#include <d3d9.h>
#include "FixSettings.hpp"

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

export module DeveloperOverlay;

// Debug menu and free camera (Debug builds). The camera manager's current camera (+20) builds its view matrix (+276,
// right-handed look-at, z up) from its eye (+4), direction (+16) and up (+40); its frustum is then taken from that
// matrix. While flying the matrix is rebuilt from the free camera right after, so the camera's own eye and direction
// stay the game's. Changes to the world from the menu are queued and made at the start of the game's frame.

#pragma comment(lib, "version.lib")

export namespace CoCOverlay
{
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

    inline bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    namespace Debug
    {
        using asi_debug::Vector;

        inline SafetyHookInline BuildViewHook, TimeScaleHook;
        inline SafetyHookMid KeyboardHook, MouseHook;
        inline uintptr_t(__cdecl* CameraManager)() = nullptr;
        inline uintptr_t(__cdecl* GameTimers)() = nullptr;
        inline uintptr_t(__cdecl* Player)() = nullptr;
        inline void(__cdecl* TeleportPlayer)(float, float, float, float, const float*, bool) = nullptr;

        constexpr uint32_t CurrentCamera = 20;
        constexpr uint32_t CameraEye = 4;
        constexpr uint32_t CameraDirection = 16;
        constexpr uint32_t CameraView = 276;
        constexpr uint32_t PlayerPosition = 64;
        constexpr uint32_t PlayerRotation = 160;    // a quaternion
        constexpr uint32_t KeyboardState = 0x220;
        constexpr uint32_t MouseState = 0x220;

        inline std::mutex Mutex;
        inline std::optional<Vector> PendingTeleport;
        inline bool PendingSpeed = false;
        inline float Speed = 1.0f;
        inline float GameScale = 1.0f;  // the game's own slow motion, kept under the menu's speed

        inline int __fastcall BuildView(uintptr_t camera, void*)
        {
            const auto result = BuildViewHook.thiscall<int>(camera);
            if (camera != *reinterpret_cast<uintptr_t*>(CameraManager() + CurrentCamera))
                return result;
            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart && !Overlay.BlocksInput() ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            Vector position = *reinterpret_cast<Vector*>(camera + CameraEye);
            Vector forward = *reinterpret_cast<Vector*>(camera + CameraDirection);
            Vector up{ 0, 0, 1 };
            if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
                return result;
            // Look-at, right-handed: the camera looks down -z
            const auto z = (forward * -1.0f).Normalized();
            const auto x = up.Cross(z).Normalized();
            const auto y = z.Cross(x);
            const float view[16]{ x.x, y.x, z.x, 0, x.y, y.y, z.y, 0, x.z, y.z, z.z, 0,
                -x.Dot(position), -y.Dot(position), -z.Dot(position), 1 };
            std::copy(std::begin(view), std::end(view), *reinterpret_cast<float**>(camera + CameraView));
            return result;
        }

        // The game sets one scale on its game clocks (not the real-time ones) for its slow motion effects
        inline void __fastcall SetTimeScale(uintptr_t timers, void*, float scale)
        {
            GameScale = scale;
            TimeScaleHook.thiscall(timers, scale * Speed);
        }

        // The scripts' player teleport: it sends the player's controller a move and a turn, here the turn it already has
        inline void Frame()
        {
            std::optional<Vector> teleport;
            bool speed = false;
            {
                std::lock_guard lock(Mutex);
                teleport.swap(PendingTeleport);
                std::swap(speed, PendingSpeed);
            }
            if (speed)
                TimeScaleHook.thiscall(GameTimers(), GameScale * Speed);
            if (teleport)
            {
                const auto rotation = reinterpret_cast<const float*>(Player() + PlayerRotation);
                const float target[3]{ teleport->x, teleport->y, teleport->z };
                TeleportPlayer(rotation[0], rotation[1], rotation[2], rotation[3], target, false);
            }
        }

        inline void Install()
        {
            auto update = hook::pattern("E8 ? ? ? ? 8B C8 E8 ? ? ? ? 8B C8 E8 ? ? ? ? 8B 96 58 01 00 00");
            CameraManager = injector::GetBranchDestination(update.get_first(0)).get<std::remove_pointer_t<decltype(CameraManager)>>();
            BuildViewHook = safetyhook::create_inline(hook::get_pattern("83 EC 7C 53 56 8B F1 8B 8E 20 01 00 00 85 C9 57 74"), BuildView);

            KeyboardHook = safetyhook::create_mid(hook::get_pattern("55 68 00 01 00 00 50 FF 52 24 85 C0 7D 36", 10), [](SafetyHookContext& regs)
            {
                if (BlocksInput())
                    std::memset(reinterpret_cast<uint8_t*>(regs.ebx + KeyboardState), 0, 256);
            });
            MouseHook = safetyhook::create_mid(hook::get_pattern("57 6A 10 50 FF 51 24 85 C0 7D 2E", 7), [](SafetyHookContext& regs)
            {
                auto& mouse = *reinterpret_cast<DIMOUSESTATE*>(regs.esi + MouseState);
                if (int32_t(regs.eax) >= 0 && asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
                    asi_debug::FreeCamera::AddMouse(mouse.lX, mouse.lY);
                if (BlocksInput())
                    mouse = {};
            });

            auto teleport = hook::pattern("83 EC 6C 8D 4C 24 10 E8 ? ? ? ? E8 ? ? ? ? 8B C8 E8");
            TeleportPlayer = teleport.get_first<std::remove_pointer_t<decltype(TeleportPlayer)>>();
            Player = injector::GetBranchDestination(teleport.get_first(12)).get<std::remove_pointer_t<decltype(Player)>>();
            asi_debug::Menu::SetTeleport({ [](Vector& position)
            {
                position = *reinterpret_cast<Vector*>(Player() + PlayerPosition);
                return true;
            }, [](const Vector& position)
            {
                std::lock_guard lock(Mutex);
                PendingTeleport = position;
            } });

            auto timers = hook::pattern("68 00 00 80 3F E8 ? ? ? ? 8B C8 E8 ? ? ? ? 80 7E 04 00 74 14");
            GameTimers = injector::GetBranchDestination(timers.get_first(5)).get<std::remove_pointer_t<decltype(GameTimers)>>();
            TimeScaleHook = safetyhook::create_inline(hook::get_pattern("53 8B 5C 24 08 56 57 33 F6 8D 79 0C"), SetTimeScale);
            asi_debug::Menu::SetSpeed({ []() { return Speed; }, [](float speed)
            {
                std::lock_guard lock(Mutex);
                // A zero step turns the player's position into NaN: the slowest is a tenth
                Speed = std::clamp(speed, 0.1f, 4.0f);
                PendingSpeed = true;
            } });

            asi_debug::FreeCamera::rightHanded = true;
            asi_debug::FreeCamera::speed = 300.0f;
            asi_debug::FreeCamera::maxSpeed = 3000.0f;
            asi_debug::AddMenuPage();
            WFP::onGameProcessEvent() += []() { Frame(); };
        }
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
        asi_debug::FreeCamera::window = window;
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }
}

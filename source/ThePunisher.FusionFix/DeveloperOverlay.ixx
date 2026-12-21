module;

#include <stdafx.h>
#include "MouseInput.hpp"
#include "Shared/CursorConfinement.hpp"
#include "Shared/D3D8Compatibility.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

// Debug menu and free camera (Debug builds). Each render frame copies the player camera's position and rotation
// (rows right, up, forward; left-handed, y up) into two globals that the world view is then built from. While flying
// the copies get the free camera instead; the camera itself is untouched. Menu changes to the world are made there
// too, on the game's thread.

import Window;

export namespace PunisherOverlay
{
    inline asi_overlay::D3D9Overlay Overlay;
    inline IDirect3DDevice9* CurrentDevice = nullptr;
    inline LONG HotkeyDown = 0, HotkeyRequested = 0;
    inline SafetyHookInline CreateDeviceHook, DeviceStateHook, DeviceDataHook;
    inline HRESULT(WINAPI* NativeCreate)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN) = nullptr;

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

    inline bool BlocksInput()
    {
        if constexpr (WFP::DeveloperOverlay)
            return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
        return false;
    }

    namespace Debug
    {
        using asi_debug::Vector;

        inline SafetyHookMid CameraHook;
        inline SafetyHookInline TimeHook;
        inline Vector* CameraPosition = nullptr;
        inline float* CameraRotation = nullptr;     // 3 x 3
        inline float* TimeDivisor = nullptr;        // the frame time is divided by it
        inline uintptr_t* PlayerObject = nullptr;
        inline void* TeleportAction = nullptr;      // the scripts' Teleport action

        constexpr uint32_t ObjectPosition = 28;
        constexpr uint32_t ObjectRotation = 40;

        inline std::mutex Mutex;
        inline std::optional<Vector> PendingTeleport;
        inline std::atomic<float> Speed{ 1.0f };
        inline std::atomic<float> GameDivisor{ 1.0f };  // the scripts' slow motion, kept under the menu's speed

        // A Teleport action with the player as its one target, run as the scripts run it
        inline void Teleport(const Vector& position)
        {
            struct Target { int32_t id, kind; };
            const Target target{ -999, 2 };     // the player object
            alignas(4) uint8_t action[0xAC]{};
            *reinterpret_cast<int16_t*>(action + 96) = 1;
            *reinterpret_cast<const Target**>(action + 100) = &target;
            *reinterpret_cast<Vector*>(action + 124) = position;
            std::memcpy(action + 136, reinterpret_cast<const void*>(*PlayerObject + ObjectRotation), 36);
            reinterpret_cast<void(__thiscall*)(void*)>(TeleportAction)(action);
        }

        inline void Frame()
        {
            std::optional<Vector> teleport;
            {
                std::lock_guard lock(Mutex);
                teleport.swap(PendingTeleport);
            }
            if (teleport && *PlayerObject)
                Teleport(*teleport);

            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart && !Overlay.BlocksInput() ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            Vector position = *CameraPosition;
            Vector forward{ CameraRotation[6], CameraRotation[7], CameraRotation[8] };
            Vector up{ 0, 1, 0 };
            if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
                return;
            const auto z = forward.Normalized();
            const auto x = Vector{ 0, 1, 0 }.Cross(z).Normalized();
            const auto y = z.Cross(x);
            const float rotation[9]{ x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z };
            std::copy(std::begin(rotation), std::end(rotation), CameraRotation);
            *CameraPosition = position;
        }

        inline void __cdecl SetTimeDivisor(float divisor)
        {
            GameDivisor = divisor;
            TimeHook.ccall(divisor / Speed);
        }

        inline void Install()
        {
            // After the copies, before the camera recorder and the view
            auto copies = hook::pattern("8B 08 89 0D ? ? ? ? 8B 50 04 89 15 ? ? ? ? 8B 40 08 A3 ? ? ? ? 8B 8B 00 02 00 00 51 8D 54 24 24 52 E8 ? ? ? ? 8B F0 B9 09 00 00 00 BF ? ? ? ? F3 A5 8B 83 00 02 00 00 50 E8 ? ? ? ? 8B F0 A0 ? ? ? ? 83 C4 14 84 C0");
            CameraPosition = *copies.get_first<Vector*>(4);
            CameraRotation = *copies.get_first<float*>(50);
            CameraHook = safetyhook::create_mid(copies.get_first(70), [](SafetyHookContext&) { Frame(); });

            auto player = hook::pattern("8B 44 24 04 3D 19 FC FF FF 75 06 A1");
            PlayerObject = *player.get_first<uintptr_t*>(12);
            TeleportAction = hook::get_pattern("83 EC 20 53 8B D9 33 C0 66 39 43 60 89 5C 24 04");
            asi_debug::Menu::SetTeleport({ [](Vector& position)
            {
                if (!*PlayerObject)
                    return false;
                position = *reinterpret_cast<Vector*>(*PlayerObject + ObjectPosition);
                return true;
            }, [](const Vector& position)
            {
                std::lock_guard lock(Mutex);
                PendingTeleport = position;
            } });

            auto time = hook::pattern("8B 44 24 04 A3 ? ? ? ? C3 CC CC CC CC CC CC D9 05");
            TimeDivisor = *time.get_first<float*>(5);
            TimeHook = safetyhook::create_inline(time.get_first(), SetTimeDivisor);
            asi_debug::Menu::SetSpeed({ []() { return Speed.load(); }, [](float speed)
            {
                // A zero step stalls the world's physics: the slowest is a tenth
                Speed = std::clamp(speed, 0.1f, 4.0f);
                *TimeDivisor = GameDivisor / Speed;
            } });

            PunisherMouse::look = [](LONG x, LONG y)
            {
                if (asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
                    asi_debug::FreeCamera::AddMouse(x, y);
            };
            asi_debug::FreeCamera::rightHanded = false;
            asi_debug::FreeCamera::speed = 5.0f;
            asi_debug::FreeCamera::maxSpeed = 100.0f;
            asi_debug::AddMenuPage();
        }
    }

    inline bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if (message == WM_KILLFOCUS || (message == WM_ACTIVATEAPP && !wParam))
            PunisherMouse::Suspend(true);
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            if (message == WM_KEYUP || message == WM_SYSKEYUP)
                InterlockedExchange(&HotkeyDown, 0);
            else if (!(lParam & (1u << 30)) && GetForegroundWindow() == window &&
                !InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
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

    inline void Keyboard(HWND window)
    {
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down)
        {
            if (!InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
        }
        else
            InterlockedExchange(&HotkeyDown, 0);
        if (InterlockedExchange(&HotkeyRequested, 0) && window && GetForegroundWindow() == window)
            Overlay.SetOpen(!Overlay.IsOpen());
    }

    inline void Frame(IDirect3DDevice9* device)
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
                ui.Value("Graphics API", "Direct3D 8 (through Direct3D 9)");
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
        Keyboard(PunisherWindow::Window);
        asi_debug::FreeCamera::window = PunisherWindow::Window;
        CurrentDevice = device;
        Overlay.Present(device, ThisModule());
        CursorConfinement::Suspend(BlocksInput());
    }

    // The game reads keyboard and mouse through DirectInput; nothing reaches it while the overlay has input.
    inline HRESULT WINAPI DeviceState(void* device, DWORD size, void* data)
    {
        const auto result = DeviceStateHook.stdcall<HRESULT>(device, size, data);
        if (SUCCEEDED(result) && data && BlocksInput())
            std::memset(data, 0, size);
        return result;
    }

    inline HRESULT WINAPI DeviceData(void* device, DWORD size, void* data, DWORD* count, DWORD flags)
    {
        const auto result = DeviceDataHook.stdcall<HRESULT>(device, size, data, count, flags);
        if (SUCCEEDED(result) && count && BlocksInput())
            *count = 0;
        return result;
    }

    inline HRESULT WINAPI CreateDevice(void* input, const GUID* guid, void** device, void* outer)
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

    inline HRESULT WINAPI Create(HINSTANCE instance, DWORD version, REFIID iid, LPVOID* output, LPUNKNOWN outer)
    {
        const auto result = NativeCreate(instance, version, iid, output, outer);
        if (SUCCEEDED(result) && output && *output && !CreateDeviceHook)
        {
            auto table = *reinterpret_cast<void***>(*output);
            CreateDeviceHook = safetyhook::create_inline(table[3], CreateDevice);
        }
        return result;
    }

    inline void Init()
    {
        PunisherMouse::Install(BlocksInput);
        PunisherWindow::WindowChanged = PunisherMouse::SetWindow;
        PunisherWindow::Message = Message;
        if constexpr (WFP::DeveloperOverlay)
        {
            auto original = IATHook::Replace(GetModuleHandleW(nullptr), "DINPUT8.dll", std::forward_as_tuple("DirectInput8Create", Create));
            NativeCreate = reinterpret_cast<decltype(NativeCreate)>(original.at("DirectInput8Create").get());
            D3D8Compatibility::BeforeReset = []() { Overlay.BeforeReset(); };
            D3D8Compatibility::Frame = Frame;
            Debug::Install();
        }
    }
}


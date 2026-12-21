module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include <atomic>
#include <mutex>
#include <optional>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

export namespace USMOverlay
{
    inline asi_overlay::D3D9Overlay Overlay;
    inline SafetyHookInline ActionHook, MouseHook;
    inline IDirect3DDevice9* Device = nullptr;
    inline LONG HotkeyDown = 0, Requested = 0;

    inline HMODULE Module()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Module), &module);
        return module;
    }

    inline std::string BuildTime()
    {
        const auto module = Module();
        if (!module)
            return "Unknown";
        std::wstring path(32768, L'\0');
        const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (!length || length >= path.size())
            return "Unknown";
        DWORD ignored = 0;
        const auto size = GetFileVersionInfoSizeW(path.data(), &ignored);
        std::vector<uint8_t> data(size);
        if (!size || !GetFileVersionInfoW(path.data(), 0, size, data.data()))
            return "Unknown";
        wchar_t* value = nullptr;
        UINT valueLength = 0;
        if (!VerQueryValueW(data.data(), L"\\StringFileInfo\\040004b0\\BuildTimeUtc", reinterpret_cast<void**>(&value), &valueLength) || !value)
            return "Unknown";
        return asi_settings::text::Narrow(value);
    }

    inline bool Message(HWND window, UINT message, WPARAM key, LPARAM parameter, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            key == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            if (message == WM_KEYUP || message == WM_SYSKEYUP)
                InterlockedExchange(&HotkeyDown, 0);
            else if (!(parameter & (1u << 30)) && GetForegroundWindow() == window &&
                !InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&Requested, 1);
            result = 0;
            return true;
        }
        if (message == WM_KILLFOCUS || (message == WM_ACTIVATEAPP && !key))
        {
            InterlockedExchange(&Requested, 0);
            InterlockedExchange(&HotkeyDown, 0);
        }
        if (Overlay.Message(window, message, key, parameter, result))
            return true;
#ifdef ASI_OVERLAY
        asi_debug::FreeCamera::window = window;
        if (asi_debug::FreeCamera::Message(message, key, parameter))
        {
            result = 0;
            return true;
        }
#endif
        return false;
    }

    // The game ignores its controls while the overlay takes input or the free camera flies
    inline bool BlocksGameInput()
    {
#ifdef ASI_OVERLAY
        if (asi_debug::FreeCamera::BlocksGameInput())
            return true;
#endif
        return Overlay.BlocksInput();
    }

    // Free camera and debug menu (Debug builds). The camera hands the geometry pipe its eye, target and up vectors
    // (Y up, left-handed) once per frame; flying passes its own instead. The frame's time step is scaled for the menu's
    // game speed, and a teleport waits for the start of the next frame.
    namespace Debug
    {
#ifdef ASI_OVERLAY
        struct Vec3
        {
            float x, y, z;
        };

        std::atomic<float> Speed{ 1.0f };
        uintptr_t* World = nullptr;
        uintptr_t* Handles = nullptr;
        int(__cdecl* Teleport)(uintptr_t, const Vec3*, bool) = nullptr;
        std::mutex TeleportMutex;
        std::optional<Vec3> PendingTeleport;
        Vec3 Eye{}, Target{}, Up{};

        // The hero entity, or 0 between levels
        uintptr_t Hero()
        {
            const auto world = *World;
            if (!world)
                return 0;
            const auto heroes = *reinterpret_cast<uintptr_t*>(world + 0x230);
            if (!heroes)
                return 0;
            const auto handle = *reinterpret_cast<uint32_t*>(heroes + 0x1C);
            const auto index = handle & 0x3FFF;
            if (!handle || index >= 0x2800)
                return 0;
            const auto entry = *Handles + index * 8;
            return *reinterpret_cast<uint32_t*>(entry + 4) == handle ? *reinterpret_cast<uintptr_t*>(entry) : 0;
        }

        void Camera(uintptr_t stack)
        {
            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            auto arguments = reinterpret_cast<Vec3**>(stack);
            const auto& eye = *arguments[0];
            const auto& target = *arguments[1];
            asi_debug::Vector position{ eye.x, eye.y, eye.z };
            asi_debug::Vector forward{ target.x - eye.x, target.y - eye.y, target.z - eye.z };
            asi_debug::Vector up{ 0.0f, 1.0f, 0.0f };
            if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
                return;
            Eye = { position.x, position.y, position.z };
            Target = { position.x + forward.x, position.y + forward.y, position.z + forward.z };
            Up = { up.x, up.y, up.z };
            arguments[0] = &Eye;
            arguments[1] = &Target;
            arguments[2] = &Up;
        }

        void Frame(float* step)
        {
            if (*step > 0.0f)
                *step *= Speed.load();
            std::optional<Vec3> position;
            {
                const std::lock_guard lock(TeleportMutex);
                position = std::exchange(PendingTeleport, std::nullopt);
            }
            if (position)
            {
                if (const auto hero = Hero())
                    Teleport(hero, &*position, false);
            }
        }
#endif

        // The game's DirectInput mouse, right after it is read
        void Mouse(DIMOUSESTATE* state)
        {
#ifdef ASI_OVERLAY
            if (asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
                asi_debug::FreeCamera::AddMouse(state->lX, state->lY);
            if (asi_debug::FreeCamera::BlocksGameInput())
                *state = {};
#endif
        }

        void Init()
        {
#ifdef ASI_OVERLAY
            // The cameras' look-at that sets the world-to-view transform (eye, target, up)
            auto pattern = hook::pattern("8B 44 24 0C 8B 4C 24 08 8B 54 24 04 83 EC 40 50 51 52 8D 44 24 0C 50 E8 ? ? ? ? 8D 4C 24 10 51 6A 00 E8");
            static auto CameraHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Camera(regs.esp + 4);
            });
            // The mouse state the input manager has just read (zeroed when the device could not be read)
            pattern = hook::pattern("89 50 10 80 3B 00 74 ? 39 3E 75");
            static auto MouseHook = safetyhook::create_mid(pattern.get_first(3), [](SafetyHookContext& regs)
            {
                Mouse(reinterpret_cast<DIMOUSESTATE*>(regs.ebx + 0x4C4));
            });
            // The main loop's time step, before the frame's update
            pattern = hook::pattern("8B 4C 24 08 8B D1 89 0D ? ? ? ? 89 15 ? ? ? ? E8");
            static auto FrameHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                Frame(reinterpret_cast<float*>(regs.esp + 8));
            });
            // Script hero(): the world and its hero
            pattern = hook::pattern("A1 ? ? ? ? 8B 80 30 02 00 00 85 C0 74 05 8B 48 1C EB 02 33 C9");
            World = *pattern.get_first<uintptr_t*>(1);
            // Entity handle lookup
            pattern = hook::pattern("8B 09 85 C9 74 20 8B C1 25 FF 3F 00 00 7C 17 3D 00 28 00 00 7D 10 8B 15");
            Handles = *pattern.get_first<uintptr_t*>(24);
            // Script teleport_to_point(): moves an entity to a point
            pattern = hook::pattern("83 EC 40 53 8B 5C 24 48 8B 43 08 C1 E8 1C A8 01 56 57 74 09 6A 01 8B CB E8");
            Teleport = reinterpret_cast<decltype(Teleport)>(pattern.get_first());

            asi_debug::FreeCamera::speed = 15.0f;
            asi_debug::FreeCamera::maxSpeed = 300.0f;
            asi_debug::FreeCamera::rightHanded = false;
            asi_debug::Menu::SetTeleport({
                [](asi_debug::Vector& position)
                {
                    const auto hero = Hero();
                    if (!hero)
                        return false;
                    const auto matrix = *reinterpret_cast<const float* const*>(hero + 0x14);
                    position = { matrix[12], matrix[13], matrix[14] };
                    return true;
                },
                [](const asi_debug::Vector& position)
                {
                    const std::lock_guard lock(TeleportMutex);
                    PendingTeleport = Vec3{ position.x, position.y, position.z };
                } });
            asi_debug::Menu::SetSpeed({
                []() { return Speed.load(); },
                [](float speed) { Speed = std::clamp(speed, 0.05f, 4.0f); } });
            asi_debug::AddMenuPage();
#endif
        }
    }

    inline double __fastcall Action(uintptr_t bindings, void*, uint32_t action)
    {
        const auto value = ActionHook.thiscall<double>(bindings, action);
        return BlocksGameInput() ? 0.0 : value;
    }

    inline char __fastcall Mouse(uintptr_t manager, void*, UINT message, WPARAM key, LPARAM parameter)
    {
        if (BlocksGameInput() && ((message >= WM_KEYFIRST && message <= WM_KEYLAST) ||
            (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)))
            return 0;
        return MouseHook.thiscall<char>(manager, message, key, parameter);
    }

    inline void Init()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        auto action = hook::pattern("51 8B 44 24 08 3B 01 72 0A D9 05 ? ? ? ? 59 C2 04 00 D9 05");
        ActionHook = safetyhook::create_inline(action.get_first(), Action);
        auto mouse = hook::pattern("8B 44 24 04 3D 02 02 00 00 77 30 3D 00 02 00 00 73 3E 83 F8 0F");
        MouseHook = safetyhook::create_inline(mouse.get_first(), Mouse);
        Debug::Init();
        asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
        {
            static const auto build = BuildTime();
            ui.Value("Version", rsc_ProductVersion);
            ui.Value("BuildTimeUtc", build.c_str());
            ui.Value("Graphics API", "Direct3D 9");
            IDirect3DSurface9* surface = nullptr;
            if (Device && SUCCEEDED(Device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
            {
                D3DSURFACE_DESC desc{};
                surface->GetDesc(&desc);
                surface->Release();
                ui.Value("Resolution", std::to_string(desc.Width) + " x " + std::to_string(desc.Height));
            }
        });
    }

    inline void Frame(IDirect3DDevice9* device, HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        static PadInput::ActivePad controller;
        if (!device || !window)
        {
            controller.Reset();
            return;
        }
        static const auto module = Module();
        if (Overlay.window && Overlay.window != window)
        {
            Overlay.ShutdownRenderer();
            Overlay.Shutdown();
            controller.Reset();
        }
        if (!Overlay.Initialize(window, module))
            return;
        const bool active = GetForegroundWindow() == window;
        const bool down = active &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down)
        {
            if (!InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&Requested, 1);
        }
        else
            InterlockedExchange(&HotkeyDown, 0);
        const bool toggle = InterlockedExchange(&Requested, 0) && active;
        Device = device;
        if (toggle)
            Overlay.SetOpen(!Overlay.IsOpen());
        XINPUT_STATE state{};
        if (active)
            controller.Read(state);
        else
            controller.Reset();
        PadInput::ToOverlay(Overlay, state.Gamepad);
        if (Overlay.IsOpen())
            Overlay.Present(device, module);
    }
}

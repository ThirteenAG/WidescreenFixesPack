module;

#include "stdafx.h"
#include <d3d9.h>
#include <mutex>
#include "FixSettings.hpp"
#include <numbers>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")


export module DeveloperOverlay;

import ComVars;
import FrameRate;
import Rendering;

export namespace DPLOverlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    SafetyHookInline ResetHook, PresentHook, SwapChainHook;
    thread_local bool Presenting = false;
    std::mutex HotkeyMutex;
    HWND HotkeyWindow = nullptr;
    bool HotkeyFocused = false, HotkeyDown = false, HotkeyRequested = false;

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

    HRESULT WINAPI Reset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
        return ResetHook.unsafe_stdcall<HRESULT>(device, parameters);
    }

    bool ChordDown()
    {
        return (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
    }

    void HotkeyFocus(bool focused)
    {
        HotkeyFocused = focused;
        HotkeyDown = focused && ChordDown();
        HotkeyRequested = false;
    }

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        {
            const std::lock_guard lock(HotkeyMutex);
            if (window == HotkeyWindow)
            {
                if (message == WM_KILLFOCUS || (message == WM_ACTIVATEAPP && !wParam) ||
                    (message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE) || message == WM_NCDESTROY)
                {
                    HotkeyFocus(false);
                    if (message == WM_NCDESTROY)
                        HotkeyWindow = nullptr;
                }
                else if (!HotkeyFocused && (message == WM_SETFOCUS || message == WM_ACTIVATEAPP || message == WM_ACTIVATE))
                    HotkeyFocus(true);
                const bool pressed = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
                const bool released = message == WM_KEYUP || message == WM_SYSKEYUP;
                if (HotkeyFocused && GetForegroundWindow() == window && wParam == VK_F10 && (pressed || released) &&
                    ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
                {
                    if (released)
                        HotkeyDown = false;
                    else if (!(lParam & (1u << 30)) && !std::exchange(HotkeyDown, true))
                        HotkeyRequested = true;
                    result = 0;
                    return true;
                }
            }
        }
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
#ifdef ASI_OVERLAY
        asi_debug::FreeCamera::window = window;
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
#endif
        return false;
    }

    void Keyboard(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        bool toggle;
        {
            const std::lock_guard lock(HotkeyMutex);
            const bool focused = window && GetForegroundWindow() == window;
            if (window != HotkeyWindow || focused != HotkeyFocused)
            {
                HotkeyWindow = window;
                HotkeyFocus(focused);
            }
            const bool down = focused && ChordDown();
            if (down && !HotkeyDown)
                HotkeyRequested = true;
            HotkeyDown = down;
            toggle = std::exchange(HotkeyRequested, false) && focused;
        }
        if (toggle)
            Overlay.SetOpen(!Overlay.IsOpen());
    }

    constexpr wchar_t WindowProperty[] = L"DriverParallelLines.FusionFix.Overlay.Window";
    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto original = reinterpret_cast<WNDPROC>(GetPropW(window, WindowProperty));
        if (!original) return DefWindowProcW(window, message, wParam, lParam);
        LRESULT result = 0;
        if (Message(window, message, wParam, lParam, result)) return result;
        if (message == WM_NCDESTROY) RemovePropW(window, WindowProperty);
        return CallWindowProcW(original, window, message, wParam, lParam);
    }
    void AttachWindow(HWND window)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        if (!window || GetPropW(window, WindowProperty)) return;
        auto original = GetWindowLongPtrW(window, GWLP_WNDPROC);
        if (!original || !SetPropW(window, WindowProperty, reinterpret_cast<HANDLE>(original))) return;
        SetLastError(0);
        if (!SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc)) && GetLastError())
            RemovePropW(window, WindowProperty);
    }

    bool BlocksInput()
    {
        return Overlay.BlocksInput();
    }

    // Free camera and debug menu (Debug builds). The game camera hands the renderer its matrix (rows right, up,
    // back and position; Y up, right-handed, the view looks along -Z) and vertical field of view in
    // radians once per frame; flying replaces both before the renderer gets them. The game's loop runs at a rate the
    // camera sets every frame (base rate times the master speed multiplier); the menu's game speed scales that rate.
    // Time of day goes through the environment's clock setter, as the missions' time of day nodes set it.
    namespace Debug
    {
#ifdef ASI_OVERLAY
        constexpr float Radians = std::numbers::pi_v<float> / 180.0f;
        constexpr size_t EnvironmentClock = 260;     // days, hours, minutes, seconds of the day (float)
        std::atomic<float> Speed{ 1.0f };
        SafetyHookInline LoopRateHook;
        uintptr_t* Environment = nullptr;
        void(__thiscall* SetClock)(uintptr_t, float) = nullptr;
        std::atomic<float> PendingHours{ -1.0f }, CurrentHours{ 0.0f };

        // Hours of the day, or -1 without an environment
        float Hours()
        {
            const auto environment = *Environment;
            if (!environment)
                return -1.0f;
            auto clock = reinterpret_cast<const int32_t*>(environment + EnvironmentClock);
            return float(clock[1] % 24) + float(clock[2]) / 60.0f;
        }

        void __stdcall LoopRate(float rate)
        {
            LoopRateHook.unsafe_stdcall<void>(rate * Speed.load());
        }

        void Camera(float* matrix, float* fov)
        {
            static LARGE_INTEGER frequency{}, last{};
            LARGE_INTEGER now{};
            if (!frequency.QuadPart)
                QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&now);
            const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
            last = now;

            const float hours = PendingHours.exchange(-1.0f);
            if (hours >= 0.0f && *Environment)
                SetClock(*Environment, hours * 3600.0f);
            CurrentHours = std::max(Hours(), 0.0f);

            asi_debug::Vector eye{ matrix[12], matrix[13], matrix[14] };
            asi_debug::Vector forward{ -matrix[8], -matrix[9], -matrix[10] };
            asi_debug::Vector up{ 0.0f, 1.0f, 0.0f };
            float degrees = *fov / Radians;
            if (!asi_debug::FreeCamera::Update(dt, eye, forward, up, &degrees))
                return;
            const auto right = forward.Cross(up).Normalized();
            const float values[16] = {
                right.x, right.y, right.z, 0.0f,
                up.x, up.y, up.z, 0.0f,
                -forward.x, -forward.y, -forward.z, 0.0f,
                eye.x, eye.y, eye.z, 1.0f };
            std::copy(std::begin(values), std::end(values), matrix);
            *fov = degrees * Radians;
        }
#endif

        // Mouse counts of the game's DirectInput mouse, read once per frame
        void Mouse(int x, int y)
        {
#ifdef ASI_OVERLAY
            if (asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
                asi_debug::FreeCamera::AddMouse(x, y);
#endif
        }

        // The game ignores its keyboard, mouse and pad while the free camera flies
        bool BlocksInput()
        {
#ifdef ASI_OVERLAY
            return asi_debug::FreeCamera::BlocksGameInput();
#else
            return false;
#endif
        }

        void Init()
        {
#ifdef ASI_OVERLAY
            onView = Camera;
            // Sets the game loop's rate from the camera's time scale and the master speed multiplier
            auto pattern = hook::pattern("F3 0F 10 44 24 04 F3 0F 59 05 ? ? ? ? 51 8B 0D ? ? ? ? 81 C1 28 01 00 00");
            LoopRateHook = safetyhook::create_inline(pattern.get_first(), LoopRate);
            // The time of day node: the environment and its clock setter
            pattern = hook::pattern("51 8B 0D ? ? ? ? F3 0F 58 C1 F3 0F 11 04 24 E8");
            Environment = *pattern.get_first<uintptr_t*>(3);
            SetClock = reinterpret_cast<decltype(SetClock)>(injector::GetBranchDestination(pattern.get_first(16)).as_int());

            asi_debug::FreeCamera::speed = 15.0f;
            asi_debug::FreeCamera::maxSpeed = 300.0f;
            asi_debug::FreeCamera::rightHanded = true;
            asi_debug::Menu::SetSpeed({
                []() { return Speed.load(); },
                [](float speed) { Speed = std::clamp(speed, 0.0f, 4.0f); } });
            asi_debug::Menu::SetTime({
                []()
                {
                    const float pending = PendingHours.load();
                    return pending >= 0.0f ? pending : CurrentHours.load();
                },
                [](float hours) { PendingHours = std::clamp(hours, 0.0f, 23.99f); } });
            asi_debug::AddMenuPage();
#endif
        }
    }

    void Draw(IDirect3DDevice9* device)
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
                ui.Value("Frame rate", std::to_string(static_cast<int>(std::lround(DPLFrameRate::actualFPS))));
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
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }

    HRESULT WINAPI Present(IDirect3DDevice9* device, const RECT* source, const RECT* destination, HWND window, const RGNDATA* dirty)
    {
        if (device == CurrentDevice)
        {
            DPLFrameRate::Frame(hWnd.get());
            DrawCutsceneBorders(device);
            Draw(device);
        }
        const bool previous = std::exchange(Presenting, true);
        const auto result = PresentHook.unsafe_stdcall<HRESULT>(device, source, destination, window, dirty);
        Presenting = previous;
        return result;
    }

    HRESULT WINAPI SwapChainPresent(IDirect3DSwapChain9* chain, const RECT* source, const RECT* destination,
        HWND window, const RGNDATA* dirty, DWORD flags)
    {
        IDirect3DDevice9* device = nullptr;
        if (!Presenting && SUCCEEDED(chain->GetDevice(&device)))
        {
            if (device == CurrentDevice)
            {
                DPLFrameRate::Frame(hWnd.get());
                DrawCutsceneBorders(device);
                Draw(device);
            }
            device->Release();
        }
        return SwapChainHook.unsafe_stdcall<HRESULT>(chain, source, destination, window, dirty, flags);
    }

    void Attach(IDirect3DDevice9* device)
    {
        if (!device)
            return;
        if (PresentHook)
        {
            CurrentDevice = device;
            return;
        }
        auto table = *reinterpret_cast<void***>(device);
        IDirect3DSwapChain9* chain = nullptr;
        if (FAILED(device->GetSwapChain(0, &chain)))
            return;
        auto chainTable = *reinterpret_cast<void***>(chain);
        if constexpr (WFP::DeveloperOverlay)
            ResetHook = safetyhook::create_inline(table[16], Reset);
        PresentHook = safetyhook::create_inline(table[17], Present);
        SwapChainHook = safetyhook::create_inline(chainTable[3], SwapChainPresent);
        chain->Release();
        CurrentDevice = device;
    }

}

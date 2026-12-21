module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/SplinterCell/ViewportMouse.hpp"
#include <functional>
#include <unordered_set>

export module WinDrv;

import ComVars;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif
import Xidi;
import Gamepad;

// Engine clean shutdown request (Core.dll): posts WM_QUIT and sets
// GIsRequestingExit so the main loop exits cleanly after the current frame
typedef void(__cdecl* appRequestExit_t)(int force);
appRequestExit_t appRequestExit = nullptr;

namespace UWindowsViewport
{
    bool bCalledFromWndProc = false;
    HWND feedWindow = nullptr;
    void* feedViewport = nullptr;

    SafetyHookInline shCauseInputEvent = {};
    SafetyHookInline shViewportWndProc = {};
    int32_t __fastcall ViewportWndProc(void* UWindowsViewport, void* edx, UINT Msg, WPARAM wParam, LPARAM lParam)
    {
        const HWND window = *(HWND*)(*(uintptr_t*)((uintptr_t)UWindowsViewport + 0x180) + 4);
        if (!hGameWindow || window == GetForegroundWindow())
            hGameWindow = window;
#ifdef ASI_OVERLAY
        LRESULT result{};
        if (window == hGameWindow && DeveloperOverlay::Message(window, Msg, wParam, lParam, result))
            return result;
#endif

        // Use the engine's shutdown path instead of letting DefWindowProc destroy
        // the window/device mid-frame, which can cause rendering on a dead device
        if ((Msg == WM_SYSKEYDOWN && wParam == VK_F4) || Msg == WM_CLOSE)
        {
            bShuttingDown = true; // also stops Bink rendering during shutdown
            if (appRequestExit)
                appRequestExit(0);
            return 0;
        }
        else if (Msg == WM_SETFOCUS)
        {
            PostMessage(hGameWindow, WM_KEYDOWN, VK_LWIN, 0);
            PostMessage(hGameWindow, WM_KEYUP, VK_LWIN, 0);
        }

        if (Screen.bRawInputMouse)
        {
            const bool inactive = Msg == WM_KILLFOCUS || (Msg == WM_ACTIVATEAPP && !wParam) ||
                Msg == WM_DESTROY || Msg == WM_NCDESTROY;
            if (inactive && window == feedWindow)
            {
                RawMouseFeed = nullptr;
                feedViewport = nullptr;
                feedWindow = nullptr;
                deferredCauseInputEvent = {};
                ViewportMouse::Bind(nullptr);
            }
            else if (!inactive && window && window == GetForegroundWindow())
            {
                if (feedWindow != window || feedViewport != UWindowsViewport)
                {
                    deferredCauseInputEvent = {};
                    ViewportMouse::Bind(nullptr);
                    feedWindow = window;
                    feedViewport = UWindowsViewport;
                    RawMouseFeed = [UWindowsViewport](int dx, int dy)
                    {
#ifdef ASI_OVERLAY
                        if (DeveloperOverlay::BlocksInput())
                            return;
#endif
                        if (hGameWindow != GetForegroundWindow() ||
                            (WindowsMenuMouseActive && WindowsMenuMouseActive(UWindowsViewport)))
                            return;
                        for (auto [inputID, value] : { std::pair{ 228, dx }, std::pair{ 229, dy } })
                        {
                            if (!value)
                                continue;
                            Gamepad::OnInput(inputID, 4, static_cast<float>(value));
                            shCauseInputEvent.unsafe_fastcall(UWindowsViewport, 0, inputID, 4, static_cast<float>(value));
                        }

                        auto pViewport = reinterpret_cast<uint8_t*>(UWindowsViewport);
                        bool bCheck1 = (pViewport[404] & 1) != 0;
                        bool bCheck2 = *reinterpret_cast<int*>(pViewport + 108) != -1;
                        if (bCheck1 || bCheck2)
                        {
                            RECT rc{};
                            GetClientRect(hGameWindow, &rc);
                            POINT screenPt{ (rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2 };
                            ClientToScreen(hGameWindow, &screenPt);
                            SetCursorPos(screenPt.x, screenPt.y);
                        }
                    };
                }
                ViewportMouse::Bind(window);
                if (Msg == WM_MOUSEMOVE && !(WindowsMenuMouseActive && WindowsMenuMouseActive(UWindowsViewport)))
                {
                    if (ViewportMouse::target.load() == window && ViewportMouse::movement.HasRelative() &&
                        !ViewportMouse::nativeFrame)
                        return 0;
                }
            }
        }

        if (Msg == WM_MOUSEWHEEL && MenuWheel && MenuWheel(GET_WHEEL_DELTA_WPARAM(wParam)))
            return 0;

        // Preserve the console's native focus events when enabled, and pause the level explicitly. When disabled,
        // hide the console from those events so the game continues running in the background.
        static bool bKeptRunning = false;
        if (Msg == WM_SETFOCUS && FocusPause)
            FocusPause(UWindowsViewport, false);
        auto& console = *reinterpret_cast<void**>(reinterpret_cast<uintptr_t>(UWindowsViewport) + 0x38);
        void* hiddenConsole = nullptr;
        if (Msg == WM_KILLFOCUS)
        {
            bKeptRunning = !FixSettings().Bool("MAIN.PauseOnFocusLoss");
            if (bKeptRunning)
                std::swap(hiddenConsole, console);
        }
        else if (Msg == WM_SETFOCUS)
        {
            if (bKeptRunning)
                std::swap(hiddenConsole, console);
            bKeptRunning = false;
        }

        bCalledFromWndProc = true;
        auto ret = shViewportWndProc.unsafe_fastcall<int32_t>(UWindowsViewport, edx, Msg, wParam, lParam);
        bCalledFromWndProc = false;
        if (Msg == WM_KILLFOCUS && !bKeptRunning && FocusPause)
            FocusPause(UWindowsViewport, true);
        if (hiddenConsole)
            console = hiddenConsole;
        return ret;
    }

    int __fastcall CauseInputEvent(void* UWindowsViewport, void* edx, int inputID, int a3, float value)
    {
#ifdef ASI_OVERLAY
        if (DeveloperOverlay::BlocksInput() && a3 != 2)
            return 1;
#endif
        Gamepad::OnInput(inputID, a3, value);
        if (bCalledFromWndProc && (inputID == 228 || inputID == 229))
        {
            if (Screen.bRawInputMouse)
                ViewportMouse::nativeFrame = true;
            deferredCauseInputEvent.emplace([UWindowsViewport, edx, inputID, a3, value]()
            {
#ifdef ASI_OVERLAY
                if (DeveloperOverlay::BlocksInput())
                    return;
#endif
                shCauseInputEvent.unsafe_fastcall(UWindowsViewport, edx, inputID, a3, value);
            });
            return 1;
        }

        return shCauseInputEvent.unsafe_fastcall<int>(UWindowsViewport, edx, inputID, a3, value);
    }

    SafetyHookInline shUpdateRumble = {};
    void __fastcall UpdateRumble(void* UWindowsViewport, void* edx, float vibrateStrength, float shakeStrength)
    {
        const auto sendVibration = XidiSendVibration.load(std::memory_order_acquire);
        if (!sendVibration || IsEnhanced())
            return;
        if (!FixSettings().Bool("MAIN.Vibration"))
            vibrateStrength = shakeStrength = 0.0f;

        constexpr float RUMBLE_MIN_STRENGTH = 0.0f;
        constexpr float RUMBLE_MAX_STRENGTH = 1.0f;
        constexpr WORD RUMBLE_MAX_VALUE = 0xFFFF;

        const WORD left = static_cast<WORD>(std::clamp(vibrateStrength, RUMBLE_MIN_STRENGTH, RUMBLE_MAX_STRENGTH) * RUMBLE_MAX_VALUE);
        const WORD right = static_cast<WORD>(std::clamp(shakeStrength, RUMBLE_MIN_STRENGTH, RUMBLE_MAX_STRENGTH) * RUMBLE_MAX_VALUE);

        sendVibration(-1, left, right);
    }
}

export void InitWinDrv()
{
    FixSettings().OnChange("MAIN.Vibration", []()
    {
        const auto sendVibration = XidiSendVibration.load(std::memory_order_acquire);
        if (!FixSettings().Bool("MAIN.Vibration") && sendVibration && !IsEnhanced())
            sendVibration(-1, 0, 0);
    });
    auto pattern = hook::module_pattern(GetModuleHandle(L"WinDrv"), "8B 5D 10 8B 46 18 83 FB FF");
    struct OpenWindowHook
    {
        void operator()(injector::reg_pack& regs)
        {
            auto [DesktopResW, DesktopResH] = GetDesktopRes();
            tagRECT rect;
            rect.left = (LONG)(((float)DesktopResW / 2.0f) - ((float)Screen.Width / 2.0f));
            rect.top = (LONG)(((float)DesktopResH / 2.0f) - ((float)Screen.Height / 2.0f));
            rect.right = (LONG)Screen.Width;
            rect.bottom = (LONG)Screen.Height;

            *(int32_t*)(regs.esp + 0x474) = rect.right;
            *(int32_t*)(regs.esp + 0x478) = rect.bottom;
            *(int32_t*)(regs.esp + 0x47C) = rect.left;
            *(int32_t*)(regs.esp + 0x480) = rect.top;

            regs.ebx = *(uint32_t*)(regs.ebp + 0x10);
            regs.eax = *(uint32_t*)(regs.esi + 0x18);
        }
    }; injector::MakeInline<OpenWindowHook>(pattern.get_first(0), pattern.get_first(6));

    // [Init] UseDIMouse: a DirectInput mouse takes the process' raw mouse input away from the raw input reader,
    // so with raw input on the viewport keeps the window messages route for menus
    pattern = hook::module_pattern(GetModuleHandle(L"WinDrv"), "39 2D ? ? ? ? 0F 85 ? ? ? ? 39 2E 0F 84");
    static auto UseDIMouseHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (FixSettings().Bool("MAIN.RawInputMouse"))
            *reinterpret_cast<int32_t*>(regs.esi) = 0;
    });

    pattern = hook::module_pattern(GetModuleHandle(L"WinDrv"), "8D 4D B8 68 ? ? ? ? C7 45 ? ? ? ? ? 51");
    injector::WriteMemory<LONG>(pattern.get_first<LONG>(4), *pattern.get_first<LONG>(4) & ~WS_OVERLAPPEDWINDOW, true);
    injector::WriteMemory<LONG>(pattern.get_first<LONG>(11), *pattern.get_first<LONG>(11) & ~WS_OVERLAPPEDWINDOW, true);

    pattern = hook::module_pattern(GetModuleHandle(L"WinDrv"), "6A 00 8D 55 B8 68 ? ? ? ? C7 45");
    injector::WriteMemory<LONG>(pattern.get_first<LONG>(6), *pattern.get_first<LONG>(6) & ~WS_OVERLAPPEDWINDOW, true);
    injector::WriteMemory<LONG>(pattern.get_first<LONG>(13), *pattern.get_first<LONG>(13) & ~WS_OVERLAPPEDWINDOW, true);

    pattern = hook::module_pattern(GetModuleHandle(L"WinDrv"), "68 ? ? ? ? 6A F0 83 38 00 74 1D 8B 8E");
    injector::WriteMemory<LONG>(pattern.get_first<LONG>(1), *pattern.get_first<LONG>(1) & ~WS_OVERLAPPEDWINDOW, true);

    pattern = hook::module_pattern(GetModuleHandle(L"WinDrv"), "8B 8E ? ? ? ? 8B 51 04 52 FF 15 ? ? ? ? 8D A5");
    struct OpenWindowHook2
    {
        void operator()(injector::reg_pack& regs)
        {
            auto [DesktopResW, DesktopResH] = GetDesktopRes();
            tagRECT rect;
            rect.left = (LONG)(((float)DesktopResW / 2.0f) - ((float)Screen.Width / 2.0f));
            rect.top = (LONG)(((float)DesktopResH / 2.0f) - ((float)Screen.Height / 2.0f));
            rect.right = (LONG)Screen.Width;
            rect.bottom = (LONG)Screen.Height;

            regs.ecx = *(uint32_t*)(regs.esi + 0x180);
            regs.edx = *(uint32_t*)(regs.ecx + 0x04);

            SetWindowLong((HWND)regs.edx, GWL_STYLE, GetWindowLong((HWND)regs.edx, GWL_STYLE) & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos((HWND)regs.edx, NULL, rect.left, rect.top, rect.right, rect.bottom, SWP_NOACTIVATE | SWP_NOZORDER);
            SetForegroundWindow((HWND)regs.edx);
            SetCursor(NULL);
        }
    }; injector::MakeInline<OpenWindowHook2>(pattern.get_first(0), pattern.get_first(9));

    // The main loop empties the message queue each frame; a high polling rate mouse must not keep it going
    MessagePumpGuard::Install(GetModuleHandle(nullptr));

    appRequestExit = (appRequestExit_t)GetProcAddress(GetModuleHandle(L"Core"), "?appRequestExit@@YAXH@Z");

    UWindowsViewport::shUpdateRumble = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"WinDrv"), "?UpdateRumble@UWindowsViewport@@UAEXMM@Z"), UWindowsViewport::UpdateRumble);
    UWindowsViewport::shCauseInputEvent = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"WinDrv"), "?CauseInputEvent@UWindowsViewport@@UAEHHW4EInputAction@@M@Z"), UWindowsViewport::CauseInputEvent);
    UWindowsViewport::shViewportWndProc = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"WinDrv"), "?ViewportWndProc@UWindowsViewport@@QAEJIIJ@Z"), UWindowsViewport::ViewportWndProc);
}

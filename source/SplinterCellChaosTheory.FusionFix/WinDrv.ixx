module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/SplinterCell/ViewportMouse.hpp"

export module WinDrv;

import ComVars;
import Xidi;
import WindowedMode;
import DeveloperOverlay;
import Gamepad;

namespace UWindowsViewport
{
    bool bCalledFromWndProc = false;
    HWND feedWindow = nullptr;
    void* feedViewport = nullptr;

    SafetyHookInline shCauseInputEvent = {};
    SafetyHookInline shViewportWndProc = {};
    int32_t __fastcall ViewportWndProc(void* UWindowsViewport, void* edx, UINT Msg, WPARAM wParam, LPARAM lParam)
    {
        const HWND window = *(HWND*)(*(uintptr_t*)((uintptr_t)UWindowsViewport + 0x1F0) + 4);
        if (!hGameWindow || window == GetForegroundWindow())
            hGameWindow = window;

        Gamepad::Input(Msg);

        LRESULT overlayResult = 0;
        if (DeveloperOverlay::Message(hGameWindow, Msg, wParam, lParam, overlayResult))
            return int32_t(overlayResult);

        if ((Msg == WM_KEYDOWN || Msg == WM_KEYUP) && wParam == VK_F1 && NativeWindowsMenuHelp &&
            NativeWindowsMenuHelp(Msg == WM_KEYDOWN && !(lParam & (1u << 30))))
            return 0;

        if (Msg == WM_MOUSEWHEEL && NativeWindowsMenuWheel && NativeWindowsMenuWheel(GET_WHEEL_DELTA_WPARAM(wParam)))
            return 0;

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
                if (!RawMouseFeed || feedWindow != window || feedViewport != UWindowsViewport)
                {
                    deferredCauseInputEvent = {};
                    ViewportMouse::Bind(nullptr);
                    feedWindow = window;
                    feedViewport = UWindowsViewport;
                    RawMouseFeed = [UWindowsViewport](int dx, int dy)
                    {
                        if (hGameWindow == GetForegroundWindow() && DeveloperOverlay::FlyMouse(dx, dy))
                            return;
                        if (hGameWindow != GetForegroundWindow() || DeveloperOverlay::BlocksInput() ||
                            (NativeWindowsMenuMouse && NativeWindowsMenuMouse(0, false)))
                            return;
                        if (dx)
                            shCauseInputEvent.unsafe_fastcall(UWindowsViewport, 0, 228, 4, static_cast<float>(dx));
                        if (dy)
                            shCauseInputEvent.unsafe_fastcall(UWindowsViewport, 0, 229, 4, static_cast<float>(dy));

                        auto pViewport = reinterpret_cast<uint8_t*>(UWindowsViewport);
                        bool bCheck1 = (pViewport[0x204] & 1) != 0;
                        bool bCheck2 = *reinterpret_cast<int*>(pViewport + 0x218) != -1;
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
                if (Msg == WM_MOUSEMOVE && NativeWindowsMenuMouse && NativeWindowsMenuMouse(lParam, true))
                    return 0;
                if (Msg == WM_MOUSEMOVE)
                {
                    if (ViewportMouse::target.load() == window && ViewportMouse::movement.HasRelative() &&
                        !ViewportMouse::nativeFrame)
                        return 0;
                }
            }
        }

        // Alt+Enter: the game only goes from the window to fullscreen, back to the window here; held keys don't switch again
        if (Msg == WM_SYSCHAR && wParam == VK_RETURN)
            return 0; // DefWindowProc would restore the window to where it was before fullscreen
        if ((Msg == WM_SYSKEYDOWN || Msg == WM_KEYDOWN) && wParam == VK_RETURN && (GetKeyState(VK_MENU) & 0x8000))
        {
            if (lParam & (1 << 30))
                return 0;
            if (*reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(UWindowsViewport) + 0x204) & 1)
            {
                LeaveFullscreen(reinterpret_cast<uintptr_t>(UWindowsViewport));
                return 0;
            }
        }

        auto lastMsg = nViewportWndProcMsg;
        nViewportWndProcMsg = Msg;
        bCalledFromWndProc = true;
        auto ret = shViewportWndProc.unsafe_fastcall<int32_t>(UWindowsViewport, edx, Msg, wParam, lParam);
        bCalledFromWndProc = false;
        nViewportWndProcMsg = lastMsg;

        // A window at the desktop resolution is bigger than the screen with its frame
        if (Msg == WM_GETMINMAXINFO)
            reinterpret_cast<MINMAXINFO*>(lParam)->ptMaxTrackSize = { GetSystemMetrics(SM_CXVIRTUALSCREEN) * 2, GetSystemMetrics(SM_CYVIRTUALSCREEN) * 2 };
        return ret;
    }

    int __fastcall CauseInputEvent(void* UWindowsViewport, void* edx, int inputID, int a3, float value)
    {
        if (DeveloperOverlay::BlocksInput() && a3 != 3)
            return 1;
        if (Screen.bRawInputMouse && bCalledFromWndProc && (inputID == 228 || inputID == 229))
            ViewportMouse::nativeFrame = true;
        if (bCalledFromWndProc && (inputID == 228 || inputID == 229))
        {
            deferredCauseInputEvent.emplace([UWindowsViewport, edx, inputID, a3, value]()
            {
                shCauseInputEvent.unsafe_fastcall(UWindowsViewport, edx, inputID, a3, value);
            });
            return 1;
        }

        return shCauseInputEvent.unsafe_fastcall<int>(UWindowsViewport, edx, inputID, a3, value);
    }

    std::atomic<bool> vibrationEnabled{ true };
    SafetyHookInline shUpdateRumble = {};
    void __fastcall UpdateRumble(void* UWindowsViewport, void* edx, float vibrateStrength, float shakeStrength)
    {
        const auto sendVibration = XidiSendVibration.load(std::memory_order_acquire);
        if (!sendVibration)
            return;

        if (!vibrationEnabled.load())
            vibrateStrength = shakeStrength = 0.0f;

        constexpr float RUMBLE_MIN_STRENGTH = 0.0f;
        constexpr float RUMBLE_MAX_STRENGTH = 1.0f;
        constexpr WORD RUMBLE_MAX_VALUE = 0xFFFF;

        const WORD left = static_cast<WORD>(std::clamp(vibrateStrength, RUMBLE_MIN_STRENGTH, RUMBLE_MAX_STRENGTH) * RUMBLE_MAX_VALUE);
        const WORD right = static_cast<WORD>(std::clamp(shakeStrength, RUMBLE_MIN_STRENGTH, RUMBLE_MAX_STRENGTH) * RUMBLE_MAX_VALUE);

        sendVibration(-1, left, right);
    }
}

namespace AEPlayerController
{
    SafetyHookInline shbIsInRumbleMode = {};
    bool __fastcall bIsInRumbleMode(void* AEPlayerController, void* edx)
    {
        return true;
    }
}

export void InitWinDrv()
{
    ObserveFixSetting("MAIN.Vibration", asi_settings::detail::ParseBool, [](int value)
    {
        UWindowsViewport::vibrationEnabled.store(value != 0);
        const auto sendVibration = XidiSendVibration.load(std::memory_order_acquire);
        if (!value && sendVibration)
            sendVibration(-1, 0, 0);
    });
    auto pattern = hook::pattern("C7 06 ? ? ? ? C7 46 ? ? ? ? ? C7 46 ? ? ? ? ? 89 9E F4 01 00 00");
    auto UWindowsViewportVTtable = *pattern.get_first<uint32_t*>(2);
    UWindowsViewport::shUpdateRumble = safetyhook::create_inline(UWindowsViewportVTtable[25], UWindowsViewport::UpdateRumble); //-0x64

    pattern = hook::pattern("C7 06 ? ? ? ? E8 ? ? ? ? 8B 86 1C 08 00 00");
    auto APlayerControllerVTable = *pattern.get_first<uint32_t*>(2);
    AEPlayerController::shbIsInRumbleMode = safetyhook::create_inline(APlayerControllerVTable[178], AEPlayerController::bIsInRumbleMode); //0x2c8

    pattern = hook::pattern("56 8B F1 8B 46 18 8B 48 28 8B 81 A8 00 00 00 85 C0 74");
    UWindowsViewport::shCauseInputEvent = safetyhook::create_inline(pattern.get_first(), UWindowsViewport::CauseInputEvent);

    // The main loop empties the message queue each frame; a high polling rate mouse must not keep it going
    MessagePumpGuard::Install(GetModuleHandle(nullptr));

    pattern = hook::pattern("81 EC 8C 03 00 00");
    UWindowsViewport::shViewportWndProc = safetyhook::create_inline(pattern.get_first(), UWindowsViewport::ViewportWndProc);
}

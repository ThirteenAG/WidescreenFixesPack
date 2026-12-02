module;

#include <stdafx.h>
#include "Shared/PadInput.hpp"
#include "Shared/MenuList.hpp"
#include <atomic>
#include <thread>

export module Pad;

import ComVars;
import Frontend;

// The bundled Xidi (dinput.dll, Xidi.32.dll and Xidi.ini next to DA4.exe) turns the controller into the game's keys and
// mouse, one layout per place (Xidi.ini): the cave (the arrows walk Bambo, Enter, the gun cabinet's W, A and S, Y and N
// for the exit question), the game's menus (arrows, Enter, Escape) and the hunt (arrows, mouse look and buttons, the
// F1 to F8 toolbar). The launcher's dialogs run before the game's DirectInput: there the controller moves the dialog's
// focus and presses its buttons through the dialogs themselves, and Xidi (loaded and started here) is left out.
export namespace DeerPad
{
    inline std::atomic<const wchar_t*> Profile{ L"Launcher" };

    inline const wchar_t* Place()
    {
        if ((DeerMenu::Game(), game_worldState.get()) != 1)
            return L"Launcher";
        if ((DeerMenu::Game(), game_menuOpen.get()) == 1 && (DeerMenu::Game(), game_menuActive.get()) == 1)
            return L"Menu";
        if ((DeerMenu::Game(), game_levelState.get()) != 0)
            return L"Hunt";
        return L"Cave";
    }

    // The dialog in front among the launcher's (the launcher, its Options or Plugins dialog)
    inline HWND Dialog(DWORD& thread)
    {
        struct Search
        {
            HWND found = nullptr;
            DWORD thread = 0;
        } search;
        EnumWindows([](HWND window, LPARAM parameter) -> BOOL
        {
            auto& search = *reinterpret_cast<Search*>(parameter);
            DWORD process = 0;
            const auto thread = GetWindowThreadProcessId(window, &process);
            wchar_t name[16]{};
            if (process != GetCurrentProcessId() || !IsWindowVisible(window) || !GetClassNameW(window, name, 16) ||
                wcscmp(name, L"#32770"))
                return TRUE;
            search.thread = thread;
            GUITHREADINFO info{ sizeof(info) };
            if (GetGUIThreadInfo(thread, &info) && info.hwndActive)
                search.found = info.hwndActive;
            else
                search.found = window;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&search));
        thread = search.thread;
        return search.found;
    }

    struct Launcher
    {
        MenuList::Repeat vertical, horizontal, shoulders;
        MenuList::StickAxis stickX, stickY;
        WORD held = 0;

        // Once in a while: the D-pad or left stick moves the focus (left/right; LB/RB always) or the focused list's
        // selection (up/down), A presses the focused button or opens the focused list, B closes an open list or a
        // dialog opened from the launcher, Start presses the dialog's default button (Play in the launcher); in the
        // Plugins dialog's rows A, B, left and right are its Enter, Escape and arrows
        void Step()
        {
            XINPUT_STATE state;
            DWORD slot = 0;
            if (!PadInput::Read(state, slot))
                return;
            const auto& pad = state.Gamepad;
            const WORD pressed = pad.wButtons & ~held;
            held = pad.wButtons;
            DWORD thread = 0;
            const auto dialog = Dialog(thread);
            if (!dialog)
                return;
            GUITHREADINFO info{ sizeof(info) };
            const HWND focus = GetGUIThreadInfo(thread, &info) ? info.hwndFocus : nullptr;
            // A list's text box belongs to the list
            HWND control = focus;
            wchar_t name[16]{};
            if (control && GetClassNameW(GetParent(control), name, 16) && !_wcsicmp(name, L"ComboBox"))
                control = GetParent(control);
            const bool list = control && GetClassNameW(control, name, 16) && !_wcsicmp(name, L"ComboBox");
            const bool button = control && GetClassNameW(control, name, 16) && !_wcsicmp(name, L"Button");
            // The Plugins dialog's list takes the keys (Enter opens or changes a row, Left/Right change its value,
            // Escape goes back)
            const bool rows = control && GetClassNameW(control, name, 16) && !_wcsicmp(name, L"ListBox");
            const auto key = [&](WPARAM code)
            {
                PostMessageW(focus, WM_KEYDOWN, code, 1);
                PostMessageW(focus, WM_KEYUP, code, 0xC0000001);
            };

            const auto now = GetTickCount64();
            const int y = (pad.wButtons & XINPUT_GAMEPAD_DPAD_UP) ? -1 : (pad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) ? 1 :
                -stickY.Direction(pad.sThumbLY);
            const int x = (pad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) ? -1 : (pad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) ? 1 :
                stickX.Direction(pad.sThumbLX);
            const int shoulder = (pad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) ? -1 : (pad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) ? 1 : 0;
            if (horizontal.Step(x != 0, now))
            {
                if (rows)
                    key(x < 0 ? VK_LEFT : VK_RIGHT);
                else
                    PostMessageW(dialog, WM_NEXTDLGCTL, x < 0, FALSE);
            }
            if (shoulders.Step(shoulder != 0, now))
                PostMessageW(dialog, WM_NEXTDLGCTL, shoulder < 0, FALSE);
            if (vertical.Step(y != 0, now) && focus)
                key(y < 0 ? VK_UP : VK_DOWN);
            if (pressed & XINPUT_GAMEPAD_A)
            {
                if (rows)
                    key(VK_RETURN);
                else if (button)
                    PostMessageW(control, BM_CLICK, 0, 0);
                else if (list)
                    PostMessageW(control, CB_SHOWDROPDOWN, !SendMessageW(control, CB_GETDROPPEDSTATE, 0, 0), 0);
            }
            if (pressed & XINPUT_GAMEPAD_B)
            {
                if (rows)
                    key(VK_ESCAPE);
                else if (list && SendMessageW(control, CB_GETDROPPEDSTATE, 0, 0))
                    PostMessageW(control, CB_SHOWDROPDOWN, FALSE, 0);
                else if (GetWindow(dialog, GW_OWNER))
                    PostMessageW(dialog, WM_COMMAND, IDCANCEL, 0);
            }
            if (pressed & XINPUT_GAMEPAD_START)
            {
                const auto id = SendMessageW(dialog, DM_GETDEFID, 0, 0);
                if (HIWORD(id) == DC_HASDEFID)
                    if (const auto play = GetDlgItem(dialog, LOWORD(id)))
                        PostMessageW(play, BM_CLICK, 0, 0);
            }
        }
    };

    inline void Init()
    {
        const auto xidi = LoadLibraryW((GetExeModulePath() / L"Xidi.32.dll").c_str());
        if (xidi)
        {
            using RegisterProfileCallback = bool (*)(const wchar_t* (*)());
            using SendVibration = bool (*)(short, unsigned short, unsigned short);
            if (const auto registerCallback = reinterpret_cast<RegisterProfileCallback>(GetProcAddress(xidi, "XidiRegisterProfileCallback")))
                registerCallback([]() { return Profile.load(std::memory_order_relaxed); });
            // This starts Xidi's controller polling
            if (const auto vibration = reinterpret_cast<SendVibration>(GetProcAddress(xidi, "XidiSendVibration")))
                vibration(-1, 0, 0);
        }
        std::thread([]()
        {
            Launcher launcher;
            for (;;)
            {
                const auto place = Place();
                Profile.store(place, std::memory_order_relaxed);
                if (place == std::wstring_view(L"Launcher"))
                    launcher.Step();
                Sleep(15);
            }
        }).detach();
    }
}

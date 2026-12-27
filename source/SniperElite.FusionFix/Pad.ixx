module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include <atomic>
#include <array>
#include <string>

export module Pad;

import Updates;
import Window;
import NativeMenu;

// The bundled Xidi (Xidi.32.dll and Xidi.ini next to SniperElite.exe) turns the controller into the game's default keys
// and mouse: a console-style layout in play, the arrows, Enter and Escape in the menus. LT is the right mouse button,
// which enters sniping mode with a gun and aims a grenade (Space enters sniping mode too). Some buttons send two keys
// whose actions never apply at once: empty lung and take / drop (one button on the consoles too), zoom in and
// inventory, zoom out and use item (the zoom works only in sniping and binocular mode, the items only outside them).
// While the controller was used last, the key names the game shows (the Redefine Controls pages, the "%s to perform
// action" prompts, the briefing's key lines) name the controller's buttons that send those keys; after a key or mouse
// button they name the keys again. A screen takes the names when it opens.
export namespace SniperPad
{
    enum Button { A, B, X, Y, LB, RB, LT, RT, LS, RS, Back, Start, Up, Down, Left, Right, StickUp, StickDown, StickLeft,
        StickRight, None };

    inline const char* const Names[3][12] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Back", "Start" },
        { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Share", "Options" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "LS", "RS", "-", "+" },
    };

    // The game's key codes (Snipe_Platform_PlayerKeyConfig: characters as themselves, 13 Enter, 27 Escape, 9 Tab,
    // 293 to 296 the arrows, 425/426 the mouse buttons) and the controller's buttons that send them (Xidi.ini)
    struct Binding
    {
        int key;
        Button button;
    };
    constexpr Binding Keys[] =
    {
        { 'w', StickUp }, { 's', StickDown }, { 'a', StickLeft }, { 'd', StickRight },
        { 'e', A }, { 'z', B }, { 'r', X }, { 'c', Y }, { 'b', LB }, { 'f', RB },
        { ' ', LT }, { 426, LT }, { 425, RT }, { 416, LS }, { 'q', RS }, { 9, Back }, { 'g', RB },
        { ']', Up }, { 'i', Up }, { '[', Down }, { 'x', Down }, { '.', Left }, { ',', Right },
    };
    // In the menus (Xidi.ini, profile Menu)
    constexpr Binding MenuKeys[] = { { 13, A }, { 27, B }, { 294, Up }, { 296, Down }, { 293, Left }, { 295, Right } };
    constexpr auto Bindings = []()
    {
        std::array<Binding, std::size(Keys) + std::size(MenuKeys)> all{};
        std::copy(std::begin(Keys), std::end(Keys), all.begin());
        std::copy(std::begin(MenuKeys), std::end(MenuKeys), all.begin() + std::size(Keys));
        return all;
    }();

    inline std::atomic_bool PadLast{ false };
    inline std::atomic<const wchar_t*> Profile{ L"Menu" };
    inline std::atomic_int IconSet{};
    inline ULONGLONG PadActive{};
    inline PadInput::ActivePad Reader;
    inline uint64_t (*LastActivity)(unsigned){};
    inline SafetyHookInline KeyNameHook, TextHook;
    // The briefing's key lines, PC versions (the console ones name the pad with glyphs the PC fonts don't have)
    constexpr int MapKeys = 1476, BriefingKeys = 1477, ExitKeys = 1478, ExitKeysEnter = 1479;
    constexpr int ClickText = 1672, ClickHoldText = 1673, PullText = 1674;
    constexpr int LeftButtonText = 1005, RightButtonText = 1006;
    inline wchar_t Buffer[8][64]{};
    inline unsigned NextBuffer{};

    inline bool Pad() { return PadLast.load(std::memory_order_relaxed); }

    inline ULONGLONG PadTime()
    {
        ULONGLONG time = PadActive;
        for (unsigned i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
            time = std::max<ULONGLONG>(time, LastActivity(i));
        return time;
    }

    inline std::wstring Text(const char* key)
    {
        const auto language = SniperUpdates::Language.empty() ? std::string("en") : SniperUpdates::Language;
        return asi_settings::text::Widen(RWGTAMenu::PluginText(FixSettings(), language, key));
    }

    inline std::wstring Name(Button button)
    {
        switch (button)
        {
            case Up: return Text("pad.dpad") + L" " + Text("pad.up");
            case Down: return Text("pad.dpad") + L" " + Text("pad.down");
            case Left: return Text("pad.dpad") + L" " + Text("pad.left");
            case Right: return Text("pad.dpad") + L" " + Text("pad.right");
            case StickUp: return Text("pad.leftstick") + L" " + Text("pad.up");
            case StickDown: return Text("pad.leftstick") + L" " + Text("pad.down");
            case StickLeft: return Text("pad.leftstick") + L" " + Text("pad.left");
            case StickRight: return Text("pad.leftstick") + L" " + Text("pad.right");
            case None: return {};
            default: return asi_settings::text::Widen(Names[IconSet.load(std::memory_order_relaxed)][button]);
        }
    }

    // The name of a key (sub_628990): the controller's button while it was used last
    inline const wchar_t* __cdecl KeyName(int key, char quoted)
    {
        if (Pad())
        {
            const int lower = key >= 'A' && key <= 'Z' ? key - 'A' + 'a' : key;
            // The bindings of play (also on Redefine Controls, a menu), then the menus' keys
            for (const auto& binding : Bindings)
            {
                if (binding.key != lower)
                    continue;
                auto& out = Buffer[NextBuffer++ % std::size(Buffer)];
                const auto name = Name(binding.button);
                const size_t count = std::min(name.size(), std::size(out) - 1);
                std::copy_n(name.data(), count, out);
                out[count] = 0;
                return out;
            }
        }
        return KeyNameHook.ccall<const wchar_t*>(key, quoted);
    }

    // A localised text (sub_4045C0): the briefing's key lines ("Exit - {Enter}", "Map / Intel - {Left, Right}") name
    // the controller's buttons while it was used last
    inline const wchar_t* __cdecl Localised(int id)
    {
        // "Click (and hold) %s" names the mouse button the trigger sends: the console texts "Pull (and hold) %s"
        if (Pad() && (id == ClickText || id == ClickHoldText))
            id += PullText - ClickText;
        // The mouse buttons' names (Redefine Controls writes Aim Grenade's fixed right mouse button with them too)
        if (Pad() && (id == LeftButtonText || id == RightButtonText))
        {
            auto& out = Buffer[NextBuffer++ % std::size(Buffer)];
            const auto name = Name(id == LeftButtonText ? RT : LT);
            const size_t count = std::min(name.size(), std::size(out) - 1);
            std::copy_n(name.data(), count, out);
            out[count] = 0;
            return out;
        }
        const auto text = TextHook.ccall<const wchar_t*>(id);
        if (!Pad() || !text)
            return text;
        Button button = None;
        if (id == MapKeys || id == BriefingKeys)
            button = Left;
        else if (id == ExitKeys || id == ExitKeysEnter)
            button = A;
        if (button == None)
            return text;
        const auto open = std::wcschr(text, L'{');
        if (!open)
            return text;
        auto& out = Buffer[NextBuffer++ % std::size(Buffer)];
        std::wstring line(text, open - text + 1);
        line += (button == Left ? Text("pad.dpad") : Name(button)) + L"}";
        const size_t count = std::min(line.size(), std::size(out) - 1);
        std::copy_n(line.data(), count, out);
        out[count] = 0;
        return out;
    }

    // Keys and mouse buttons of the game window; Xidi's own keys and mouse buttons come at the time of the controller
    // input they stand for, so only input that came without controller input counts
    inline void Message(UINT message, LPARAM lParam)
    {
        // Keys held down repeat long after the controller input that pressed them
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && (lParam & (1 << 30)))
            return;
        switch (message)
        {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_XBUTTONDOWN:
            case WM_MOUSEWHEEL:
                if (Pad() && int32_t(GetMessageTime() - DWORD(PadTime())) > 300)
                    PadLast.store(false, std::memory_order_relaxed);
                break;
        }
    }

    // Once per frame
    inline void Frame()
    {
        // Xidi comes with the game's DirectInput: its Menu layout while a menu is shown
        if (!LastActivity)
        {
            if (const auto xidi = GetModuleHandleW(L"Xidi.32.dll"))
            {
                LastActivity = reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity"));
                using RegisterProfileCallback = bool (*)(const wchar_t* (*)());
                if (const auto registerCallback = reinterpret_cast<RegisterProfileCallback>(GetProcAddress(xidi, "XidiRegisterProfileCallback")))
                    registerCallback([]() { return Profile.load(std::memory_order_relaxed); });
            }
        }
        Profile.store(SniperMenu::GameMenuShown() ? L"Menu" : L"SniperElite", std::memory_order_relaxed);
        XINPUT_STATE state{};
        if (!Reader.Read(state))
            return;
        const auto& pad = state.Gamepad;
        const auto moved = [](SHORT value) { return std::abs(int(value)) > 12000; };
        if (pad.wButtons || pad.bLeftTrigger > 40 || pad.bRightTrigger > 40 || moved(pad.sThumbLX) || moved(pad.sThumbLY) ||
            moved(pad.sThumbRX) || moved(pad.sThumbRY))
        {
            PadActive = GetTickCount64();
            PadLast.store(true, std::memory_order_relaxed);
        }
    }

    inline void Init()
    {
        const auto refresh = []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            IconSet.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);
        auto keyName = hook::pattern("8B 44 24 04 3D 6E 01 00 00 0F 8F ? ? ? ? 0F 84 ? ? ? ? 3D 27 01 00 00 0F 8F");
        KeyNameHook = safetyhook::create_inline(keyName.get_first(), KeyName); //0x628990
        // The last named key calls the text lookup just before the printable character range check.
        auto textCall = hook::pattern("E8 ? ? ? ? 83 C4 04 C3 83 F8 21 7C ? 83 F8 7E 7E ? 3D A1 00 00 00");
        TextHook = safetyhook::create_inline(injector::GetBranchDestination(textCall.get_first()).get<void>(), Localised); //0x4045C0
        WFP::onGameProcessEvent() += Frame;
        SniperWindow::OnMessage = Message;
    }
}

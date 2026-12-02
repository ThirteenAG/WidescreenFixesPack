module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include <atomic>

export module Pad;

import ComVars;

// The bundled Xidi (Xidi.32.dll and Xidi.ini next to hd2.exe) turns the controller into the game's keys and mouse:
// in play a console-style layout on the keys of Standard setup 1 or Standard setup 2 (whichever the profile's Move
// forward key belongs to), the pointer in the menus (which follow the mouse), nothing on the Plugins panel (it reads
// the controller itself). While the controller was used last, the key names the game shows (Key setup, the training
// hints, "Press space to continue") name the controller's buttons that send those keys; after a key or mouse button
// they name the keys again.
export namespace HD2Pad
{
    enum Button { A, B, X, Y, LB, RB, LT, RT, LS, RS, Back, Start, Up, Down, Left, Right, StickUp, StickDown,
        StickLeft, StickRight, None };

    inline const char* const Names[3][12] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Back", "Start" },
        { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Share", "Options" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "LS", "RS", "-", "+" },
    };

    // A binding of the game (its device: 1 keyboard with DirectInput key codes, 2 mouse with buttons 1, 2, 4 and the
    // wheel as axis 768 turned up 1 or down 2) and the controller's button that sends it (Xidi.ini)
    struct Binding
    {
        uint16_t device;
        uint16_t code;
        int direction;
        Button button;
    };
    constexpr int Keyboard = 1, Mouse = 2, Wheel = 768;

    // Standard setup 1: the arrows
    constexpr Binding Setup1[] =
    {
        { Keyboard, 0xC8, 0, StickUp }, { Keyboard, 0xD0, 0, StickDown }, { Keyboard, 0xCB, 0, StickLeft },
        { Keyboard, 0xCD, 0, StickRight }, { Mouse, 1, 0, RT }, { Keyboard, 0xCF, 0, LT }, { Mouse, 2, 0, A },
        { Keyboard, 0x9D, 0, B }, { Keyboard, 0x38, 0, B }, { Keyboard, 0x1C, 0, X }, { Keyboard, 0x1B, 0, Y },
        { Keyboard, 0xD3, 0, LB }, { Keyboard, 0xD1, 0, RB }, { Keyboard, 0x36, 0, LS }, { Keyboard, 0x24, 0, RS },
        { Keyboard, 0xC7, 0, RS }, { Keyboard, 0x39, 0, Back }, { Keyboard, 0x01, 0, Start }, { Mouse, Wheel, 1, Up },
        { Mouse, Wheel, 2, Down }, { Keyboard, 0x22, 0, Left }, { Keyboard, 0x0F, 0, Right },
    };
    // Standard setup 2: W, A, S, D
    constexpr Binding Setup2[] =
    {
        { Keyboard, 0x11, 0, StickUp }, { Keyboard, 0x1F, 0, StickDown }, { Keyboard, 0x1E, 0, StickLeft },
        { Keyboard, 0x20, 0, StickRight }, { Mouse, 1, 0, RT }, { Mouse, 2, 0, LT }, { Keyboard, 0x39, 0, A },
        { Keyboard, 0x2A, 0, B }, { Keyboard, 0xB8, 0, B }, { Keyboard, 0x13, 0, X }, { Keyboard, 0x38, 0, Y },
        { Keyboard, 0x10, 0, LB }, { Keyboard, 0x12, 0, RB }, { Keyboard, 0x1D, 0, LS }, { Mouse, 4, 0, RS },
        { Keyboard, 0x2D, 0, RS }, { Keyboard, 0x3A, 0, Back }, { Keyboard, 0x01, 0, Start }, { Mouse, Wheel, 1, Up },
        { Mouse, Wheel, 2, Down }, { Keyboard, 0x22, 0, Left }, { Keyboard, 0x0F, 0, Right },
    };

    struct StringData
    {
        int32_t references;
        int32_t length;
        char text[1];
    };

    inline std::atomic_bool PadLast{ false };
    inline std::atomic_uint Generation{};    // changes with the device or the button names
    inline std::atomic<const wchar_t*> Profile{ L"Menu" };
    inline std::atomic_int IconSet{};
    inline std::atomic_bool PanelShown{ false }, MenuShown{ true };
    inline ULONGLONG PadActive{};
    inline PadInput::ActivePad Reader;
    inline uint64_t (*LastActivity)(unsigned){};
    inline bool XidiLoaded{};
    inline uint8_t** Controls{};    // the controls (bindings of the profile) live at +0xEC of the object it points to
    inline SafetyHookInline BindingNameHook;
    inline StringData** (__cdecl* MakeString)(StringData**, const char*, ...){};
    inline void(__cdecl* FreeString)(void*){};

    inline bool Pad() { return PadLast.load(std::memory_order_relaxed); }

    inline ULONGLONG PadTime()
    {
        ULONGLONG time = PadActive;
        for (unsigned i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
            time = std::max<ULONGLONG>(time, LastActivity(i));
        return time;
    }

    inline std::string Language()
    {
        const auto tag = FixSettings().Get("MAIN.TextLanguage");
        if (!tag.empty() && tag != "auto")
            return tag;
        static constexpr std::pair<const char*, const char*> languages[] =
        {
            { "LangGerman.dta", "de" }, { "LangFrench.dta", "fr" }, { "LangItalian.dta", "it" },
            { "LangSpanish.dta", "es" }, { "LangEnglish.dta", "en" },
        };
        const auto folder = GetExeModulePath();
        for (const auto& [file, language] : languages)
        {
            if (std::filesystem::exists(folder / file))
                return language;
        }
        return "en";
    }

    // In the game's font (Windows-1252)
    inline std::string Text(const char* key)
    {
        const auto wide = asi_settings::text::Widen(RWGTAMenu::PluginText(FixSettings(), Language(), key));
        std::string result;
        for (wchar_t c : wide)
        {
            char mapped = '?';
            WideCharToMultiByte(1252, 0, &c, 1, &mapped, 1, "?", nullptr);
            result += mapped;
        }
        return result;
    }

    inline std::string Name(Button button)
    {
        switch (button)
        {
            case Up: return Text("pad.dpad") + " " + Text("pad.up");
            case Down: return Text("pad.dpad") + " " + Text("pad.down");
            case Left: return Text("pad.dpad") + " " + Text("pad.left");
            case Right: return Text("pad.dpad") + " " + Text("pad.right");
            case StickUp: return Text("pad.leftstick") + " " + Text("pad.up");
            case StickDown: return Text("pad.leftstick") + " " + Text("pad.down");
            case StickLeft: return Text("pad.leftstick") + " " + Text("pad.left");
            case StickRight: return Text("pad.leftstick") + " " + Text("pad.right");
            case None: return {};
            default: return Names[IconSet.load(std::memory_order_relaxed)][button];
        }
    }

    // The profile's bindings: 28 bytes each, the action at +0, the device at +4, the code at +6, the direction at +8
    inline uint8_t* BindingsBegin() { return *Controls ? *reinterpret_cast<uint8_t**>(*Controls + 0xEC + 4) : nullptr; }
    inline uint8_t* BindingsEnd() { return *Controls ? *reinterpret_cast<uint8_t**>(*Controls + 0xEC + 8) : nullptr; }

    // Standard setup 2 when Move forward (action 0) is on W
    inline bool SecondSetup()
    {
        const auto begin = BindingsBegin(), end = BindingsEnd();
        for (auto entry = begin; entry && entry < end; entry += 28)
        {
            if (*reinterpret_cast<int32_t*>(entry) == 0 && *reinterpret_cast<int32_t*>(entry + 16) == 0)
                return *reinterpret_cast<uint16_t*>(entry + 4) == Keyboard && *reinterpret_cast<uint16_t*>(entry + 6) == 0x11;
        }
        return false;
    }

    inline Button ButtonOf(const uint8_t* entry)
    {
        const auto device = *reinterpret_cast<const uint16_t*>(entry + 4);
        const auto code = *reinterpret_cast<const uint16_t*>(entry + 6);
        const auto direction = *reinterpret_cast<const int32_t*>(entry + 8);
        const auto find = [&](const auto& bindings)
        {
            for (const auto& binding : bindings)
            {
                if (binding.device == device && binding.code == code && (binding.code != Wheel || binding.direction == direction))
                    return binding.button;
            }
            return None;
        };
        return SecondSetup() ? find(Setup2) : find(Setup1);
    }

    // The name of a binding (Key setup's rows, the training hints' <Action_button> and the like): the controller's
    // button while it was used last
    inline StringData** __fastcall BindingName(void* controls, void*, StringData** out, int index)
    {
        const auto result = BindingNameHook.thiscall<StringData**>(controls, out, index);
        if (!Pad() || index < 0)
            return result;
        const auto begin = *reinterpret_cast<uint8_t**>(uintptr_t(controls) + 4);
        const auto end = *reinterpret_cast<uint8_t**>(uintptr_t(controls) + 8);
        // The game passes any number here (a key row that isn't bound yet holds garbage) and checks it itself
        if (!begin || end <= begin || uint32_t(index) >= uint32_t(end - begin) / 28)
            return result;
        const auto button = ButtonOf(begin + 28 * index);
        if (button == None)
            return result;
        if (*out && --(*out)->references == 0)
            FreeString(*out);
        *out = nullptr;
        MakeString(out, "%s", Name(button).c_str());
        return out;
    }

    // "Press space to continue ...": the button that continues (A in the menus' layout and in Standard setup 2's)
    inline bool ContinueText(const char* text, std::string& line)
    {
        if (!Pad() || !text)
            return false;
        static constexpr const char* words[] = { "space", "Espace", "Leertaste", "spazio", "espacio" };
        line = text;
        for (const auto word : words)
        {
            if (const auto at = line.find(word); at != line.npos)
            {
                line.replace(at, strlen(word), Name(A));
                return true;
            }
        }
        return false;
    }

    // Keys and mouse buttons (the game reads them through DirectInput, its window gets no key messages); Xidi's own
    // keys and mouse buttons come at the time of the controller input they stand for, so only a key pressed without
    // controller input counts
    inline void Keys()
    {
        static bool held[256]{};
        const auto window = FocusWindow.get();
        const bool front = window && GetForegroundWindow() == window;
        const bool fromPad = GetTickCount64() - PadTime() < 300;
        for (int key = VK_LBUTTON; key < 256; ++key)
        {
            const bool down = front && (GetAsyncKeyState(key) & 0x8000);
            if (down && !held[key] && !fromPad && Pad())
            {
                PadLast.store(false, std::memory_order_relaxed);
                ++Generation;
            }
            held[key] = down;
        }
    }

    // The screen the menus show: the Plugins panel, a menu window or play
    inline void Screen(bool panel, bool menu)
    {
        PanelShown.store(panel, std::memory_order_relaxed);
        MenuShown.store(menu, std::memory_order_relaxed);
    }

    // Once per frame
    inline void Frame()
    {
        // The game loads Xidi only for a joystick it was set to use; the menus need it from the start
        if (!XidiLoaded)
        {
            XidiLoaded = true;
            if (const auto xidi = LoadLibraryW((GetExeModulePath() / L"Xidi.32.dll").c_str()))
            {
                using RegisterProfileCallback = bool (*)(const wchar_t* (*)());
                using SendVibration = bool (*)(short, unsigned short, unsigned short);
                LastActivity = reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity"));
                if (const auto registerCallback = reinterpret_cast<RegisterProfileCallback>(GetProcAddress(xidi, "XidiRegisterProfileCallback")))
                    registerCallback([]() { return Profile.load(std::memory_order_relaxed); });
                // This starts Xidi's controller polling
                if (const auto vibration = reinterpret_cast<SendVibration>(GetProcAddress(xidi, "XidiSendVibration")))
                    vibration(-1, 0, 0);
            }
        }
        const wchar_t* profile = L"StandardSetup1";
        if (PanelShown.load(std::memory_order_relaxed))
            profile = L"Panel";
        else if (MenuShown.load(std::memory_order_relaxed))
            profile = L"Menu";
        else if (SecondSetup())
            profile = L"StandardSetup2";
        Profile.store(profile, std::memory_order_relaxed);

        XINPUT_STATE state{};
        if (Reader.Read(state))
        {
            const auto& pad = state.Gamepad;
            const auto moved = [](SHORT value) { return std::abs(int(value)) > 12000; };
            if (pad.wButtons || pad.bLeftTrigger > 40 || pad.bRightTrigger > 40 || moved(pad.sThumbLX) ||
                moved(pad.sThumbLY) || moved(pad.sThumbRX) || moved(pad.sThumbRY))
            {
                PadActive = GetTickCount64();
                if (!PadLast.exchange(true, std::memory_order_relaxed))
                    ++Generation;
            }
        }
        Keys();
    }

    inline void Init()
    {
        const auto refresh = []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            IconSet.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
            ++Generation;
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);
        Controls = *hook::pattern("A1 ? ? ? ? 8D B0 EC 00 00 00 56 E8").get_first<uint8_t**>(1);
        MakeString = reinterpret_cast<decltype(MakeString)>(hook::pattern("8B 44 24 08 81 EC 00 08 00 00").get_first());
        FreeString = reinterpret_cast<decltype(FreeString)>(hook::pattern("FF 74 24 04 E8 ? ? ? ? 59 C3 B8").get_first());
        auto name = hook::pattern("6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 83 EC 20 53 55 33 ED 56 89 6C 24 1C 8B 74 24 40 3B F5 57 0F 8C");
        BindingNameHook = safetyhook::create_inline(name.get_first(), BindingName);
        WFP::onGameProcessEvent() += Frame;
    }
}

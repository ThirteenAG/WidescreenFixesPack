module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include "Shared/RWGTA/FixMenu.hpp"
#include <atomic>
#include <filesystem>
#include <string>
#include <vector>
#include <cwctype>
#include <mutex>
#include <unordered_map>

export module Pad;

import Hud;

// The PC game reads only the keyboard and the mouse. The bundled Xidi (Xidi.32.dll and Xidi.ini next to TOD.exe)
// turns the controller into the default keys and mouse: the TotalOverdose profile in play, the Menu profile while a
// menu takes input (A Enter, B Escape, Y the menus' A key, the d-pad and left stick the arrows). While the controller
// was used last, the key names the game shows (the Controls pages' bindings, the menus' "[Esc]" key hints) name its
// buttons instead; after a key or mouse button they name the keys again.
export namespace TODPad
{
    enum Button { A, B, X, Y, LB, RB, LT, RT, LS, RS, Back, Start, Up, Down, Left, Right, StickUp, StickDown, StickLeft,
        StickRight, None };

    inline const char* const Names[3][12] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS", "Back", "Start" },
        { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Share", "Options" },
        { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "LS", "RS", "-", "+" },
    };

    // The keys of the game's key name list (its Keyboard text slot, alphabetical) the controller sends, in play
    // (Xidi.ini, profile TotalOverdose) and in the menus (profile Menu)
    struct Binding
    {
        int key;
        Button button;
    };
    constexpr Binding Play[] =
    {
        { 113, StickUp }, { 103, StickDown }, { 22, StickLeft }, { 31, StickRight },
        { 118, RT }, { 119, LT }, { 66, A }, { 99, A }, { 105, B }, { 96, X }, { 37, Y },
        { 120, LB }, { 123, RB }, { 64, LS }, { 54, RS }, { 108, Back }, { 36, Start },
        { 111, Up }, { 93, Up }, { 33, Down }, { 92, Down }, { 65, Left }, { 95, Left }, { 100, Right }, { 34, Right },
    };
    constexpr int EnterKey = 99;
    constexpr Binding Menu[] =
    {
        { 99, A }, { 89, A }, { 36, B }, { 22, Y }, { 111, Up }, { 33, Down }, { 65, Left }, { 100, Right },
    };

    inline std::atomic_bool PadLast{ false };
    inline std::atomic<const wchar_t*> Profile{ L"TotalOverdose" };
    inline std::atomic_int IconSet{};
    inline ULONGLONG PadActive{};
    inline PadInput::ActivePad Reader;
    inline uint64_t (*LastActivity)(unsigned){};
    inline uintptr_t* Game{};           // the game's main script object; +24 its fields, +728 the Keyboard text slot
    inline int Frames{}, MenuFrame{ -100 };
    inline std::vector<std::wstring> KeyNames;
    inline uintptr_t KeyNamesSlot{};
    inline std::string Language{ "en" };
    inline SafetyHookInline FetchHook, FormatHook;
    inline std::atomic<uint32_t> Generation{ 1 };   // changes with the last device and the button names
    inline std::unordered_map<uintptr_t, uint32_t> Drawn;
    inline std::mutex DrawnMutex;    // the generation each text box last laid its text out with

    inline bool Pad() { return PadLast.load(std::memory_order_relaxed); }

    inline void SetPad(bool pad)
    {
        if (PadLast.exchange(pad, std::memory_order_relaxed) != pad)
            Generation.fetch_add(1, std::memory_order_relaxed);
    }
    inline bool InMenu() { return Frames - MenuFrame <= 2; }

    inline ULONGLONG PadTime()
    {
        ULONGLONG time = PadActive;
        for (unsigned i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
            time = std::max<ULONGLONG>(time, LastActivity(i));
        return time;
    }

    inline std::wstring Text(const char* key)
    {
        return asi_settings::text::Widen(RWGTAMenu::PluginText(FixSettings(), Language, key));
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

    template <size_t N>
    inline Button Find(const Binding (&bindings)[N], int key)
    {
        for (const auto& binding : bindings)
        {
            if (binding.key == key)
                return binding.button;
        }
        return None;
    }

    inline uintptr_t KeyboardSlot()
    {
        const auto fields = *Game ? *reinterpret_cast<uintptr_t*>(*Game + 24) : 0;
        return fields ? *reinterpret_cast<uintptr_t*>(fields + 728) : 0;
    }

    // Key names compared by their letters and digits (the hints' texts space them differently)
    inline bool Same(const std::wstring& a, const std::wstring& b)
    {
        const auto simple = [](const std::wstring& text)
        {
            std::wstring out;
            for (const auto c : text)
            {
                if (iswalnum(c))
                    out += wchar_t(towlower(c));
            }
            return out;
        };
        return simple(a) == simple(b);
    }

    inline void Write(wchar_t* out, int length, const std::wstring& text)
    {
        const size_t count = std::min(text.size(), size_t(length - 1));
        std::copy_n(text.data(), count, out);
        out[count] = 0;
    }

    // A text with "[key]" hints, the keys named after the controller's buttons that send them
    inline std::wstring Hints(const std::wstring& text)
    {
        const auto keyboard = KeyboardSlot();
        if (!keyboard)
            return text;
        // The key names, to find the key a hint names
        if (KeyNamesSlot != keyboard)
        {
            KeyNamesSlot = keyboard;
            KeyNames.clear();
            const auto table = *reinterpret_cast<uintptr_t*>(keyboard + 88);
            const int count = table ? *reinterpret_cast<int*>(table + 52) : 0;
            for (int i = 0; i < count; ++i)
            {
                wchar_t name[64]{};
                FetchHook.unsafe_fastcall<int>(keyboard, nullptr, i, name, int(std::size(name)));
                KeyNames.emplace_back(name);
            }
        }
        std::wstring changed;
        for (size_t at = 0; at < text.size();)
        {
            const auto open = text.find(L'[', at), close = open == std::wstring::npos ? open : text.find(L']', open);
            if (close == std::wstring::npos)
            {
                changed += text.substr(at);
                break;
            }
            changed += text.substr(at, open + 1 - at);
            const auto key = text.substr(open + 1, close - open - 1);
            // The menus name Return "Enter"; a key the menu layout doesn't send is named after the play layout
            int index = Same(key, L"Enter") ? EnterKey : -1;
            for (size_t i = 0; i < KeyNames.size() && index < 0; ++i)
            {
                if (Same(KeyNames[i], key))
                    index = int(i);
            }
            Button button = index >= 0 && InMenu() ? Find(Menu, index) : None;
            if (button == None && index >= 0)
                button = Find(Play, index);
            changed += button != None ? Name(button) : key;
            changed += L']';
            at = close + 1;
        }
        return changed;
    }

    // A text of a text slot (sub_8FFD10): the key names of the Keyboard slot (the Controls pages' bindings)
    inline int __fastcall Fetch(uintptr_t slot, void* edx, int index, wchar_t* out, int length)
    {
        const int result = FetchHook.unsafe_fastcall<int>(slot, edx, index, out, length);
        if (Pad() && out && length > 1 && slot && slot == KeyboardSlot())
        {
            if (const auto button = Find(Play, index); button != None)
                Write(out, length, Name(button));
        }
        return result;
    }

    // A text box's text with its arguments filled in (sub_8FD410), as it is measured and drawn: its "[key]" hints
    inline int __fastcall Format(uintptr_t box, void* edx, const wchar_t* text, wchar_t* out, int length)
    {
        const int result = FormatHook.unsafe_fastcall<int>(box, edx, text, out, length);
        if (Pad() && out && length > 1 && std::wcschr(out, L'['))
        {
            const std::wstring original(out);
            auto changed = Hints(original);
            // A key line ("Back [Esc]") keeps at least the keys' width: the next one was placed after it with the
            // text it had when the screen opened
            if (original.ends_with(L']') && changed.size() < original.size())
                changed.append((original.size() - changed.size()) * 3 / 2, L' ');
            Write(out, length, changed);
        }
        return result;
    }

    // A text box draws (sub_8FE280) and lays its text out again when it changed: once more after the last device or the
    // button names changed
    inline void Draw(uintptr_t box)
    {
        const auto generation = Generation.load(std::memory_order_relaxed);
        std::lock_guard lock(DrawnMutex);
        if (auto& drawn = Drawn[box]; drawn != generation)
        {
            if (drawn)
                *reinterpret_cast<uint8_t*>(box + 20) |= 8;
            drawn = generation;
        }
        if (Drawn.size() > 4096)
            Drawn.clear();
    }

    // A key or mouse button down while the game is in front, with no controller input that could have sent it
    inline void Keyboard()
    {
        if (!Pad() || GetTickCount64() - PadTime() < 300)
            return;
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        if (process != GetCurrentProcessId())
            return;
        for (int key = VK_LBUTTON; key <= VK_OEM_CLEAR; ++key)
        {
            if (GetAsyncKeyState(key) & 0x8000)
            {
                SetPad(false);
                return;
            }
        }
    }

    // A menu took input this frame
    inline void MenuInput()
    {
        MenuFrame = Frames;
    }

    // Once per frame
    inline void Frame()
    {
        ++Frames;
        Profile.store(InMenu() ? L"Menu" : L"TotalOverdose", std::memory_order_relaxed);
        Keyboard();
        XINPUT_STATE state{};
        if (!Reader.Read(state))
            return;
        const auto& pad = state.Gamepad;
        const auto moved = [](SHORT value) { return std::abs(int(value)) > 12000; };
        if (pad.wButtons || pad.bLeftTrigger > 40 || pad.bRightTrigger > 40 || moved(pad.sThumbLX) || moved(pad.sThumbLY) ||
            moved(pad.sThumbRX) || moved(pad.sThumbRY))
        {
            PadActive = GetTickCount64();
            SetPad(true);
        }
    }

    inline void LoadXidi()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr, path, DWORD(std::size(path)));
        const auto xidi = LoadLibraryW((std::filesystem::path(path).parent_path() / L"Xidi.32.dll").c_str());
        if (!xidi)
            return;
        using RegisterProfileCallback = bool (*)(const wchar_t* (*)());
        if (const auto registerCallback = reinterpret_cast<RegisterProfileCallback>(GetProcAddress(xidi, "XidiRegisterProfileCallback")))
            registerCallback([]() { return Profile.load(std::memory_order_relaxed); });
        LastActivity = reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity"));
    }

    inline void Init(const std::string& language)
    {
        Language = language;
        const auto refresh = []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            IconSet.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
            Generation.fetch_add(1, std::memory_order_relaxed);
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);
        LoadXidi();

        auto game = hook::pattern("8B 15 ? ? ? ? 8B 42 18 8D 4C 24 14 51 8B 88 54 02 00 00 8B 51 18 8B 4A 3C 6A ED");
        Game = *game.get_first<uintptr_t*>(2); //0xA3B58C
        auto fetch = hook::pattern("8B 44 24 04 85 C0 7D 02 33 C0 8B 51 58 85 D2 74 0A 8B 52 34 3B C2 7C 03 8D 42 FF 8B 54 24 08 66 C7 02 00 00");
        FetchHook = safetyhook::create_inline(fetch.get_first(), Fetch); //0x8FFD10
        auto format = hook::pattern("83 EC 08 53 56 57 8B 7C 24 18 57 89 4C 24 10 E8");
        FormatHook = safetyhook::create_inline(format.get_first(), Format); //0x8FD410
        Hud::beforeText = Draw;
    }
}

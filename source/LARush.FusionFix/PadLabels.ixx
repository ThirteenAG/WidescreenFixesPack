module;
#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/ActivePad.hpp"
#include <map>
#include <string>

export module PadLabels;
import ComVars;
import Window;


export namespace LARushPadLabels
{
    inline SafetyHookMid DrawHook, MenuButtonsHook;
    inline SafetyHookInline TextHook, JoystickHook;
    inline std::atomic<int> IconMode{ 0 };

    inline const char* Button(int index, int family)
    {
        static constexpr const char* names[3][12]
        {
            { "[X]", "[B]", "[A]", "[Y]", "[LT]", "[RT]", "[LB]", "[RB]", "[VIEW]", "[MENU]", "[LS]", "[RS]" },
            { "[SQUARE]", "[CIRCLE]", "[CROSS]", "[TRIANGLE]", "[L2]", "[R2]", "[L1]", "[R1]", "[SHARE]", "[OPTIONS]", "[L3]", "[R3]" },
            { "[Y]", "[A]", "[B]", "[X]", "[ZL]", "[ZR]", "[L]", "[R]", "[-]", "[+]", "[LS]", "[RS]" }
        };
        return index >= 0 && index < 12 ? names[family][index] : nullptr;
    }

    // The bundled controller layout's button numbers (Button(n) in Xidi.ini, counted from 0)
    enum PadButton { PadX = 0, PadB = 1, PadA = 2, PadY = 3, PadStart = 9 };

    inline int Family()
    {
        return static_cast<int>(PadInput::ResolveFamily(std::clamp(IconMode.load(std::memory_order_relaxed), 0, 3))) - 1;
    }

    // Last device: the controller after controller input, keys and mouse after their input
    inline std::atomic_bool PadLast{ false };
    inline ULONGLONG PadActive{};
    inline uint64_t (*LastActivity)(unsigned){};
    inline uint64_t SeenActivity{};
    inline PadInput::ActivePad Reader;

    inline ULONGLONG PadTime()
    {
        ULONGLONG time = PadActive;
        for (unsigned i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
            time = std::max<ULONGLONG>(time, LastActivity(i));
        return time;
    }

    inline void Poll()
    {
        if (!LastActivity)
        {
            if (const auto xidi = GetModuleHandleW(L"Xidi.32.dll"))
                LastActivity = reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity"));
        }
        if (const auto time = PadTime(); time > SeenActivity)
        {
            SeenActivity = time;
            PadLast.store(true, std::memory_order_relaxed);
        }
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

    inline void Input(UINT message)
    {
        switch (message)
        {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_XBUTTONDOWN:
            case WM_MOUSEWHEEL:
                // Messages wait in the queue while movies and loading screens play: compare the time of the input
                if (PadLast.load(std::memory_order_relaxed) && int32_t(GetMessageTime() - DWORD(PadTime())) > 300)
                    PadLast.store(false, std::memory_order_relaxed);
                break;
        }
    }

    // The front end's texts: ids 0x80000800 + n are the n-th string of the language file
    namespace Text
    {
        constexpr uint32_t Title = 0x80000800, Advance = 0x80000806, Back = 0x8000083C, Cancel = 0x800008CE,
            Replay = 0x800008CF, Restart = 0x800008D0, Accept = 0x800008D1, View = 0x800008D2, Default = 0x800008D3;
    }

    // The legend's actions (the front end's emulated console controller): Start, B, A, Y. Screens that take Start also
    // take A, so the legend names A for both.
    enum class Action { None, Start, Back, Accept, Other };

    // The legend entry a mouse list index stands for: its action when clicked
    inline Action MouseAction(int index)
    {
        switch (index)
        {
            case 0: case 1: case 4: case 25: case 27: case 70: case 72:
                return Action::Start;
            case 5: case 6: case 7: case 8: case 9: case 10: case 16: case 21: case 24: case 26: case 68: case 69: case 71: case 73:
                return Action::Back;
            case 12: case 13: case 14: case 15: case 18: case 19: case 20: case 23:
                return Action::Accept;
            case 11: case 17: case 22:
                return Action::Other;
        }
        return Action::None;
    }

    struct Group
    {
        uint32_t count, first, mouseCount, mouseFirst;
        uintptr_t var;
        uint32_t style, flags, extra;
    };
    inline Group* Groups{};
    inline uint16_t* MouseList{};
    inline int32_t* DrawnGroup{};
    inline int32_t* DrawnItem{};
    inline int32_t* Language{};

    // The action of the legend entry being drawn, when it is one and its text fits the action
    inline Action LegendAction(uint32_t id)
    {
        Action expected = Action::None;
        switch (id)
        {
            case Text::Accept: case Text::Advance: case Text::View:
                expected = Action::Accept;
                break;
            case Text::Cancel: case Text::Back: case Text::Replay:
                expected = Action::Back;
                break;
            case Text::Restart: case Text::Default:
                expected = Action::Other;
                break;
            default:
                return Action::None;
        }
        const int group = *DrawnGroup, item = *DrawnItem;
        if (group >= 0 && group < 1024)
        {
            const auto& g = Groups[group];
            for (uint32_t i = 0; i < g.mouseCount && i < 64; ++i)
            {
                if (MouseList[g.mouseFirst + i] != item)
                    continue;
                const auto action = MouseAction(static_cast<int>(g.mouseFirst + i));
                // ADVANCE and ACCEPT can also be the Start action
                if (action == expected || (expected == Action::Accept && action == Action::Start))
                    return action;
                break;
            }
        }
        return expected;
    }

    inline int ActionButton(Action action)
    {
        switch (action)
        {
            case Action::Start:
            case Action::Accept: return PadA;
            case Action::Back: return PadB;
            case Action::Other: return PadY;
        }
        return -1;
    }

    inline std::string TitleText(const char* text, const char* button)
    {
        // The key the title names in each language: English, French, German, Italian, Spanish, (Russian), US English
        static constexpr const char* keys[] = { "SPACE", "ESPACE", "LEERTASTE", "SPAZIO", "LA BARRA ESPACIADORA", nullptr, "SPACE" };
        const int language = *Language;
        std::string result(text);
        if (language < 0 || language >= int(std::size(keys)) || !keys[language])
            return result;
        const auto at = result.find(keys[language]);
        if (at != std::string::npos)
            result.replace(at, std::strlen(keys[language]), button);
        return result;
    }

    inline const char* __cdecl TextFor(uintptr_t id)
    {
        const auto text = TextHook.ccall<const char*>(id);
        if (!PadLast.load(std::memory_order_relaxed) || !text || (id & 0x80000000) == 0)
            return text;

        // Texts handed to the front end stay at their address
        static std::map<std::tuple<uintptr_t, int, int>, std::string> texts;
        const int family = Family();
        if (id == Text::Title)
        {
            auto& result = texts[{ id, family, -1 }];
            if (result.empty())
            {
                std::string name = Button(PadStart, family);
                result = TitleText(text, name.substr(1, name.size() - 2).c_str());
            }
            return result.c_str();
        }
        const int button = ActionButton(LegendAction(static_cast<uint32_t>(id)));
        if (button < 0)
            return text;
        auto& result = texts[{ id, family, button }];
        if (result.empty())
            result = std::string(Button(button, family)) + " " + text;
        return result.c_str();
    }

    // The front end reads the controller into an emulated console controller. Its Y button (the legend's DEFAULT and
    // RESTART) has no controller binding in the menus, so only a click could reach them: the controller's Y gives it.
    inline int __fastcall ReadJoystick(uint8_t* input, void*)
    {
        const int result = JoystickHook.unsafe_thiscall<int>(input);
        constexpr size_t Enabled = 0x108, State = 0x81C, Buttons = 48, EmulatedY = 97;
        if (LARushWindow::GameState != 56 && *reinterpret_cast<int32_t*>(input + Enabled) &&
            (input[State + Buttons + PadY] & 0x80))
            input[EmulatedY] = 0xFF;
        return result;
    }

    inline void Init()
    {
        BindLiveSetting("MAIN.GamepadIcons", IconMode);
        // The gamepad menu defaults accept with Button 2 and go back with Button 3, which are B and A on the
        // bundled controller layout: swap the two records so A accepts and B goes back.
        auto menu = hook::pattern("8B 15 ? ? ? ? 6A 09 6A 00 6A 06 6A 02");
        MenuTable.SetAddress(*menu.get_first<uint8_t**>(2));
        MenuButtonsHook = safetyhook::create_mid(menu.get_first(), [](SafetyHookContext&)
        {
            constexpr size_t record = 148;
            auto table = MenuTable.get();
            std::swap_ranges(table + 4 * record, table + 5 * record, table + 5 * record);
        });

        auto records = hook::pattern("8D 8E ? ? ? ? 8B F9 8B D0 2B FA 8A 10 88 14 07 40 3A D3 75 ? 6A 40 8D 86");
        Bindings.SetAddress(*records.get_first<uint8_t*>(2));
        auto draw = hook::pattern("83 EC 5C 53 55 56 8B F0 57 8D 44 24 24 50 8D 4C 24 24 51 33 ED");
        DrawHook = safetyhook::create_mid(draw.get_first(), [](SafetyHookContext& regs)
        {
            // The joystick bindings page of the main menu and of the pause menu
            const int state = LARushWindow::GameState;
            if (state != 165 && state != 166)
                return;
            const auto text = static_cast<uintptr_t>(regs.eax);
            const auto first = reinterpret_cast<uintptr_t>(Bindings.get_ptr() + 64);
            if (text < first || text >= first + 13 * 208 || (text - first) % 208 != 0)
                return;
            const auto record = Bindings.get_ptr() + ((text - first) / 208) * 208;
            const int index = *reinterpret_cast<int32_t*>(record + 128);
            const int kind = *reinterpret_cast<int32_t*>(record + 132);
            const int family = Family();
            const char* label = kind == 2 ? Button(index, family) :
                kind == 3 ? "[LS LEFT]" : kind == 4 ? "[LS RIGHT]" : nullptr;
            if (label)
                regs.eax = reinterpret_cast<uintptr_t>(label);
        });

        // The title prompt and the menus' legend name the controller's buttons while it is in use
        auto mouse = hook::pattern("C1 E0 05 8B D0 56 8B B2 ? ? ? ? 33 C9 83 C8 FF 85 F6 7E ? 57 8B BA ? ? ? ? 53 8D 14 7D");
        Groups = reinterpret_cast<Group*>(*mouse.get_first<uintptr_t>(8) - offsetof(Group, mouseCount));
        MouseList = *mouse.get_first<uint16_t*>(32);
        auto drawn = hook::pattern("A1 ? ? ? ? 57 50 A1 ? ? ? ? E8 ? ? ? ? 8B F8 83 C4 04 83 FF FF");
        DrawnItem = *drawn.get_first<int32_t*>(1);
        DrawnGroup = *drawn.get_first<int32_t*>(8);
        auto font = hook::pattern("0F B7 05 ? ? ? ? 8B 04 85 ? ? ? ? 8B 0D ? ? ? ? 85 C9");
        Language = *font.get_first<int32_t*>(16);
        auto text = hook::pattern("8B 0D ? ? ? ? 8B 01 3B 05 ? ? ? ? 74 06 B8 ? ? ? ? C3 A1");
        TextHook = safetyhook::create_inline(text.get_first(), TextFor);
        auto joystick = hook::pattern("55 8B EC 83 E4 F8 81 EC 18 01 00 00 53 55 56 57 8B E9 E8 ? ? ? ? 8B D8 E8 ? ? ? ? 89 44 24 10 E8 ? ? ? ? 89 44 24 14 E8 ? ? ? ? 8B 85 08 01 00 00 85 C0 0F 84 ? ? ? ? 8D B5 1C 08 00 00");
        JoystickHook = safetyhook::create_inline(joystick.get_first(), ReadJoystick);

        XINPUT_STATE state{};
        DWORD slot = 0;
        PadLast.store(PadInput::Read(state, slot), std::memory_order_relaxed);
        LARushWindow::Input = Input;
        WFP::onGameProcessEvent() += []()
        {
            Poll();
        };
    }
}

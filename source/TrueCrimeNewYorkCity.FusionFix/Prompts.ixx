module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/PadInput.hpp"
#include <Xinput.h>
#include <dinput.h>

export module Prompts;

// Prompts and lessons name the player's controls through tokens ($INPUT_ATTACK$, ...): the game finds the action's
// keyboard binding in the current action map and names that key. While the controller was used last, the token
// names the controller button the same action map gives the action instead; keyboard or mouse input brings the key
// names back.
export namespace TCPrompts
{
    // DIACTIONA
    struct Action
    {
        uint32_t appData;
        uint32_t semantic;
        uint32_t flags;
        const char* name;
        GUID instance;
        uint32_t object;
        uint32_t how;
    };

    // The controller's buttons in the order the bundled Xidi numbers them, then the sticks and the d-pad
    enum Name { A, B, X, Y, LB, RB, Back, Start, LS, RS, LT, RT, Buttons, LeftStick = Buttons, RightStick, Dpad, Count };
    inline const char* const Names[3][Count] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "Back", "Start", "LS", "RS", "LT", "RT", "Left stick", "Right stick", "D-pad" },
        { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "Select", "Start", "L3", "R3", "L2", "R2", "Left stick", "Right stick", "D-pad" },
        { "B", "A", "Y", "X", "L", "R", "-", "+", "LS", "RS", "ZL", "ZR", "Left stick", "Right stick", "D-pad" },
    };

    inline std::atomic_bool PadActive{ false };
    inline std::atomic_int Family{ 0 };
    inline SafetyHookInline NameHook, TextHook;
    inline const int* FormatIndex = nullptr;
    inline const uint8_t* Formats = nullptr;    // the current action maps: the count, then the actions, 328 bytes apart

    // The game's console button bits to its action ids
    inline int ActionId(int mask)
    {
        switch (mask)
        {
            case 1: return 25;
            case 2: return 26;
            case 4: return 27;
            case 8: return 28;
            case 16: return 29;
            case 32: return 30;
            case 64: return 3;
            case 128: return 24;
            case 256: return 36;
            case 512: return 38;
            case 1024: return 37;
            case 2048: return 35;
            case 4096: return 32;
            case 0x2000: return 31;
            case 0x4000: return 34;
            case 0x8000: return 33;
        }
        return 0;
    }

    // A controller object as the bundled Xidi presents the controller: buttons A B X Y LB RB Back Start LS RS LT RT,
    // the sticks and the d-pad
    inline const char* ObjectName(uint32_t object)
    {
        const auto& names = Names[Family.load(std::memory_order_relaxed)];
        const uint32_t instance = (object >> 8) & 0xFFFF;
        if (object & (DIDFT_PSHBUTTON | DIDFT_TGLBUTTON))
            return instance < Buttons ? names[instance] : nullptr;
        if (object & DIDFT_POV)
            return names[Dpad];
        if (object & DIDFT_AXIS)
            return instance < 2 ? names[LeftStick] : names[RightStick];
        return nullptr;
    }

    inline const char* PadName(int mask)
    {
        // The d-pad directions come from the controller's d-pad, not from actions of their own
        switch (mask)
        {
            case 1: return "D-pad up";
            case 2: return "D-pad down";
            case 4: return "D-pad left";
            case 8: return "D-pad right";
        }
        const int id = ActionId(mask);
        const auto format = Formats + 328 * *FormatIndex;
        const auto count = *reinterpret_cast<const uint32_t*>(format);
        const auto actions = *reinterpret_cast<const Action* const*>(format + 4);
        if (!actions)
            return nullptr;
        for (uint32_t i = 0; i < count; ++i)
        {
            const auto& action = actions[i];
            const auto device = action.semantic >> 24;
            if (int(action.appData) != id || device == 0x81 || device == 0x82)
                continue;
            if (const auto name = ObjectName(action.object))
                return name;
        }
        return nullptr;
    }

    inline const char* __cdecl ButtonName(int mask)
    {
        const auto key = NameHook.ccall<const char*>(mask);
        if (!PadActive.load(std::memory_order_relaxed))
            return key;
        const auto name = PadName(mask);
        if (!name)
            return key;
        // Quoted like the game's key names
        static thread_local std::string quoted;
        quoted = key && key[0] == '\'' ? std::string("'") + name + "'" : std::string(name);
        return quoted.c_str();
    }

    // The stick and d-pad tokens ($INPUT_LSTICK$, $INPUT_RSTICK$, $INPUT_DPAD$) show the mouse and keyboard symbols of
    // the game's font; while the controller was used last they name the stick or the d-pad like the buttons
    inline void StickName(SafetyHookContext& regs)
    {
        if (regs.edx > 2 || !PadActive.load(std::memory_order_relaxed))
            return;
        static const std::array<std::array<std::string, 3>, 3> quoted = []
        {
            std::array<std::array<std::string, 3>, 3> names;
            for (int family = 0; family < 3; ++family)
            {
                for (int token = 0; token < 3; ++token)
                    names[family][token] = std::string("'") + Names[family][LeftStick + token] + "'";
            }
            return names;
        }();
        regs.eax = reinterpret_cast<uintptr_t>(quoted[Family.load(std::memory_order_relaxed)][regs.edx].c_str());
    }

    // The texts that ask for Enter by name: the title prompt and the controller notices. Screens keep the text they
    // looked up, so the text itself is rewritten in the loaded table when the device changes; the menus accept with A.
    struct EnterText
    {
        char* text;
        std::string keyboard;
        std::string shown;
    };
    inline std::mutex EnterMutex;
    inline std::vector<EnterText> EnterTexts;
    inline int ShownFamily = -1;    // the family the texts show, -1 the keyboard

    inline void WriteEnterText(EnterText& entry, int family)
    {
        // The table stays loaded for the whole game; a text that no longer reads as written is left alone
        if (entry.text != entry.shown)
            return;
        auto line = entry.keyboard;
        if (const auto at = line.find("ENTER"); family >= 0 && at != std::string::npos)
            line.replace(at, 5, Names[family][A]);
        line.resize(std::min(line.size(), entry.keyboard.size()));
        std::memset(entry.text, 0, entry.keyboard.size());
        std::memcpy(entry.text, line.data(), line.size());
        entry.shown = line;
    }

    inline void UpdateEnterTexts()
    {
        const int family = PadActive.load(std::memory_order_relaxed) ? Family.load(std::memory_order_relaxed) : -1;
        const std::lock_guard lock(EnterMutex);
        if (family == ShownFamily)
            return;
        ShownFamily = family;
        for (auto& entry : EnterTexts)
            WriteEnterText(entry, family);
    }

    inline char* __fastcall Text(void* table, void*, uint32_t hash, uint8_t* found)
    {
        const auto text = TextHook.thiscall<char*>(table, hash, found);
        if (!text || !(found ? *found : true))
            return text;
        switch (hash)
        {
            case 0x7CE38B0F:    // Press ENTER
            case 0xD2859D96:    // Please reconnect the controller and press ENTER to continue.
            case 0xE06B2979:    // Please press ENTER to begin.
            case 0xF7B1DAFA:    // Please reconnect the controller to any controller port and press ENTER to continue.
                break;
            default:
                return text;
        }
        const std::lock_guard lock(EnterMutex);
        if (std::ranges::none_of(EnterTexts, [text](const EnterText& entry) { return entry.text == text; }))
        {
            EnterTexts.push_back({ text, text, text });
            if (ShownFamily >= 0)
                WriteEnterText(EnterTexts.back(), ShownFamily);
        }
        return text;
    }

    // Keyboard and mouse input from the window
    inline void Message(UINT message, LPARAM lParam)
    {
        static LPARAM cursor = -1;
        switch (message)
        {
            case WM_KEYDOWN: case WM_SYSKEYDOWN:
            case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN: case WM_MOUSEWHEEL:
                PadActive.store(false, std::memory_order_relaxed);
                break;
            case WM_MOUSEMOVE:
                if (cursor != -1 && cursor != lParam)
                    PadActive.store(false, std::memory_order_relaxed);
                cursor = lParam;
                break;
        }
    }

    inline void MouseMoved(long x, long y)
    {
        if (x || y)
            PadActive.store(false, std::memory_order_relaxed);
    }

    inline void Pad(const XINPUT_GAMEPAD& pad, XINPUT_GAMEPAD& last)
    {
        const auto outside = [](SHORT x, SHORT y, int deadZone)
        {
            return int64_t(x) * x + int64_t(y) * y > int64_t(deadZone) * deadZone;
        };
        const auto pulled = [](BYTE trigger) { return trigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD; };
        if ((pad.wButtons & ~last.wButtons) || (pulled(pad.bLeftTrigger) && !pulled(last.bLeftTrigger)) ||
            (pulled(pad.bRightTrigger) && !pulled(last.bRightTrigger)) ||
            (outside(pad.sThumbLX, pad.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) &&
                !outside(last.sThumbLX, last.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE)) ||
            (outside(pad.sThumbRX, pad.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE) &&
                !outside(last.sThumbRX, last.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE)))
            PadActive.store(true, std::memory_order_relaxed);
        last = pad;
    }

    // New input on a controller; a missing controller is looked for again every half second
    inline void PollPads()
    {
        const auto getState = PadInput::XInput().getState;
        if (!getState)
            return;
        static std::array<XINPUT_GAMEPAD, XUSER_MAX_COUNT> previous{};
        static std::array<ULONGLONG, XUSER_MAX_COUNT> retryAt{};
        const auto now = GetTickCount64();
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot)
        {
            if (now < retryAt[slot])
                continue;
            XINPUT_STATE state{};
            if (getState(slot, &state) != ERROR_SUCCESS)
            {
                previous[slot] = {};
                retryAt[slot] = now + 500;
                continue;
            }
            Pad(state.Gamepad, previous[slot]);
        }
    }

    // The names the controller mapping dialog shows for the controller's buttons and sticks, by element of the
    // bundled Xidi: sticks, d-pad, triggers, A B X Y LB RB Back Start LS RS
    inline void ElementLabels()
    {
        using SetLabel = void(__cdecl*)(int, const char*);
        const auto module = GetModuleHandleW(L"Xidi.32.dll");
        const auto label = module ? reinterpret_cast<SetLabel>(GetProcAddress(module, "XidiSetButtonLabel")) : nullptr;
        if (!label)
            return;
        static constexpr const char* sticks[] =
        {
            "Left stick X", "Left stick Y", "Right stick X", "Right stick Y", "D-pad up", "D-pad down", "D-pad left", "D-pad right"
        };
        const auto& names = Names[Family.load(std::memory_order_relaxed)];
        for (int i = 0; i < int(std::size(sticks)); ++i)
            label(i, sticks[i]);
        label(8, names[LT]);
        label(9, names[RT]);
        for (int i = A; i <= RS; ++i)
            label(10 + i, names[i]);
    }

    inline void Init()
    {
        const auto refresh = []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            Family.store(set == 0 ? 0 : set - 1, std::memory_order_relaxed);
            ElementLabels();
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);

        // The name of the key bound to a console button's action in the current action map
        auto name = hook::pattern("A1 ? ? ? ? 8B 54 24 04 8D 0C 80 8D 0C C8 03 C9 56 57 03 C9 8B BC 09 ? ? ? ? 03 C9 52 E8");
        FormatIndex = *name.get_first<const int*>(1);
        Formats = *name.get_first<const uint8_t*>(24) - 4;
        NameHook = safetyhook::create_inline(name.get_first(), ButtonName);
        // The localized text of a hash
        auto text = hook::pattern("56 57 8B 7C 24 0C 8D 44 24 0C 50 8B F1 57 8D 4E 54 E8");
        TextHook = safetyhook::create_inline(text.get_first(), Text);
        // The text of a stick or d-pad token: eax the symbol, edx 0 left stick, 1 right stick, 2 d-pad
        auto stick = hook::pattern("83 EC 34 55 8B 6C 24 3C 56 57 8B F0 33 C0 83 FA 06");
        static auto stickName = safetyhook::create_mid(stick.get_first(), StickName);
        WFP::onGameProcessEvent() += []()
        {
            PollPads();
            UpdateEnterTexts();
        };
    }
}

class PromptNames
{
public:
    PromptNames()
    {
        WFP::onInitEvent() += []() { TCPrompts::Init(); };
    }
} PromptNames;

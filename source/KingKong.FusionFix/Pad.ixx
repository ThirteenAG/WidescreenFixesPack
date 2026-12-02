module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <joystickapi.h>
#include <Xinput.h>
#include <array>
#include <map>
#include <string>

export module Pad;

// Button names in the game's texts. Texts name buttons with variables ("%%eBtn_Cross_1%: Validate", "Press
// %%eBtn_Space_en% to continue") that the game sets to the key names of the character's bindings; the names of the
// controller bindings are set as variables ending in _J, which only the controls page's joystick list shows (named in
// the chosen family here). While the controller is the last device used, the key variables take the controller's
// names (in the family MAIN.GamepadIcons picks); keys or the mouse bring back the key names. A text takes the
// variables' values when it is set, so the texts on screen that name buttons are set again when the device changes.
export namespace KongPad
{
    inline std::atomic<int> Family{ 0 };
    inline std::atomic_bool PadLast{ false };
    inline DWORD PadTime{};
    inline uint64_t (*LastActivity)(unsigned){};
    inline uint64_t SeenActivity{};

    inline SafetyHookInline RegisterHook, SetTextHook, FreeTextHook;
    inline void* SetTextAddress{};
    inline uintptr_t (__cdecl* TextModel)(uintptr_t object){};      // a text object's text model, or null
    inline void (__cdecl* SetSize)(uintptr_t object, int line, int first, int last, const float* size){};

    // A text model: +0x1C its letters (16 bytes: flags with the character in the low 12 bits and the font page above, x, y, width, height,
    // colour), +0x20 its lines (48 bytes: +1 flags, +4 first letter, +6 letter count)
    struct Letter
    {
        uint32_t flags;
        int16_t x, y, w, h;
        uint32_t color;
    };
    static_assert(sizeof(Letter) == 16);

    // Sets a text again with the size and colour the game gave its letters (setting a text resets them)
    inline void SetAgain(uintptr_t object, int line, const char* text)
    {
        const auto model = TextModel(object);
        const auto lines = model ? *reinterpret_cast<uint8_t**>(model + 0x20) : nullptr;
        if (!lines)
            return;
        auto* string = lines + 48 * line;
        auto* letters = *reinterpret_cast<Letter**>(model + 0x1C);
        const auto count = *reinterpret_cast<uint16_t*>(string + 6);
        if (!letters || !count)
            return;
        const Letter style = letters[*reinterpret_cast<uint16_t*>(string + 4)];
        SetTextHook.ccall<void>(object, line, text);
        letters = *reinterpret_cast<Letter**>(model + 0x1C);
        const auto first = *reinterpret_cast<uint16_t*>(string + 4);
        // The new letters have the default look: they take the old letters' font page and colour, then their size,
        // each glyph in its proportions as the game sizes its texts: once at a known scale to measure the old first
        // letter's glyph, then at the old letters' scale
        const auto number = *reinterpret_cast<uint16_t*>(string + 6);
        for (uint16_t i = 0; i < number; ++i)
        {
            auto& letter = letters[first + i];
            letter.flags = (letter.flags & 0xFFF) | (style.flags & ~0xFFFu);
            letter.color = style.color;
        }
        const float measure[2]{ -1.0f, 1.0f };
        SetSize(object, line, 0, -1, measure);
        auto height = letters[first].h;
        for (uint16_t i = 0; i < number; ++i)
        {
            if ((letters[first + i].flags & 0xFFF) == (style.flags & 0xFFF))
            {
                height = letters[first + i].h;
                break;
            }
        }
        if (height > 0)
        {
            const float size[2]{ -1.0f, float(style.h) / height };
            SetSize(object, line, 0, -1, size);
        }
    }

    // The texts naming buttons, by text object and line, with the model they were set in
    struct ShownText
    {
        uintptr_t model;
        std::string text;
    };
    inline std::map<std::pair<uintptr_t, int>, ShownText> Texts;

    inline void __cdecl SetText(uintptr_t object, int line, const char* text)
    {
        if (text && std::strstr(text, "%%eBtn_"))
            Texts[{ object, line }] = { TextModel(object), text };
        else
            Texts.erase({ object, line });
        SetTextHook.ccall<void>(object, line, text);
    }

    // A text model freed with its object: its texts are gone
    inline void __cdecl FreeText(uintptr_t model)
    {
        std::erase_if(Texts, [model](const auto& entry) { return entry.second.model == model; });
        FreeTextHook.ccall<void>(model);
    }

    inline std::map<std::string, std::string> Keys;     // a key variable and the key name the game set
    inline std::map<std::string, std::string> Pads;     // a button variable without suffix and its controller name
    inline bool Changed = false;
    inline bool Shown = false;      // the key variables hold the controller's names
    inline int ShownFamily = -1;

    // The button names of the bundled controller layout, as the settings application and the fix name them
    inline std::string FamilyName(std::string name)
    {
        static constexpr const char* xbox[] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Back", "Start", "LS", "RS" };
        static constexpr const char* playstation[] = { "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L2", "R2",
            "Share", "Options", "L3", "R3" };
        static constexpr const char* nintendo[] = { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "-", "+", "LS", "RS" };
        static constexpr const char* dpad[] = { "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right" };
        int index = -1;
        // "Joy button 3" as DirectInput names it, "(X)" as the fix's controller defaults and settings application do
        if (name.starts_with("Joy button "))
        {
            const int button = std::atoi(name.c_str() + 11) - 1;
            if (button >= 12 && button < 16)
                return std::string("(") + dpad[button - 12] + ")";
            index = button >= 0 && button < 12 ? button : -1;
        }
        else if (name.size() > 2 && name.front() == '(' && name.back() == ')')
        {
            const auto inner = name.substr(1, name.size() - 2);
            for (int i = 0; i < 12; ++i)
            {
                if (inner == xbox[i])
                    index = i;
            }
        }
        if (index < 0)
            return name;
        const int family = Family.load(std::memory_order_relaxed);
        return std::string("(") + (family == 2 ? playstation[index] : family == 3 ? nintendo[index] : xbox[index]) + ")";
    }

    // The texts' key variables: eBtn_Cross and eBtn_Cross_1 name the key of eBtn_Cross; _2 and _3 are the controls
    // page's lists of the two key sets and keep their keys
    inline std::string Base(const std::string& name)
    {
        if (name.ends_with("_2") || name.ends_with("_3"))
            return {};
        return name.ends_with("_1") ? name.substr(0, name.size() - 2) : name;
    }

    inline std::string PadValue(const std::string& name)
    {
        // Space continues on the screens that ask for it; the controller's A does too
        if (name.starts_with("eBtn_Space_"))
            return FamilyName("(A)");
        const auto base = Base(name);
        if (base.empty())
            return {};
        const auto found = Pads.find(base);
        if (found == Pads.end() || found->second.empty())
            return {};
        return FamilyName(found->second);
    }

    inline unsigned __cdecl Register(const char* name, const char* value)
    {
        const std::string variable(name ? name : "");
        if (variable.starts_with("eBtn_"))
        {
            Changed = true;
            if (variable.ends_with("_J"))
            {
                // The controls page's joystick list names the buttons in the chosen family
                Pads[variable.substr(0, variable.size() - 2)] = value ? value : "";
                const auto name = FamilyName(value ? value : "");
                return RegisterHook.ccall<unsigned>(variable.c_str(), name.c_str());
            }
            else
            {
                Keys[variable] = value ? value : "";
                if (Shown)
                {
                    if (const auto pad = PadValue(variable); !pad.empty())
                        return RegisterHook.ccall<unsigned>(name, pad.c_str());
                }
            }
        }
        return RegisterHook.ccall<unsigned>(name, value);
    }

    // Each frame
    inline void Update()
    {
        if (!LastActivity)
        {
            if (const auto xidi = GetModuleHandleW(L"Xidi.32.dll"))
                LastActivity = reinterpret_cast<decltype(LastActivity)>(GetProcAddress(xidi, "XidiGetLastControllerActivity"));
        }
        for (unsigned i = 0; LastActivity && i < XUSER_MAX_COUNT; ++i)
        {
            if (const auto time = LastActivity(i); time > SeenActivity)
            {
                SeenActivity = time;
                PadTime = GetTickCount();
                PadLast.store(true, std::memory_order_relaxed);
            }
        }

        // Keys and mouse buttons, read as the game reads the keyboard: a key going down switches back to the keys
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        static std::array<bool, 256> held{};
        for (int key = 1; key < 255; ++key)
        {
            const bool down = process == GetCurrentProcessId() && (GetAsyncKeyState(key) & 0x8000) != 0;
            if (down && !held[key] && int32_t(GetTickCount() - PadTime) > 300)
                PadLast.store(false, std::memory_order_relaxed);
            held[key] = down;
        }

        // The game finds the text setter by its bytes while it starts, so it is hooked on the first frame
        if (!SetTextHook)
            SetTextHook = safetyhook::create_inline(SetTextAddress, SetText);

        const bool pad = PadLast.load(std::memory_order_relaxed);
        const int family = Family.load(std::memory_order_relaxed);
        if (pad == Shown && family == ShownFamily && !Changed)
            return;
        const bool device = pad != Shown || family != ShownFamily;
        Shown = pad;
        ShownFamily = family;
        Changed = false;
        for (const auto& [variable, key] : Keys)
        {
            const auto value = pad ? PadValue(variable) : std::string();
            RegisterHook.ccall<unsigned>(variable.c_str(), value.empty() ? key.c_str() : value.c_str());
        }
        for (const auto& [variable, name] : Pads)
            RegisterHook.ccall<unsigned>((variable + "_J").c_str(), FamilyName(name).c_str());
        if (!device)
            return;
        // The texts on screen take the new names
        const auto texts = Texts;
        for (const auto& [where, shown] : texts)
        {
            if (shown.model && TextModel(where.first) == shown.model)
                SetAgain(where.first, where.second, shown.text.c_str());
        }
    }

    // The controller as the game reads it: a button pressed or a stick moved since the last read
    inline void Joystick(const JOYINFOEX& state)
    {
        static JOYINFOEX last{};
        const auto moved = [](DWORD value, DWORD before) { return std::abs(int(value) - int(before)) > 0x3000; };
        if ((state.dwButtons & ~last.dwButtons) || moved(state.dwXpos, last.dwXpos) || moved(state.dwYpos, last.dwYpos) ||
            moved(state.dwZpos, last.dwZpos) || moved(state.dwRpos, last.dwRpos) || state.dwPOV != last.dwPOV)
        {
            PadTime = GetTickCount();
            PadLast.store(true, std::memory_order_relaxed);
        }
        last = state;
    }

    inline void Init()
    {
        const auto refresh = []()
        {
            const int set = std::clamp(FixSettings().Int("MAIN.GamepadIcons"), 0, 3);
            Family.store(set == 0 ? 1 : set, std::memory_order_relaxed);
        };
        refresh();
        FixSettings().OnChange("MAIN.GamepadIcons", refresh);

        // The text variables: name, value (copied)
        auto variable = hook::pattern("A1 ? ? ? ? 85 C0 57 75 22 33 C0 B9 00 01 00 00 BF ? ? ? ? F3 AB 33 FF 89 3D");
        RegisterHook = safetyhook::create_inline(variable.get_first(), Register);
        // A text object's text: object, line, text
        SetTextAddress = hook::get_pattern("53 8B 5C 24 10 85 DB 0F 84 ? ? ? ? 56 57 8B 7C 24 10 57 E8");
        TextModel = reinterpret_cast<decltype(TextModel)>(hook::get_pattern("8B 44 24 04 85 C0 74 19 8B 08 F6 C5 40 74 12 8B 40 14 8B 08 8B 01 85 C0 74 07 8B 10 83 3A 0A 74 02 33 C0 C3"));
        SetSize = reinterpret_cast<decltype(SetSize)>(hook::get_pattern("8B 44 24 04 83 EC 08 85 C0 0F 84 ? ? ? ? 8B 08"));
        // Freeing a text model
        auto free = hook::pattern("56 8B 74 24 08 85 F6 74 ? 8B 06 83 38 0A 75 ? 8B 46 04 85 C0 7F");
        FreeTextHook = safetyhook::create_inline(free.get_first(), FreeText);
    }
}

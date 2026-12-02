module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>
#include <string>

export module Pad;

// The Advanced controls page names the controller's bindings by their DirectInput objects ("AXIS LY-", "BTN 1",
// "AXIS 6+"). With the bundled Xidi layout these are the controller's sticks, triggers, buttons and D-pad: the page
// names them after the controller instead, in the style MAIN.GamepadIcons picks.
export namespace USMPad
{
    // Xidi.ini: buttons 1-10 A B X Y LB RB Back Start LS RS
    inline const char* const Buttons[3][10] =
    {
        { "A", "B", "X", "Y", "LB", "RB", "BACK", "START", "LS", "RS" },
        { "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "SHARE", "OPTIONS", "L3", "R3" },
        { "B", "A", "Y", "X", "L", "R", "-", "+", "LS", "RS" },
    };
    inline const char* const Triggers[3][2] = { { "LT", "RT" }, { "L2", "R2" }, { "ZL", "ZR" } };

    inline std::atomic_int IconSet{};
    inline SafetyHookInline NameHook;
    inline char Buffer[4][32]{};
    inline unsigned NextBuffer{};

    // The controller's name of a gamepad object code (sub_820890): 1-16 axes (1/2 X+/-, 3/4 Y+/-, then Z, X/Y/Z
    // rotation as +/- pairs), 17-20 the D-pad (X+, X-, Y+, Y-), 21 on buttons. Short, like the column's own names:
    // L- the left stick, R- the right stick, D- the D-pad
    inline const char* Name(unsigned code)
    {
        const int set = IconSet.load(std::memory_order_relaxed);
        switch (code)
        {
            case 1: return "L-RIGHT";
            case 2: return "L-LEFT";
            case 3: return "L-DOWN";
            case 4: return "L-UP";
            case 5: case 6: return Triggers[set][0];
            case 7: return "R-RIGHT";
            case 8: return "R-LEFT";
            case 9: return "R-DOWN";
            case 10: return "R-UP";
            case 11: case 12: return Triggers[set][1];
            case 17: return "D-RIGHT";
            case 18: return "D-LEFT";
            case 19: return "D-DOWN";
            case 20: return "D-UP";
            default: break;
        }
        if (code >= 21 && code < 21 + std::size(Buttons[0]))
            return Buttons[set][code - 21];
        return nullptr;
    }

    inline const char* __fastcall BindingName(void* input, void* edx, int device, unsigned code)
    {
        if (device >= 3 && device <= 12)
        {
            if (const auto name = Name(code))
            {
                auto& out = Buffer[NextBuffer++ % std::size(Buffer)];
                strcpy_s(out, name);
                return out;
            }
        }
        return NameHook.unsafe_fastcall<const char*>(input, edx, device, code);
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
        auto name = hook::pattern("8B 54 24 08 83 FA FF 56 8B F1 0F 84 ? ? ? ? 81 FA FF FF 00 00 0F 84");
        NameHook = safetyhook::create_inline(name.get_first(), BindingName); //0x820890
    }
}

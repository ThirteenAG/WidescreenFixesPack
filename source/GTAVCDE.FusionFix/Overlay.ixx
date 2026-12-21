module;

#include "stdafx.h"
#ifdef ASI_OVERLAY
#include "Shared/RWGTA/DefinitiveOverlay.hpp"
#endif

export module DevOverlay;

#ifdef ASI_OVERLAY
export bool DebugMessage(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    return DefinitiveOverlay::Message(hwnd, msg, w, l);
}

namespace
{
    using namespace DefinitiveOverlay;

    uintptr_t UpdatePad(uint8_t* pad)
    {
        auto result = padHook.ccall<uintptr_t>(pad);
        FilterPad(pad, 84);
        return result;
    }

    void Install()
    {
        // The game copies the view to the Unreal transform in this block.
        viewHook = safetyhook::create_mid(Find("F3 0F 10 43 30 F3 0F 11 83 90 08 00 00 F3 0F 10 4B 34 F3 0F 11 83 8C 06 00 00"), [](SafetyHookContext& c)
        {
            Camera(*reinterpret_cast<Matrix*>(c.rbx));
        });
        padHook = safetyhook::create_inline(Find("4C 8B DC 49 89 6B 18 49 89 7B 20 41 56 48 81 EC 80 00 00 00 0F 10 41 38 0F B7 41 60"), UpdatePad);

        auto clock = Find("44 0F B6 05 ? ? ? ? 44 8B D1 0F B6 0D ? ? ? ? 45 03 C2 41 83 F8 3C");
        auto hours = Relative<uint8_t>(clock + 14);
        auto minutes = Relative<uint8_t>(clock + 4);
        auto scale = Relative<float>(Find("F3 0F 10 05 ? ? ? ? 0F 2F 05 ? ? ? ? 73 0C F3 0F 58 C0 F3 0F 11 05 ? ? ? ? C3", 4));
        auto force = Find("66 89 0D ? ? ? ? 66 89 0D ? ? ? ? 66 89 0D ? ? ? ? 66 83 F9 02 74 1C 66 83 F9 05");
        auto current = Relative<int16_t>(force + 17);
        auto health = Find("0F B6 05 ? ? ? ? 4C 8D 0D ? ? ? ? 48 69 D0 A8 01 00 00 0F B6 05 ? ? ? ? 66 0F 6E C0 4A 8B 04 0A 0F 5B C0 F3 0F 11 80 E4 04 00 00");
        auto index = Relative<uint8_t>(health + 3);
        auto players = Relative<uint8_t>(health + 10);
        auto spawn = Relative<void(int)>(Find("B9 BE 00 00 00 E9 ? ? ? ? CC CC CC CC CC CC B9 9B 00 00 00 E9", 6));
        actions = {
            { "Restore health", reinterpret_cast<void(*)()>(health) },
            { "Restore armour", reinterpret_cast<void(*)()>(Find("0F B6 05 ? ? ? ? 48 8D 0D ? ? ? ? 66 0F 6E C0 0F B6 05 ? ? ? ? 48 69 C0 A8 01 00 00 0F 5B C0 48 8B 04 08 F3 0F 11 80 E8 04 00 00", -118)) },
            { "Weapon set 1", reinterpret_cast<void(*)()>(Find("45 33 C0 B9 03 01 00 00 41 8D 50 01 E8 ? ? ? ? 45 33 C0 B9 08 01 00 00", -118)) },
            { "Add two stars", reinterpret_cast<void(*)()>(Find("0F B6 05 ? ? ? ? 48 8D 0D ? ? ? ? 48 69 C0 A8 01 00 00 BA 06 00 00 00 48 8B 04 08 48 8B 98 98 08 00 00", -118)) },
            { "Clear wanted level", reinterpret_cast<void(*)()>(Find("0F B6 05 ? ? ? ? 48 8D 0D ? ? ? ? 48 69 C0 A8 01 00 00 33 D2 48 8B 04 08 48 8B 98 98 08 00 00 48 8B CB E8 ? ? ? ? 48 8B CB 48 83 C4 40", -118)) },
            { "Spawn Rhino", [spawn] { spawn(162); } },
            { "Spawn Hotring Racer", [spawn] { spawn(232); } }
        };
        WFP::onGameProcessEvent() += [=]()
        {
            auto player = *reinterpret_cast<uint8_t**>(players + 424 * *index);
            Travel<false>(player, player && player[1368], 1360);
            Process(hours, minutes, scale, current, reinterpret_cast<void(*)(int16_t)>(force),
                player && *reinterpret_cast<void**>(player + 2200));
        };
        Init({ "Sunny", "Cloudy", "Rainy", "Foggy", "Extra sunny", "Hurricane" });
    }

    struct Registration
    {
        Registration()
        {
            WFP::onInitEvent() += Install;
        }
    } registration;
}
#endif

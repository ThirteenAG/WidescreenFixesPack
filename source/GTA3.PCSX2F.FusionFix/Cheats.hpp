#pragma once
#include "Shared/Console/Ps2TypedCheats.hpp"

extern "C"
{
    char CheatString[CheatStringLen] = { 1 };
    console::CheatEvents CheatStringV2{};
}

namespace controls
{
    constexpr uintptr_t pad = 0x508F40;
    pcsx2::GameFunction<void(uintptr_t, int)> addButton;
    pcsx2::GameFunction<void()> updatePads;
    pcsx2::GameCallback<void()> updateCallback;
    console::TypedCheats typed;

    struct Cheat
    {
        const char* keyword;
        const char* buttons;
    };

    constexpr Cheat cheats[] = {
        { "GUNSGUNSGUNS", "4414LDRULDRU" },
        { "IFIWEREARICHMAN", "4411LDRULDRU" },
        { "TURTOISE", "4412LDRULDRU" },
        { "GESUNDHEIT", "4413LDRULDRU" },
        { "MOREPOLICEPLEASE", "4414LRLRLR" },
        { "NOPOLICEPLEASE", "4414UDUDUD" },
        { "SKINCANCERFORME", "1234432T" },
        { "ILIKESCOTLAND", "1234432S" },
        { "ILOVESCOTLAND", "1234432C" },
        { "PEASOUP", "1234432X" },
        { "GIVEUSATANK", "CCCCCC321TCT" },
        { "MADWEATHER", "CCCSSSSS1TCT" },
        { "BANGBANGBANG", "241324TSCT21" },
        { "ILIKEDRESSINGUP", "RDLU12ULDR" },
        { "ITSALLGOINGMAAAD", "DULUX3421" },
        { "NOBODYLIKESME", "DULUX3412" },
        { "WEAPONSFORALL", "43TX21UD" },
        { "TIMEFLIESWHENYOU", "TURDS12" },
        { "BOOOOORING", "TURDS34" },
        { "ANICESETOFWHEELS", "11S4T1T" },
        { "CHITTYCHITTYBB", "R4C32D13" },
        { "CORNERSLIKEMAD", "3141L33T" },
        { "NASTYLIMBSCHEAT", "S1CD13TR1X" },
        { "TORTOISE", "4412LDRULDRU" }
    };

    void Activate(const Cheat& cheat)
    {
        for (auto button = cheat.buttons; *button; ++button)
            addButton(pad, *button);
    }

    bool Match(const char* history)
    {
        for (const auto& cheat : cheats)
        {
            if (console::TypedCheats::matches(history, cheat.keyword))
            {
                Activate(cheat);
                return true;
            }
        }
        return false;
    }
}

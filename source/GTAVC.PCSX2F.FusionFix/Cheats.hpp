#pragma once
#include "Shared/Console/Ps2TypedCheats.hpp"

extern "C"
{
    char CheatString[CheatStringLen] = { 1 };
    console::CheatEvents CheatStringV2{};
}

namespace vc
{
    constexpr uintptr_t pad = 0x5CA880;
    pcsx2::GameFunction<void(uintptr_t, int)> addButton;
    console::TypedCheats typed;

    struct Cheat
    {
        const char* keyword;
        const char* buttons;
    };

    constexpr Cheat cheats[] = {
        { "THUGSTOOLS", "3414LDRULDRU" },
        { "PROFESSIONALTOOLS", "3414LDRULDDL" },
        { "NUTTERTOOLS", "3414LDRULDDD" },
        { "PANZER", "CC1CCC123TCT" },
        { "PRECIOUSPROTECTION", "341XLDRULDRU" },
        { "ASPIRINE", "341CLDRULDRU" },
        { "YOUWONTTAKEMEALIVE", "33C4LRLRLR" },
        { "LEAVEMEALONE", "33C4UDUDUD" },
        { "APLEASANTDAY", "4X11222T" },
        { "ALOVELYDAY", "4X11222D" },
        { "ABITDRIEG", "4X11222S" },
        { "CATSANDDOGS", "4X11222C" },
        { "CANTSEEATHING", "4X11222X" },
        { "SEAWAYS", "R4C32S34" },
        { "BIGBANG", "423124STCT21" },
        { "COMEFLYWITHME", "R4C32D13" },
        { "GRIPISEVERYTHING", "T33L3141" },
        { "GETTHEREFAST", "R2D22X31CL" },
        { "THELASTRIDE", "D4D32L31LR" },
        { "ROCKANDROLLCAR", "4U2LL31CR" },
        { "RUBBISHCAR", "C3C3LL31CR" },
        { "BETTERTHANWALKING", "C1U32X31CX" },
        { "MIAMITRAFFIC", "4C32L3142" },
        { "GREENLIGHT", "R3U22L3133" },
        { "AHAIRDRESSERSCAR", "C1D2LX31RC" },
        { "IWANTITPAINTEDBLACK", "C2U3LX31LC" },
        { "FANNYMAGNET", "CX114XXCT" },
        { "LIFEISPASSINGMEBY", "CC1S1SSS1TCT" },
        { "ONSPEED", "TURD21S" },
        { "BOOOOOORING", "TURDS43" },
        { "CHICKSWITHGUNS", "R1C2LX311X" },
        { "FIGHTFIGHTFIGHT", "DLULX4321" },
        { "NOBODYLIKESME", "DUUUX4322" },
        { "ICANTTAKEITANYMORE", "R2D3LL3121" }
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

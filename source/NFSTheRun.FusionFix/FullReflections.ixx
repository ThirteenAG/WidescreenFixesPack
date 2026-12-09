module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module FullReflections;

import ComVars;

// The car reflections come from an environment map drawn around the player's car. A mesh is only added to that map's
// draw list if its asset is marked for it, and many bridges, overpasses and other large objects aren't. With the
// setting on, the check is skipped and every mesh near the car is drawn into the map at the level of detail the map
// already picks. With it off, the game's code is left as it is.

namespace
{
    // The jumps that leave unmarked meshes out of the map's draw list: rigid, skinned and composite meshes
    struct Check
    {
        uint8_t* address = nullptr;
        std::array<uint8_t, 6> original{};
        size_t size = 0;
    };
    std::array<Check, 3> Checks;

    void Apply()
    {
        const bool on = FixSettings().Bool("GRAPHICS.FullReflections");
        for (auto& check : Checks)
        {
            if (on)
                injector::MakeNOP(check.address, check.size, true);
            else
                injector::WriteMemoryRaw(check.address, check.original.data(), check.size, true);
        }
    }
}

class FullReflections
{
public:
    FullReflections()
    {
        WFP::onInitEvent() += []()
        {
            const std::array<std::pair<const char*, ptrdiff_t>, 3> patterns
            {{
                { "8A 4B 16 F6 C2 01 75 05 F6 C1 10 75", 11 },
                { "F6 C2 01 75 06 F6 45 16 10 75", 9 },
                { "F6 C2 01 75 0A F6 46 16 10 0F 85", 9 },
            }};
            for (size_t i = 0; i < patterns.size(); ++i)
            {
                auto& check = Checks[i];
                check.address = hook::pattern(patterns[i].first).get_first<uint8_t>(patterns[i].second);
                check.size = check.address[0] == 0x0F ? 6 : 2;
                std::copy_n(check.address, check.size, check.original.begin());
            }

            if (FixSettings().Bool("GRAPHICS.FullReflections"))
                Apply();
            FixSettings().OnChange("GRAPHICS.FullReflections", []() { Apply(); });
        };
    }
} FullReflections;

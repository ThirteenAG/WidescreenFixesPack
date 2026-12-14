module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module FullReflections;

import ComVars;

// The car reflections come from an environment map drawn around the player's car. A mesh is only added to that map's
// draw list if its asset is marked for it, and many bridges, overpasses and other large objects aren't. With the
// setting on, the check is skipped and every mesh near the car is drawn into the map at the level of detail the map
// already picks. With it off, the game's code is left as it is.
// GRAPHICS.HideBarrierReflections: the map keeps a colour and its brightness apart. The see-through strips with the
// orange arrows along a corner are added to both, over their whole area, and the car reflects them as bright white
// shapes. With the setting on they're left out of the map.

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

    struct MeshLayout
    {
        uint32_t type;
        uint32_t flags;
    };

    struct Mesh
    {
        uint8_t pad00[0x10];
        MeshLayout* layout;
    };

    struct DrawItem
    {
        Mesh* mesh;
        uint8_t pad04[0x12];
        uint8_t lists;      // one bit for each subset list, and what the view is for
    };
    static_assert(offsetof(DrawItem, lists) == 0x16);

    SafetyHookMid BarrierHook;

    // A rigid mesh is added to the draw list of a view. The strips are made like the roads, and nothing else that's made
    // that way is see-through.
    void HideBarrier(SafetyHookContext& regs)
    {
        constexpr uint32_t RoadMesh = 0x400;
        constexpr uint8_t TransparentList = 1 << 1, ReflectionView = 1 << 4;
        const auto item = *reinterpret_cast<DrawItem* const*>(regs.esp + 4);
        if ((item->lists & ReflectionView) && (item->mesh->layout->flags & RoadMesh))
            item->lists &= ~TransparentList;
    }

    void ApplyBarriers()
    {
        (void)(FixSettings().Bool("GRAPHICS.HideBarrierReflections") ? BarrierHook.enable() : BarrierHook.disable());
    }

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
                { "75 05 F6 C1 10 75", 5 },     // right after the code that RoadShadows hooks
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

            // Up to the code that RoadShadows hooks
            auto pattern = hook::pattern("53 8B 5C 24 08 8B 03 8B 40 10 8B 40 04 8B D0 C1 EA 02 57 8B F9");
            BarrierHook = safetyhook::create_mid(pattern.get_first(), HideBarrier, SafetyHookMid::StartDisabled);
            ApplyBarriers();
            FixSettings().OnChange("GRAPHICS.HideBarrierReflections", []() { ApplyBarriers(); });
        };
    }
} FullReflections;

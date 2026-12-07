module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module LampShadows;

import ComVars;

// GRAPHICS.LampShadows: every spot light can cast shadows, but the levels ask for them only for a few, so that the
// street lamps shine through cars, posts and rails. The lamps get the shadow maps that the level's own lights leave free.

namespace
{
    // The light as the renderer keeps it
    struct SpotLight
    {
        float position[3];
        uint8_t pad0C[0x58];
        float radius;
        uint8_t pad68[0x18];
        float transform[4][4];
        uint8_t padC0[0x10];
        int shape;                  // 0: cone
        float innerAngle;
        float outerAngle;
        uint8_t padDC[0x10];
        bool castShadows;
        uint8_t padED[3];
        float shadowBias;
        float nearPlane;
        uint8_t padF8[0x218];
    };
    static_assert(sizeof(SpotLight) == 0x310);
    static_assert(offsetof(SpotLight, radius) == 0x64);
    static_assert(offsetof(SpotLight, transform) == 0x80);
    static_assert(offsetof(SpotLight, outerAngle) == 0xD8);
    static_assert(offsetof(SpotLight, castShadows) == 0xEC);

    // What updating a light uses of the renderer's list of lights
    struct SpotLightList
    {
        uint8_t pad00[0x14];
        SpotLight* lights;
    };

    void (__thiscall* UpdateSpotLight)(SpotLightList* list, uint16_t index, const SpotLight* light) = nullptr;

    // A wide cone from above. The engine draws the shadows of cones from 121 degrees on with a parallel projection,
    // which doesn't fit a lamp.
    bool IsLamp(const SpotLight& light)
    {
        constexpr float WidestCone = 120.0f;
        return light.shape == 0 && light.outerAngle >= 90.0f && light.outerAngle <= WidestCone &&
            light.radius >= 15.0f && light.radius <= 40.0f && light.transform[2][1] > 0.9f;    // shines along -z
    }

    // The view that the lights are gathered for
    struct CullView
    {
        uint8_t pad00[0x60];
        float position[3];
    };

    // The lamps are static, so that the position tells them apart
    using LampPosition = std::array<float, 3>;
    // Of the last frame
    std::vector<LampPosition> lampsInView;
    std::vector<LampPosition> lampsWithShadows;
    std::atomic_bool startOver = false;

    bool Contains(const std::vector<LampPosition>& lamps, const LampPosition& lamp)
    {
        return std::find(lamps.begin(), lamps.end(), lamp) != lamps.end();
    }

    // Gathers the view's lights, the ones that look largest first. The first ones that cast shadows get the shadow maps.
    // With more lamps around than maps, giving them to the largest would switch shadows on and off next to the car.
    // So a lamp keeps its map while it is in view, and gets one only as it comes into view or far away.
    SafetyHookInline CullSpotLightsHook;
    void __fastcall CullSpotLights(uintptr_t module, void* edx, int viewIndex, const CullView* view, uint32_t* count, SpotLight** lights)
    {
        CullSpotLightsHook.unsafe_fastcall<int>(module, edx, viewIndex, view, count, lights);
        // The renderer has room for a second view. What is remembered of the last frame belongs to the main one.
        if (viewIndex != 0)
            return;

        static const int countOffset = fb::Settings::FieldOffset("WorldRenderSettings", "MaxSpotLightShadowmapCount");
        static const int sliceOffset = fb::Settings::FieldOffset("WorldRenderSettings", "ShadowmapSliceCount");
        const auto settings = *reinterpret_cast<const uintptr_t*>(module + 0x12C);
        auto free = std::min(*reinterpret_cast<const int*>(settings + countOffset), *reinterpret_cast<const int*>(settings + sliceOffset));

        if (startOver.exchange(false))
        {
            lampsInView.clear();
            lampsWithShadows.clear();
        }

        static std::vector<LampPosition> inView, withShadows;
        static std::vector<uint32_t> lamps;
        inView.clear();
        withShadows.clear();
        lamps.clear();

        const std::span list(*lights, *count);
        SpotLightList target{ {}, *lights };
        auto castShadows = [&](uint32_t index)
        {
            auto light = list[index];
            light.castShadows = true;
            // The lamps' own 10 cm puts everything on the ground into the last percent of the depth, where the shadow's
            // tolerance is metres. This also leaves out the lamp itself.
            light.nearPlane = std::max(light.nearPlane, 1.0f);
            UpdateSpotLight(&target, static_cast<uint16_t>(index), &light);
            --free;
        };

        for (uint32_t i = 0; i < list.size(); ++i)
        {
            const auto isLamp = IsLamp(list[i]);
            if (list[i].castShadows && !isLamp)
            {
                --free;
            }
            else if (list[i].castShadows)
            {
                castShadows(i);
            }
            else if (isLamp)
            {
                lamps.push_back(i);
                inView.push_back(std::to_array(list[i].position));
            }
        }

        for (size_t i = 0; i < lamps.size() && free > 0; ++i)
        {
            if (Contains(lampsWithShadows, inView[i]))
            {
                castShadows(lamps[i]);
                withShadows.push_back(inView[i]);
            }
        }
        for (size_t i = 0; i < lamps.size() && free > 0; ++i)
        {
            constexpr float FarAway = 60.0f;
            const auto& lamp = inView[i];
            const auto distance = std::hypot(lamp[0] - view->position[0], lamp[1] - view->position[1], lamp[2] - view->position[2]);
            if (!Contains(withShadows, lamp) && (distance > FarAway || !Contains(lampsInView, lamp)))
            {
                castShadows(lamps[i]);
                withShadows.push_back(lamp);
            }
        }

        lampsInView.swap(inView);
        lampsWithShadows.swap(withShadows);
    }

    void Apply()
    {
        startOver = true;   // the lamps around count as just come into view
        (void)(FixSettings().Bool("GRAPHICS.LampShadows") ? CullSpotLightsHook.enable() : CullSpotLightsHook.disable());
    }
}

class LampShadows
{
public:
    LampShadows()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC 44 06 00 00 53 0F B7 5D 08 69 DB 10 03 00 00 03 59 14");
            UpdateSpotLight = reinterpret_cast<decltype(UpdateSpotLight)>(pattern.get_first());

            pattern = hook::pattern("55 8B EC 83 E4 F0 8B 45 08 69 C0 E0 00 00 00 81 EC A8 04 00 00 56 8B F1 57 8D BC 30 90 01 00 00 8B 86 2C 01 00 00 80 B8 C9 01 00 00 00");
            CullSpotLightsHook = safetyhook::create_inline(pattern.get_first(), CullSpotLights, SafetyHookInline::StartDisabled);

            Apply();
            FixSettings().OnChange("GRAPHICS.LampShadows", []() { Apply(); });
        };
    }
} LampShadows;

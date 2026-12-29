module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module LampShadows;

import ComVars;

// GRAPHICS.LampShadows: every spot light can cast shadows, but the levels ask for them only for a few, so that the
// street lamps shine through cars, posts and rails. The lamps get the shadow maps that the level's own lights leave free.
// GRAPHICS.HeadlightShadows: the same for the headlights of the player's car and the nearest other car, before the lamps.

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
        SpotLight* end;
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

    // Every car has one light for both headlights: 80 m and 95 degrees. Some levels have large lights close to that.
    bool IsHeadlight(float radius, float outerAngle)
    {
        return radius >= 75.0f && radius <= 85.0f && outerAngle >= 92.0f && outerAngle <= 98.0f;
    }

    // The view that the lights are gathered for
    struct CullView
    {
        uint8_t pad00[0x60];
        float position[3];
    };

    // The renderer's lights, that the gathered ones are copies of
    GameRef<SpotLightList*> AllSpotLights;

    // The player's car, by the list that holds its components, and the index of its headlight among all lights
    std::atomic<uintptr_t> playerComponents = 0;
    std::atomic<uint16_t> playerHeadlight = 0xFFFF;

    // The update of a car's resets: ecx = the component, the third argument = the driver, with a flag for the player
    void FindPlayer(SafetyHookContext& regs)
    {
        const auto driver = *reinterpret_cast<const uintptr_t*>(regs.esp + 0xC);
        if (driver && (*reinterpret_cast<const uint8_t*>(driver + 0x37B) & 8))
            playerComponents = *reinterpret_cast<const uintptr_t*>(regs.ecx + 8);
    }

    // Placing a car's light: esi = the component with the car's parts, eax = the light's entity
    void FindPlayerHeadlight(SafetyHookContext& regs)
    {
        if (*reinterpret_cast<const uintptr_t*>(regs.esi + 8) != playerComponents)
            return;
        const auto radius = **reinterpret_cast<const float* const*>(regs.eax + 0x60);
        const auto outerAngle = *reinterpret_cast<const float*>(*reinterpret_cast<const uintptr_t*>(regs.eax + 0x14) + 0xA8);
        if (IsHeadlight(radius, outerAngle))
            playerHeadlight = *reinterpret_cast<const uint16_t*>(regs.eax + 0x7E);
    }

    // The lamps are static, so that the position tells them apart
    using LampPosition = std::array<float, 3>;
    // Of the last frame
    std::vector<LampPosition> lampsInView;
    std::vector<LampPosition> lampsWithShadows;
    std::atomic_bool startOver = false;
    // The other headlight relative to the camera or the player's car
    std::optional<LampPosition> otherHeadlight;
    std::atomic_bool lampShadows = false, headlightShadows = false;

    LampPosition RelativeTo(const SpotLight& light, const float* origin)
    {
        return { light.position[0] - origin[0], light.position[1] - origin[1], light.position[2] - origin[2] };
    }

    bool Contains(const std::vector<LampPosition>& lamps, const LampPosition& lamp)
    {
        return std::find(lamps.begin(), lamps.end(), lamp) != lamps.end();
    }

    // The player's headlight and the nearest other one
    void GiveHeadlightsShadows(std::span<const SpotLight> lights, const CullView& view, const int& free, const auto& castShadows)
    {
        constexpr float FarAway = 60.0f;
        constexpr float SameCar = 3.0f;         // how far a car can move against the view in a frame
        constexpr float ClearlyNearer = 0.7f;

        const std::span all(AllSpotLights->lights, AllSpotLights->end);
        const size_t player = playerHeadlight;
        // A wide shot can put both cars well outside the camera's 60 m range.
        const auto origin = player < all.size() && fb::Vehicle::InRaceWithoutControl() ? all[player].position : view.position;
        std::optional<uint32_t> nearest, last;
        float nearestDistance = FarAway, lastDistance = 0.0f, lastMove = SameCar;
        for (uint32_t i = 0; i < lights.size(); ++i)
        {
            const auto& light = lights[i];
            if (light.castShadows || light.shape != 0 || !IsHeadlight(light.radius, light.outerAngle))
                continue;
            if (player < all.size() && std::ranges::equal(light.position, all[player].position))
            {
                castShadows(i);
                continue;
            }

            const auto place = RelativeTo(light, origin);
            const auto distance = std::hypot(place[0], place[1], place[2]);
            if (distance < nearestDistance)
            {
                nearestDistance = distance;
                nearest = i;
            }
            if (otherHeadlight)
            {
                const auto& before = *otherHeadlight;
                const auto move = std::hypot(place[0] - before[0], place[1] - before[1], place[2] - before[2]);
                if (move < lastMove)
                {
                    lastMove = move;
                    lastDistance = distance;
                    last = i;
                }
            }
        }

        // The car of the last frame keeps its map until another one is clearly nearer
        if (last && lastDistance < FarAway && lastDistance * ClearlyNearer < nearestDistance)
            nearest = last;
        otherHeadlight.reset();
        if (nearest && free > 0)
        {
            otherHeadlight = RelativeTo(lights[*nearest], origin);
            castShadows(*nearest);
        }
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
            otherHeadlight.reset();
        }

        static std::vector<LampPosition> inView, withShadows;
        static std::vector<uint32_t> lamps;
        inView.clear();
        withShadows.clear();
        lamps.clear();

        const std::span list(*lights, *count);
        SpotLightList target{ {}, *lights, nullptr };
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
            const auto isLamp = lampShadows && IsLamp(list[i]);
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

        if (headlightShadows && free > 0)
            GiveHeadlightsShadows(list, *view, free, castShadows);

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

    SafetyHookMid PlayerHook, PlayerHeadlightHook;

    void Apply()
    {
        startOver = true;   // the lamps around count as just come into view
        lampShadows = FixSettings().Bool("GRAPHICS.LampShadows");
        headlightShadows = FixSettings().Bool("GRAPHICS.HeadlightShadows");
        (void)(lampShadows || headlightShadows ? CullSpotLightsHook.enable() : CullSpotLightsHook.disable());
        (void)(headlightShadows ? PlayerHook.enable() : PlayerHook.disable());
        (void)(headlightShadows ? PlayerHeadlightHook.enable() : PlayerHeadlightHook.disable());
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

            pattern = hook::pattern("8B 4F 44 56 50 51 8B 0D ? ? ? ? 8D 44 24 1C 50 E8");
            AllSpotLights.SetAddress(*pattern.get_first<SpotLightList**>(8));

            pattern = hook::pattern("83 EC 28 53 56 8B F1 8B 46 08 8B 18 8B 44 24 ? 8B 8E A8 00 00 00 57 8B B9 84 00 00 00");
            PlayerHook = safetyhook::create_mid(pattern.get_first(), FindPlayer, SafetyHookMid::StartDisabled);

            pattern = hook::pattern("83 C0 FC 0F 84 ? ? ? ? 8B 07 8B 40 04 8D 4C 24 ? 51 50 8B CE E8");
            PlayerHeadlightHook = safetyhook::create_mid(pattern.get_first(9), FindPlayerHeadlight, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("GRAPHICS.LampShadows", []() { Apply(); });
            FixSettings().OnChange("GRAPHICS.HeadlightShadows", []() { Apply(); });
        };
    }
} LampShadows;

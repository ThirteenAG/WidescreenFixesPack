#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

// The Definitive Edition games have the original games' fog distances for every weather, but only use them with
// Classic Lighting. This uses them with the new lighting too.
namespace RWGTA::DefinitiveFog
{
    namespace detail
    {
        inline GameRef<uint8_t> classicLighting;
    }

    // The time of day has the original fog colour in this frame
    inline bool colourRestored = false;

    // Only the outdoor maps have Classic Lighting and the original fog; interiors have a time of day of their own.
    inline bool SupportsClassicLighting(const uint8_t* timeOfDay)
    {
        return timeOfDay[14320] != 0;
    }

    inline bool ClassicLighting(const uint8_t* timeOfDay)
    {
        return detail::classicLighting != 0 && SupportsClassicLighting(timeOfDay);
    }

    namespace detail
    {
        inline const bool* enabled = nullptr;
        inline const uint8_t* cutsceneRunning = nullptr;
        inline uint8_t* activeFog = nullptr;
        inline SafetyHookInline updateHook;
        inline void (__fastcall* applyLightingMode)(uint8_t* fog) = nullptr; // start distance and volumetric extinction

        inline uintptr_t __fastcall Update(uint8_t* fog, float deltaSeconds)
        {
            auto* timeOfDay = *reinterpret_cast<uint8_t**>(fog + 688);
            if (!*enabled || !timeOfDay || !SupportsClassicLighting(timeOfDay) ||
                (ClassicLighting(timeOfDay) && (!cutsceneRunning || *cutsceneRunning)))
            {
                if (activeFog == fog)
                {
                    activeFog = nullptr;
                    applyLightingMode(fog);
                }
                return updateHook.ccall<uintptr_t>(fog, deltaSeconds);
            }

            const auto value = [timeOfDay](size_t offset) { return reinterpret_cast<float*>(timeOfDay + offset); };
            const float start = std::max(*value(14312), 0.0f);
            auto* component = *reinterpret_cast<uint8_t**>(fog + 680);
            // The lighting preset leaves the start 150 to 200 metres away, even in foggy weather.
            *reinterpret_cast<float*>(component + 608) = start;
            activeFog = fog;

            // The original fog rises evenly from its start to its end, while this one halves the light that is left over
            // equal distances. With 2.8 halvings in between, the two are never more than 15% apart.
            const float end = *value(14316);
            const float density = 2.8f * 1000.0f / std::max(end - start, 1000.0f);
            auto* parameters = value(936); // density, height falloff, the same for the second layer, how much they count
            if (ClassicLighting(timeOfDay))
            {
                // In foggy weather the original haze reaches the tops of buildings and the bridges too.
                const float fogginess = *value(9900);
                const float oldDensity = parameters[0];
                const float oldFalloff = parameters[1];
                const float oldSecondDensity = parameters[2];
                parameters[0] = density;
                parameters[1] = std::lerp(oldFalloff, 0.001f, fogginess);
                // The preset's dense ground layer otherwise obscures nearby water even in clear weather.
                parameters[2] = oldSecondDensity * fogginess;
                const auto result = updateHook.ccall<uintptr_t>(fog, deltaSeconds);
                parameters[0] = oldDensity;
                parameters[1] = oldFalloff;
                parameters[2] = oldSecondDensity;
                return result;
            }

            // How much of the sky the weather hides: clouds, rain, fog and sandstorm. The sky stays visible in rain.
            const auto* overcast = value(9892);
            const float cover = std::min(0.35f * overcast[0] + overcast[2] + overcast[3], 1.0f);

            auto* fogColour = value(14280);
            if (colourRestored)
            {
                const auto* restored = value(976);
                for (size_t channel = 0; channel < 3; ++channel)
                    fogColour[channel] = restored[channel] * restored[3];
            }
            else
            {
                // The new lighting's own fog colour is made for thin fog and can be almost black. In clear weather this
                // takes the colour of the sky at the horizon. Weather that hides the sky brings in the fog colour of
                // Classic Lighting, which is divided by the gain of the post effects.
                const auto* horizon = value(712);
                const auto* sky = value(14296);
                const auto* weather = value(920);
                const auto* gain = reinterpret_cast<const float*>(*reinterpret_cast<uint8_t**>(timeOfDay + 10032) + 704);
                for (size_t channel = 0; channel < 3; ++channel)
                {
                    const float classic = std::lerp(sky[channel], weather[channel], weather[3]) / (gain[channel] * gain[3]);
                    fogColour[channel] = std::lerp(horizon[channel], classic, cover);
                }
            }
            fogColour[3] = 1.0f;

            parameters[1] = std::lerp(0.06f, parameters[1], parameters[4]);
            parameters[2] = std::lerp(0.015f, parameters[2], parameters[4]);
            parameters[3] = std::lerp(0.8f, parameters[3], parameters[4]);
            parameters[0] = density;
            // The original games have no fog on the sky, so it stays near the ground while the sky is clear.
            parameters[1] = std::max(parameters[1], parameters[0] * 15.0f * (1.0f - cover));
            parameters[4] = 1.0f;

            // Volumetric extinction is set separately by the lighting mode.
            *reinterpret_cast<float*>(component + 644) = *value(1004);

            // The fog's own switch for the original fog; the post effects read it as well, so it only stays on here.
            auto& useOriginalFog = fog[672];
            const auto previous = std::exchange(useOriginalFog, uint8_t{ 1 });
            const auto result = updateHook.ccall<uintptr_t>(fog, deltaSeconds);
            useOriginalFog = previous;
            return result;
        }
    }

    inline void Install(const bool& enabled, const uint8_t* classicCutscene = nullptr)
    {
        detail::enabled = &enabled;
        detail::cutsceneRunning = classicCutscene;
        const auto useOriginalFog = hook::pattern("83 3D ? ? ? ? 00 75 26 48 8B ? ? ? ? ? 48 85 C0 74 12 80 B8 ? ? ? ? 00 74 09 80 3D ? ? ? ? 00").get_first(32);
        detail::classicLighting.SetAddress(injector::ReadRelativeOffset(useOriginalFog).as_int() + 1);
        detail::applyLightingMode = reinterpret_cast<decltype(detail::applyLightingMode)>(hook::pattern("40 53 48 83 EC 20 48 83 B9 ? ? ? ? 00 48 8B D9 0F 84 ? ? ? ? 48 83 B9 ? ? ? ? 00 0F 84 ? ? ? ? E8 ? ? ? ? 84 C0").get_first());
        const auto update = hook::pattern("48 8B C4 55 57 48 8D 68 A1 48 81 EC D8 00 00 00 48 83 B9 ? ? ? ? 00 48 8B F9 44 0F 29").get_first();
        detail::updateHook = safetyhook::create_inline(update, detail::Update);
    }
}

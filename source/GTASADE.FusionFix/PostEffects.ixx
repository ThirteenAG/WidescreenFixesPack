module;

#include "stdafx.h"
#include "Shared/RWGTA/DefinitiveColours.hpp"
#include "Shared/RWGTA/DefinitiveFilter.hpp"
#include "Shared/RWGTA/DefinitiveFog.hpp"
#include "Shared/RWGTA/DefinitiveLakes.hpp"
#include "Shared/RWGTA/DefinitiveReflections.hpp"
#include "Shared/RWGTA/DefinitiveWater.hpp"

export module PostEffects;

// The colours of the original filters, without their blur and trails. They are
// adapted to the UE colour grading, where the native tonemapper and HDR remain
// active, or multiply the finished picture as the PS2 does.

import Build;
import Settings;
import Weather;

using namespace RWGTA::DefinitiveColours;

namespace
{
    SafetyHookInline applyValuesHook, colourOptionsHook;

    // The weather curve's master gain doesn't follow the original's brightness through the day: dawn, the afternoon and
    // the evening come out too dark, and some night hours too bright. For each hour, the master gain that gives the
    // original's brightness. Here the sky light's changes, also those with the weather, don't follow the picture's
    // brightness, so the gain doesn't make up for them.
    constexpr std::array<float, 24> hourlyMasterGain{ 2.06f, 2.72f, 2.95f, 3.25f, 3.41f, 3.2f, 3.58f, 2.15f, 2.97f, 2.17f, 1.66f,
        2.01f, 1.91f, 2.02f, 2.08f, 2.56f, 3.16f, 3.24f, 4.0f, 4.32f, 4.73f, 2.16f, 2.36f, 3.08f };

    // Centre of the game's tone mapping curve, per ACEScg channel
    constexpr std::array<float, 3> toneMiddle{ 0.37f, 0.39f, 0.48f };

    // The original water is the weather's water colour, darkened by 0.577 and multiplied by a grey texture of 0.38
    constexpr float waterTexture = 0.577f * 0.38f;
    constexpr float waterLightReturned = 0.435f; // Share of the sky's light

    void SetWeatherHue(uint8_t* actor, size_t offset, const std::array<float, 3>& colour)
    {
        auto* target = reinterpret_cast<float*>(actor + offset);
        const std::array<float, 3> linear{ToLinear(colour[0]), ToLinear(colour[1]), ToLinear(colour[2])};
        const auto luminance = [](const auto& rgb) { return rgb[0] * 0.2126f + rgb[1] * 0.7152f + rgb[2] * 0.0722f; };
        const float oldLuminance = luminance(target);
        const float newLuminance = luminance(linear);
        if (!std::isfinite(oldLuminance) || oldLuminance < 0.0f)
            return;
        // Unreal lights use physical intensities. Change their chromaticity
        // without replacing exposure, HDR calibration or DE light attenuation.
        float scale = newLuminance > 0.000001f ? oldLuminance / newLuminance : 0.0f;
        // A dark, saturated colour brought to the DE luminance would glow: its weakest-weighted channel alone has to
        // carry all of it. Dark colours keep the DE light's brightest channel instead, bright ones its luminance.
        const auto peak = [](const auto& rgb) { return std::max({ rgb[0], rgb[1], rgb[2] }); };
        const float oldPeak = peak(target);
        const float newPeak = peak(linear);
        if (scale > 0.0f && newPeak > 0.0f && oldPeak > 0.0f)
        {
            const float brightness = std::clamp(std::max({ colour[0], colour[1], colour[2] }), 0.0f, 1.0f);
            scale = std::pow(oldPeak / newPeak, 1.0f - brightness) * std::pow(scale, brightness);
        }
        for (size_t channel = 0; channel < 3; ++channel)
            target[channel] = linear[channel] * scale;
    }

    std::array<float, 3> ColourFilter(const WeatherColours& weather)
    {
        std::array<float, 3> gain{};
        for (size_t channel = 0; channel < 3; ++channel)
        {
            // DE's palette uses PC-range alphas. SkyGFX divides those values
            // back into PS2 range before its MODULATE2X filter; the PC filter
            // instead adds both SRCALPHA * ONE passes to the unmodified frame.
            const float first = std::clamp(weather.filter1[channel], 0.0f, 255.0f);
            const float second = std::clamp(weather.filter2[channel], 0.0f, 255.0f);
            const float alpha1 = std::clamp(weather.filter1[3], 0.0f, 255.0f);
            const float alpha2 = std::clamp(weather.filter2[3], 0.0f, 255.0f);
            gain[channel] = Settings.visualStyle == VisualStyle::PC
                ? 1.0f + (alpha1 * first + alpha2 * second) / (255.0f * 255.0f)
                : first / 128.0f + (alpha2 / 256.0f) * (second / 128.0f);
            gain[channel] = std::lerp(1.0f, gain[channel], Settings.colourFilterStrength);
        }
        return gain;
    }

    // The PS2 filter multiplies the finished picture. The engine can't do that for an HDR display, where the filter
    // changes the light of the scene instead, as it does in the other styles.
    bool FiltersPicture()
    {
        return Settings.visualStyle == VisualStyle::PS2Filter && !RWGTA::DefinitiveFilter::hdr;
    }

    // The gain of the scene's light
    std::array<float, 3> LightGain(const WeatherColours& weather)
    {
        const auto filter = ColourFilter(weather);
        return FiltersPicture() ? RWGTA::DefinitiveFilter::SceneGain(filter) : SceneGain(filter);
    }

    // What the filter multiplies the finished picture by
    RWGTA::DefinitiveFilter::Filter PictureFilter()
    {
        if (!FiltersPicture())
            return {};
        const auto weather = GetWeatherColours();
        if (!weather.valid || weather.specialEffect)
            return {};
        return ColourFilter(weather);
    }

    // At sunrise and sunset the timecycle paints the horizon orange while its
    // sun colour can stay white. The sun glow and haze take their colour from
    // the sun and sky lights, so a warm horizon tints both; with a cool or
    // neutral horizon the tint is white and the lights keep their colours.
    std::array<float, 3> HorizonTint(const WeatherColours& weather)
    {
        const auto& horizon = weather.skyBottom;
        const float peak = std::max({ horizon[0], horizon[1], horizon[2] });
        std::array<float, 3> tint{ 1.0f, 1.0f, 1.0f };
        if (peak <= 0.0f || horizon[0] < peak)
            return tint;
        const float warmth = std::clamp((1.0f - horizon[2] / peak - 0.15f) / 0.25f, 0.0f, 1.0f);
        const float amount = warmth * warmth * (3.0f - 2.0f * warmth);
        for (size_t channel = 0; channel < 3; ++channel)
            tint[channel] = std::lerp(1.0f, horizon[channel] / peak, amount);
        return tint;
    }

    // Never cooler than the tint; a light that is already warmer stays as it is
    std::array<float, 3> Warmed(std::array<float, 3> colour, const std::array<float, 3>& tint)
    {
        const float peak = std::max({ colour[0], colour[1], colour[2] });
        for (size_t channel = 0; channel < 3; ++channel)
            colour[channel] = std::min(colour[channel], peak * tint[channel]);
        return colour;
    }

    uintptr_t UpdateColorOptions(uint8_t* volume)
    {
        // Native code rebuilds RGB gain from its baseline on every invocation.
        // Applying to that fresh result avoids accumulating colour each frame.
        const auto result = colourOptionsHook.ccall<uintptr_t>(volume);
        if (Settings.visualStyle == VisualStyle::DE)
            return result;
        const auto weather = GetWeatherColours();
        if (!weather.valid || weather.specialEffect)
            return result;
        const auto gain = LightGain(weather);
        auto* colourGain = reinterpret_cast<float*>(volume + 608 + 96);
        for (size_t channel = 0; channel < 3; ++channel)
            colourGain[channel] *= gain[channel];
        volume[608] |= 0x20; // bOverride_ColorGain; other override bits stay native.
        return result;
    }

    uintptr_t ApplyValues(uint8_t* actor)
    {
        RWGTA::DefinitiveFog::colourRestored = false;
        // The DE style leaves the native colours untouched.
        if (Settings.visualStyle == VisualStyle::DE)
        {
            RWGTA::DefinitiveReflections::Disable();
            RWGTA::DefinitiveWater::ResetColour();
            RWGTA::DefinitiveLakes::ResetColour();
            return applyValuesHook.ccall<uintptr_t>(actor);
        }
        const auto weather = GetWeatherColours();
        const bool active = weather.valid && !weather.specialEffect;
        if (!active || !Settings.restoreWeatherColours)
        {
            RWGTA::DefinitiveReflections::Disable();
            RWGTA::DefinitiveWater::ResetColour();
            RWGTA::DefinitiveLakes::ResetColour();
        }
        if (active)
        {
            auto& masterGain = *reinterpret_cast<float*>(actor + 1076);
            masterGain = HourlyValue(hourlyMasterGain, weather.clock);
            if (Settings.restoreWeatherColours)
            {
                // FSkyInterpolationResult starts at 696 on all three latest
                // PC builds. Update before ApplyValues performs sky occlusion,
                // interior blending and uploads the colours to UE components.
                const auto tint = HorizonTint(weather);
                // The timecycle ambient is a small amount added to the map's
                // own vertex lighting. On its own, a near-black value such as
                // (11, 0, 0) would turn the whole sky light pure red.
                auto ambient = weather.ambient;
                for (auto& value : ambient)
                    value += 0.5f;
                SetWeatherHue(actor, 696, Warmed(ambient, tint));
                // Without the filter that comes over the finished picture
                const auto filter = FiltersPicture() ? std::array{ 1.0f, 1.0f, 1.0f } : ColourFilter(weather);
                const float brightness = *reinterpret_cast<float*>(actor + 760);
                auto gain = LightGain(weather);
                for (auto& value : gain)
                    value = std::max(value * *reinterpret_cast<float*>(actor + 1076), 0.001f);
                std::ranges::copy(SceneColour(weather.skyBottom, filter, gain, toneMiddle, brightness), reinterpret_cast<float*>(actor + 712));
                std::ranges::copy(SceneColour(weather.skyTop, filter, gain, toneMiddle, brightness), reinterpret_cast<float*>(actor + 728));
                auto water = weather.water;
                for (auto& value : water)
                    value *= waterTexture;
                const auto waterColour = SceneColour(water, filter, gain, toneMiddle, brightness);
                // The water sends back the sky light almost only as a reflection.
                const auto reflected = RWGTA::DefinitiveReflections::ReflectedLight(reinterpret_cast<float*>(actor + 696));
                const bool classicLighting = RWGTA::DefinitiveFog::ClassicLighting(actor);
                RWGTA::DefinitiveWater::SetColour(RWGTA::DefinitiveWater::MaterialColour(waterColour, reflected.data(), classicLighting, waterLightReturned));
                RWGTA::DefinitiveLakes::SetColour(RWGTA::DefinitiveWater::MaterialColour(waterColour, reflected.data(), classicLighting, RWGTA::DefinitiveLakes::lightReturned));
                auto waterMaterials = RWGTA::DefinitiveLakes::Materials();
                waterMaterials.back() = RWGTA::DefinitiveWater::Material();
                RWGTA::DefinitiveReflections::Enable(waterMaterials);
                // The sky in the reflections. The original filter brightens the sky, but the screen can't show more than full
                // brightness: the pink sky of the desert ends up almost white.
                auto reflectedSky = weather.skyBottom;
                for (auto& value : reflectedSky)
                    value = std::min(value, 1.0f / Luminance(ColourFilter(weather)));
                SetWeatherHue(actor, 744, reflectedSky);
                SetWeatherHue(actor, 792, weather.clouds);
                SetWeatherHue(actor, 840, weather.lowClouds);
                SetWeatherHue(actor, 856, weather.clouds);
                SetWeatherHue(actor, 872, weather.topClouds);
                SetWeatherHue(actor, 888, weather.clouds);
                const auto& fog = weather.skyBottom;
                const auto fogColour = SceneColour(fog, filter, gain, toneMiddle, brightness);
                auto& fogAmount = *reinterpret_cast<float*>(actor + 988);
                if (RWGTA::DefinitiveFog::ClassicLighting(actor))
                {
                    // Classic Lighting has its own fog colour and blend amount, and divides the colour by the gain. The
                    // other amount only scales the sun's light in the fog, which the original fog doesn't have.
                    for (size_t channel = 0; channel < 3; ++channel)
                        reinterpret_cast<float*>(actor + 920)[channel] = fogColour[channel] * gain[channel];
                    *reinterpret_cast<float*>(actor + 932) = 1.0f;
                    fogAmount = 0.0f;
                }
                else if (RWGTA::DefinitiveFog::SupportsClassicLighting(actor) && fogAmount > 0.0f)
                {
                    // The amount multiplies the colour as well as the sun's light.
                    for (size_t channel = 0; channel < 3; ++channel)
                        reinterpret_cast<float*>(actor + 976)[channel] = fogColour[channel] / fogAmount;
                    RWGTA::DefinitiveFog::colourRestored = true;
                }
                else
                {
                    // Interiors keep the brightness of their own fog; at the sky's brightness it would be a haze.
                    SetWeatherHue(actor, 976, fog);
                }
                SetWeatherHue(actor, 1040, Warmed(weather.directional, tint));
                *reinterpret_cast<float*>(actor + 1056) *= sunGlow;
            }
            // The weather curve's contrast, saturation and shadows gain would
            // grade the restored palette a second time. Its master gain stays:
            // the scene's exposure is balanced against it. Native user
            // brightness, weapon wheel effects and material blendables remain.
            for (size_t value = 1; value < 4; ++value)
                reinterpret_cast<float*>(actor + 1076)[value] = 1.0f;
        }
        const auto result = applyValuesHook.ccall<uintptr_t>(actor);
        if (active)
        {
            auto* volume = *reinterpret_cast<uint8_t**>(actor + 10032);
            if (volume && !volume[2068])
                UpdateColorOptions(volume);
        }
        return result;
    }
}

class PostEffectsModule
{
public:
    PostEffectsModule()
    {
        WFP::onInitEvent() += []()
        {
            const auto applyValues = hook::pattern("48 8B C4 55 53 57 41 56 48 8D 68 88 48 81 EC 58 01 00 00 4C 89 60 D8 48").get_first();
            const auto colourOptions = hook::pattern("48 8B C4 55 41 56 48 8D 68 A1 48 81 EC E8 00 00 00 48 83 3D ? ? ? ?").get_first();
            colourOptionsHook = safetyhook::create_inline(colourOptions, UpdateColorOptions);
            applyValuesHook = safetyhook::create_inline(applyValues, ApplyValues);
            RWGTA::DefinitiveFilter::Install(PictureFilter);
            RWGTA::DefinitiveFog::Install(Settings.restoreFog, CutsceneRunningAddress());
            RWGTA::DefinitiveReflections::Install();
            RWGTA::DefinitiveWater::Install();
            RWGTA::DefinitiveLakes::Install();
        };
    }
} PostEffectsModuleInstance;

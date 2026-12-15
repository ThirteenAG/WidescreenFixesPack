module;

#include "stdafx.h"
#include "Shared/RWGTA/DefinitiveColours.hpp"
#include "Shared/RWGTA/DefinitiveFilter.hpp"
#include "Shared/RWGTA/DefinitiveFog.hpp"
#include "Shared/RWGTA/DefinitiveReflections.hpp"
#include "Shared/RWGTA/DefinitiveWater.hpp"

export module PostEffects;

// The colours of the original filters, without their blur and trails. They are
// adapted to the UE colour grading, where the native tonemapper and HDR remain
// active, or multiply the finished picture as the PS2 does.

import Settings;
import Weather;

using namespace RWGTA::DefinitiveColours;

namespace
{
    SafetyHookInline applyValuesHook, colourOptionsHook;

    // For each hour, the master gain that gives the original's brightness, before it makes up for the sky light
    constexpr std::array<float, 24> skyLightExposure{ 6.0f, 4.5f, 4.6f, 4.6f, 4.8f, 5.2f, 9.3f, 8.0f, 3.8f, 3.3f, 3.1f, 2.9f,
        2.8f, 2.9f, 2.8f, 3.6f, 4.0f, 3.6f, 4.2f, 4.9f, 5.3f, 6.6f, 6.3f, 5.7f };

    // Centre of the game's tone mapping curve, per ACEScg channel
    constexpr std::array<float, 3> toneMiddle{ 0.41f, 0.39f, 0.36f };

    // Average colour of the original water texture
    constexpr std::array<float, 3> waterTexture{ 0.265f, 0.267f, 0.271f };

    // Share of the sky's light that the water returns. Classic Lighting has a brighter picture of the sky for rain.
    constexpr float waterLightReturned = 0.5f;
    constexpr float waterLightReturnedClassic = 0.3f;
    constexpr float waterLightReturnedClassicRain = 0.49f;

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
        // Near black, a few quantization levels in one channel cannot provide a reliable hue.
        constexpr float shadowLuminance = 0.01f;
        const float t = std::min(newLuminance / shadowLuminance, 1.0f);
        const float chromaScale = t * (3.0f - 2.0f * t) / std::max(newLuminance, shadowLuminance);
        for (size_t channel = 0; channel < 3; ++channel)
            target[channel] = oldLuminance * (1.0f + (linear[channel] - newLuminance) * chromaScale);
    }

    std::array<float, 3> ColourFilter(const WeatherColours& weather)
    {
        std::array<float, 3> gain{};
        for (size_t channel = 0; channel < 3; ++channel)
        {
            // The filter blends the frame, multiplied by the colour, over itself by the colour's alpha. The PS2 blends
            // the current frame; the PC blends the previous filtered one, evaluated here for five frames without the
            // trails.
            const float colour = std::clamp(weather.filter1[channel] / 255.0f, 0.0f, 1.0f);
            const float alpha = std::clamp(weather.filter1[3] / 255.0f, 0.0f, 1.0f);
            float previous = 1.0f;
            for (int pass = Settings.visualStyle == VisualStyle::PC ? 5 : 1; pass > 0; --pass)
                previous = (1.0f - alpha) + previous * colour * alpha;
            gain[channel] = previous;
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
            return applyValuesHook.ccall<uintptr_t>(actor);
        }
        const auto weather = GetWeatherColours();
        const bool active = weather.valid && !weather.specialEffect;
        if (!active || !Settings.restoreWeatherColours)
        {
            RWGTA::DefinitiveReflections::Disable();
            RWGTA::DefinitiveWater::ResetColour();
        }
        if (active)
        {
            auto& masterGain = *reinterpret_cast<float*>(actor + 1076);
            // The original ambient light stays almost the same through the whole day and changes little with the
            // weather, while the Definitive Edition turns its sky light from 0.1 at night up to 2.3 at a sunny noon, with
            // dips in the afternoon and evening and in bad weather that the weather curve's master gain doesn't follow.
            // The gain makes up for the sky light instead. The sky light is only a part of the scene's light, so a
            // change of its own is made up for in part.
            const int hour = static_cast<int>(weather.clock) % 24;
            const float exposure = std::lerp(skyLightExposure[hour], skyLightExposure[(hour + 1) % 24], weather.clock - std::floor(weather.clock));
            const auto* skyLight = reinterpret_cast<const float*>(actor + 696);
            const float skyLuminance = (skyLight[0] * 0.2126f + skyLight[1] * 0.7152f + skyLight[2] * 0.0722f) * skyLight[3];
            masterGain = exposure / std::pow(std::max(skyLuminance, 0.01f), 0.7f);
            if (Settings.restoreWeatherColours)
            {
                // FSkyInterpolationResult starts at 696 on all three latest
                // PC builds. Update before ApplyValues performs sky occlusion,
                // interior blending and uploads the colours to UE components.
                const auto tint = HorizonTint(weather);
                SetWeatherHue(actor, 696, Warmed(weather.ambient, tint));
                // The engine keeps a light's colour in 8 bits per channel and cuts everything above full brightness. An
                // orange evening light would lose its red and, together with the blue-grey sky, turn the streets green.
                // The intensity has no limit, so it takes over the red that the original ambient colour has.
                auto* skyLight = reinterpret_cast<float*>(actor + 696);
                const float ambientRed = skyLight[1] * ToLinear(weather.ambient[0]) / std::max(ToLinear(weather.ambient[1]), 0.0001f);
                const float excess = std::max(std::min(skyLight[0], ambientRed), 1.0f);
                for (size_t channel = 0; channel < 3; ++channel)
                    skyLight[channel] /= excess;
                skyLight[3] *= excess;
                // Without the filter that comes over the finished picture
                const auto filter = FiltersPicture() ? std::array{ 1.0f, 1.0f, 1.0f } : ColourFilter(weather);
                const float brightness = *reinterpret_cast<float*>(actor + 760);
                auto gain = LightGain(weather);
                for (auto& value : gain)
                    value = std::max(value * *reinterpret_cast<float*>(actor + 1076), 0.001f);
                std::ranges::copy(SceneColour(weather.skyBottom, filter, gain, toneMiddle, brightness), reinterpret_cast<float*>(actor + 712));
                std::ranges::copy(SceneColour(weather.skyTop, filter, gain, toneMiddle, brightness), reinterpret_cast<float*>(actor + 728));
                // The original water has no colour of its own in the timecycle: the ambient and half of the directional
                // light colour its texture.
                std::array<float, 3> water;
                for (size_t channel = 0; channel < 3; ++channel)
                    water[channel] = std::min(weather.directional[channel] * 0.5f + weather.ambient[channel], 1.0f) * waterTexture[channel];
                const bool classicLighting = RWGTA::DefinitiveFog::ClassicLighting(actor);
                // The water sends back the sky light almost only as a reflection.
                const auto reflected = RWGTA::DefinitiveReflections::ReflectedLight(skyLight);
                const float rain = *reinterpret_cast<float*>(actor + 9896);
                const float returned = classicLighting ? std::lerp(waterLightReturnedClassic, waterLightReturnedClassicRain, rain) : waterLightReturned;
                RWGTA::DefinitiveWater::SetColour(RWGTA::DefinitiveWater::MaterialColour(SceneColour(water, filter, gain, toneMiddle, brightness),
                    reflected.data(), classicLighting, returned));
                RWGTA::DefinitiveReflections::Enable({ RWGTA::DefinitiveWater::Material() });
                SetWeatherHue(actor, 744, weather.skyBottom);
                SetWeatherHue(actor, 792, weather.clouds);
                SetWeatherHue(actor, 840, weather.lowClouds);
                SetWeatherHue(actor, 856, weather.clouds);
                SetWeatherHue(actor, 872, weather.topClouds);
                SetWeatherHue(actor, 888, weather.clouds);
                std::array<float, 3> fog;
                for (size_t channel = 0; channel < 3; ++channel)
                {
                    const auto top = static_cast<int>(std::lround(weather.skyTop[channel] * 255.0f));
                    const auto bottom = static_cast<int>(std::lround(weather.skyBottom[channel] * 255.0f));
                    fog[channel] = ((top + 2 * bottom) / 3) / 255.0f;
                }
                // A blue upper sky should not cool the haze at a warm horizon.
                const auto& horizon = weather.skyBottom;
                if (horizon[0] >= horizon[1] && horizon[1] >= horizon[2] && horizon[0] > horizon[2])
                    fog = Warmed(fog, { 1.0f, horizon[1] / horizon[0], horizon[2] / horizon[0] });
                const auto fogColour = SceneColour(fog, filter, gain, toneMiddle, brightness);
                auto& fogAmount = *reinterpret_cast<float*>(actor + 988);
                if (classicLighting)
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
            RWGTA::DefinitiveFog::Install(Settings.restoreFog);
            RWGTA::DefinitiveReflections::Install();
            RWGTA::DefinitiveWater::Install();
        };
    }
} PostEffectsModuleInstance;

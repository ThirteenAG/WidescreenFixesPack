#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Original timecycle colours through the tone mapping of the Definitive Edition games
namespace RWGTA::DefinitiveColours
{
    inline float ToLinear(float value)
    {
        value = std::clamp(value, 0.0f, 1.0f);
        return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
    }

    inline float Luminance(const std::array<float, 3>& colour)
    {
        return colour[0] * 0.2126f + colour[1] * 0.7152f + colour[2] * 0.0722f;
    }

    // Slope of the game's tone mapping curve in the shadows and midtones, on logarithmic axes
    inline constexpr float toneSlope = 1.44f;

    // The sun's glow in the new sky covers most of it and turns every daytime sky nearly white. The original sun only has
    // a small corona: this share of the glow leaves the sun and a halo of that size.
    inline constexpr float sunGlow = 0.1f;

    // The tone mapping and ColorGain work on ACEScg channels
    inline std::array<float, 3> ToACEScg(const std::array<float, 3>& colour)
    {
        return
        {
            0.6131f * colour[0] + 0.3395f * colour[1] + 0.0474f * colour[2],
            0.0702f * colour[0] + 0.9164f * colour[1] + 0.0134f * colour[2],
            0.0206f * colour[0] + 0.1096f * colour[1] + 0.8698f * colour[2]
        };
    }

    inline std::array<float, 3> FromACEScg(const std::array<float, 3>& colour)
    {
        return
        {
            std::max(1.7050f * colour[0] - 0.6217f * colour[1] - 0.0833f * colour[2], 0.0f),
            std::max(-0.1303f * colour[0] + 1.1407f * colour[1] - 0.0105f * colour[2], 0.0f),
            std::max(-0.0240f * colour[0] - 0.1290f * colour[1] + 1.1530f * colour[2], 0.0f)
        };
    }

    // A value for each hour of the game clock, blended to the next hour's one
    inline float HourlyValue(const std::array<float, 24>& values, float clock)
    {
        const int hour = static_cast<int>(clock) % 24;
        return std::lerp(values[hour], values[(hour + 1) % 24], clock - std::floor(clock));
    }

    // The original ambient light stays almost the same through the whole day and changes little with the weather, while
    // the Definitive Edition's sky light swings from dark nights to bright noons, with dips in the afternoon, the evening
    // and bad weather that the weather curve's master gain doesn't follow. This master gain makes up for the sky light
    // instead. The sky light is only a part of the scene's light, so a change of its own is made up for in part, and the
    // exposure for each hour gives the original's brightness.
    inline float SkyLightMasterGain(const float* skyLight, float clock, const std::array<float, 24>& exposure)
    {
        const float skyLuminance = (skyLight[0] * 0.2126f + skyLight[1] * 0.7152f + skyLight[2] * 0.0722f) * skyLight[3];
        return HourlyValue(exposure, clock) / std::pow(std::max(skyLuminance, 0.01f), 0.7f);
    }

    // The original filters multiply the finished picture, while ColorGain multiplies the light before the tone mapping
    // and the display gamma: this is the gain that gives a grey surface the filter's colour. The brightness change stays
    // that of the filter.
    inline std::array<float, 3> SceneGain(const std::array<float, 3>& filter)
    {
        auto gain = ToACEScg({ std::pow(filter[0], 2.2f), std::pow(filter[1], 2.2f), std::pow(filter[2], 2.2f) });
        for (auto& value : gain)
            value = std::pow(value, 1.0f / toneSlope);
        const float scale = Luminance(filter) / std::max(Luminance(gain), 0.000001f);
        for (auto& value : gain)
            value *= scale;
        return gain;
    }

    // The light that the game shows as the filtered timecycle colour: the inverse of its tone mapping, at the
    // exposure set by the weather's lowest adapted brightness. Middle is what each ACEScg channel needs for half of the
    // full brightness; it differs because every game's grading has a slight tint.
    inline std::array<float, 3> SceneColour(const std::array<float, 3>& colour, const std::array<float, 3>& filter, const std::array<float, 3>& gain, const std::array<float, 3>& middle, float brightness)
    {
        auto scene = ToACEScg({ ToLinear(colour[0] * filter[0]), ToLinear(colour[1] * filter[1]), ToLinear(colour[2] * filter[2]) });
        for (size_t channel = 0; channel < 3; ++channel)
        {
            const float shown = std::min(scene[channel], 0.9f);
            scene[channel] = brightness * middle[channel] * std::pow(shown / (1.0f - shown), 1.0f / toneSlope) / gain[channel];
        }
        return FromACEScg(scene);
    }
}

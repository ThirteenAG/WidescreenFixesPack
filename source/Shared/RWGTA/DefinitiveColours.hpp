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

    // The weather curve's master gain lights the night with the Definitive Edition's own idea of its brightness: it
    // raises the gain from dusk on to between 2.2 and 3.5 times the daytime one. Against the original games that is too
    // bright in San Andreas and Vice City and far too dark in III. From 20:00 to 23:00 the gain moves to the one that
    // gives the original night's brightness, and from 4:00 to 6:00 it goes back.
    inline float NightMasterGain(float gain, float clock, float nightGain)
    {
        float night = 0.0f;
        if (clock >= 20.0f)
            night = (clock - 20.0f) / 3.0f;
        else if (clock < 4.0f)
            night = 1.0f;
        else if (clock < 6.0f)
            night = (6.0f - clock) / 2.0f;
        night = std::clamp(night, 0.0f, 1.0f);
        night = night * night * (3.0f - 2.0f * night);
        return std::lerp(gain, nightGain, night);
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

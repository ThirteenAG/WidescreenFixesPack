#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include "Shared/RWGTA/DefinitiveColours.hpp"

// The sea of the Definitive Edition games has one fixed colour. The original games give it one for every hour and weather.
namespace RWGTA::DefinitiveWater
{
    namespace detail
    {
        using Colour = std::array<float, 4>;

        // FVectorParameterValue of a material instance
        struct Parameter
        {
            std::array<uint32_t, 4> info; // name, association and index
            Colour colour;
            std::array<uint32_t, 4> expression;
        };

        inline void(__fastcall* setParameter)(uint8_t* material, const std::array<uint32_t, 4>* info, const Colour* colour) = nullptr;
        inline GameRef<uint8_t*> gameInterface;
        inline uint8_t* recoloured = nullptr;
        inline Colour gameColour{};

        // Null until a map with water is loaded
        inline uint8_t* Material()
        {
            const auto* water = *reinterpret_cast<uint8_t**>(gameInterface + 0x160);
            return water ? *reinterpret_cast<uint8_t* const*>(water + 0x2C8) : nullptr;
        }

        // Water Base Color is the first colour parameter; the second one is the foam's
        inline Parameter& BaseColour(uint8_t* material)
        {
            return **reinterpret_cast<Parameter**>(material + 0xF0);
        }

        inline void SetBaseColour(uint8_t* material, const Colour& colour)
        {
            alignas(16) const Colour value = colour;
            const auto info = BaseColour(material).info;
            setParameter(material, &info, &value);
        }
    }

    using detail::Material;

    // Scene is the light that the water has to send to the camera. Only the sky light (a colour and its intensity)
    // lights the water, and its material returns a share of it.
    inline std::array<float, 3> MaterialColour(const std::array<float, 3>& scene, const float* skyLight, bool classicLighting, float returned)
    {
        const std::array<float, 3> light{ skyLight[0] * skyLight[3], skyLight[1] * skyLight[3], skyLight[2] * skyLight[3] };
        float share = 1.0f;
        if (!classicLighting)
        {
            // The new lighting adds reflections of the sky: about a twentieth of its light by day and almost nothing at
            // night. The colour makes room for them, or the sea would be far too bright.
            const float sky = DefinitiveColours::Luminance(light);
            const float reflection = 0.05f * sky * std::min(sky, 1.0f);
            share = std::clamp(1.0f - reflection / std::max(DefinitiveColours::Luminance(scene), 0.0001f), 0.3f, 1.0f);
        }
        std::array<float, 3> colour;
        for (size_t channel = 0; channel < 3; ++channel)
            colour[channel] = std::min(share * scene[channel] / std::max(light[channel] * returned, 0.0001f), 1.0f);
        return colour;
    }

    inline void SetColour(const std::array<float, 3>& colour)
    {
        auto* material = detail::Material();
        if (!material)
            return;
        if (material != detail::recoloured)
        {
            detail::gameColour = detail::BaseColour(material).colour;
            detail::recoloured = material;
        }
        detail::SetBaseColour(material, { colour[0], colour[1], colour[2], detail::gameColour[3] });
    }

    // Gives the water the game's own colour again
    inline void ResetColour()
    {
        auto* material = detail::Material();
        if (!detail::recoloured || !material)
            return;
        if (material == detail::recoloured)
            detail::SetBaseColour(material, detail::gameColour);
        detail::recoloured = nullptr;
    }

    inline void Install()
    {
        detail::setParameter = reinterpret_cast<decltype(detail::setParameter)>(hook::pattern("48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 56 41 57 48 83 EC 20 44 8B 0A 48 8D B9 F0 00 00 00").get_first());
        detail::gameInterface.SetAddress(injector::ReadRelativeOffset(hook::pattern("48 8B 05 ? ? ? ? 48 89 4A 20 48 8B 88 60 01 00 00 49 89 08 C3").get_first(3)).as_int());
    }
}

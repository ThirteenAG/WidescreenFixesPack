#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include "Shared/RWGTA/DefinitiveColours.hpp"

// The original PS2 games multiply the finished picture by the colours of their filter, and what gets brighter than white
// stays white. The engine's scene colour scale works at the same point: after the tone mapping, before the HUD and the
// menus. Its shader only uses it for pictures without HDR.
namespace RWGTA::DefinitiveFilter
{
    using Filter = std::optional<std::array<float, 3>>;

    // The last picture of the game was made for an HDR display
    inline bool hdr = false;

    // The light of the scene under the filter. The Definitive Edition games light the scene as bright as the original
    // games look with their filter, so the filter's own brightness has to come off the light first.
    inline std::array<float, 3> SceneGain(const std::array<float, 3>& filter)
    {
        const float gain = std::pow(std::max(DefinitiveColours::Luminance(filter), 0.001f), -2.2f / DefinitiveColours::toneSlope);
        return { gain, gain, gain };
    }

    namespace detail
    {
        // The filter multiplies the picture's gamma encoded colours, the engine's scale multiplies their linear light.
        // The two agree on the colours that end up at half of the full brightness.
        inline float LinearScale(float filter)
        {
            const float colour = 0.5f / std::max(filter, 1.0f);
            return DefinitiveColours::ToLinear(colour * filter) / DefinitiveColours::ToLinear(colour);
        }

        inline Filter (*currentFilter)() = nullptr;
        inline size_t colourScale = 0; // FSceneView::ColorScale
        inline SafetyHookInline calcSceneViewHook;

        // ULocalPlayer::CalcSceneView
        inline uint8_t* __fastcall CalcSceneView(uint8_t* player, uint8_t* family, float* location, float* rotation, void* viewport, void* drawer, int32_t pass)
        {
            auto* view = calcSceneViewHook.fastcall<uint8_t*>(player, family, location, rotation, viewport, drawer, pass);
            hdr = family[113] != 0; // FSceneViewFamily::bIsHDR
            if (!view || hdr)
                return view;
            if (const auto filter = currentFilter())
            {
                auto* scale = reinterpret_cast<float*>(view + colourScale);
                for (size_t channel = 0; channel < 3; ++channel)
                    scale[channel] *= LinearScale((*filter)[channel]);
            }
            return view;
        }
    }

    // The function returns the colours to multiply the picture by, or nothing.
    inline void Install(Filter (*currentFilter)())
    {
        detail::currentFilter = currentFilter;
        detail::colourScale = injector::ReadMemory<uint32_t>(hook::pattern("41 0F 10 85 F8 00 00 00 0F 11 83 ? ? ? ?").get_first(11), true);
        const auto calcSceneView = hook::pattern("4C 8B DC 55 53 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 49 89 73 E8 48 8B F2 49 89 7B E0 4D 89 63 D8 4D 89 6B D0 4C 8B E9").get_first();
        detail::calcSceneViewHook = safetyhook::create_inline(calcSceneView, detail::CalcSceneView);
    }
}

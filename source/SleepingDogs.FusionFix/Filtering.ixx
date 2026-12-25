module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Filtering;

import Engine;

// Anisotropic filtering: the game filters all textures of its world with one degree, which only the overall graphics
// quality sets: none on Low, 4x on Normal, 8x on High and 16x on Extreme. The options don't show it and it isn't saved,
// so with a quality of its own (Custom) the game starts with 4x. The chosen degree is now the lowest one; textures with
// another filter, shadows, the picture's effects and the menus don't use it.

namespace Filtering
{
    // 0: none, 1: 2x, 2: 4x, 3: 8x, 4: 16x
    int nLowestQuality = 0;

    SafetyHookInline shSetQuality{};
    void SetQuality(int quality)
    {
        shSetQuality.unsafe_call<void>(std::max(quality, nLowestQuality));
    }
}

class TextureFiltering
{
public:
    TextureFiltering()
    {
        WFP::onInitEvent() += []()
        {
            const auto degree = uint32_t(FixSettings().Int("GRAPHICS.AnisotropicFiltering"));
            if (!degree)
                return;
            Filtering::nLowestQuality = std::countr_zero(degree);
            auto setQuality = hook::pattern("48 83 EC 28 85 C9 74 09 B8 01 00 00 00 D3 E0 EB 02 33 C0 39 05");
            // The degree the game starts with, for a display mode it doesn't know and leaves alone
            GameRef<int> nDegree;
            nDegree.SetAddress(Engine::Operand<int>(setQuality.get_first(21)));
            nDegree = std::max(int(nDegree), int(degree));
            Filtering::shSetQuality = safetyhook::create_inline(setQuality.get_first(), Filtering::SetQuality);
        };
    }
} TextureFiltering;

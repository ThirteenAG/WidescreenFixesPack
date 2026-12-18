module;

#include "stdafx.h"

export module Clouds;

import Settings;

// The original game draws no clouds in Extra Sunny weather and its sunny clouds at 160 of 255 opacity, on the PS2 and
// on PC alike. The DE sky gives Extra Sunny the same clouds as Sunny. With the PS2 and PC visual styles, the cloud
// density the sky moves towards follows the original amounts; the sky's own easing keeps weather changes smooth.
namespace
{
    GameRef<float> CloudCoverage;
    GameRef<float> ExtraSunnyness;
    constexpr float sunnyCloudOpacity = 160.0f / 255.0f;
}

class Clouds
{
public:
    Clouds()
    {
        WFP::onInitEvent() += []()
        {
            CloudCoverage.SetAddress(injector::ReadRelativeOffset(hook::pattern("F3 0F 11 05 ? ? ? ? 66 85 D3 74 0C F3 0F 58 C1 F3 0F 11 05").get_first(4)).as_int());
            ExtraSunnyness.SetAddress(injector::ReadRelativeOffset(hook::pattern("F3 0F 11 05 ? ? ? ? 66 83 FA 04 75 0C F3 0F 58 C1 F3 0F 11 05 ? ? ? ? 44 0F B6 0D").get_first(4)).as_int());

            // xmm9: the density the sky's clouds move towards
            static auto densityHook = safetyhook::create_mid(hook::pattern("F3 44 0F 59 8F ? ? ? ? F3 44 0F 58 8F ? ? ? ? F3 44 0F 5C CE").get_first(18), [](SafetyHookContext& c)
            {
                if (Settings.visualStyle == VisualStyle::DE)
                    return;
                const float extraSunny = std::clamp<float>(ExtraSunnyness, 0.0f, 1.0f);
                const float sunny = std::clamp(1.0f - CloudCoverage - extraSunny, 0.0f, 1.0f);
                c.xmm9.f32[0] *= 1.0f - extraSunny - sunny * (1.0f - sunnyCloudOpacity);
            });
        };
    }
} CloudsInstance;

module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module FarShadows;

import ComVars;

// The sun's shadows are split into cascades, each one covering a range of distance from the camera. Many levels give
// fixed ends for the cascades, and the last one ends a few hundred metres away, so the shadows of trees and hills
// further away are missing. With the setting on, the last cascade reaches at least 650 metres; the nearer ones keep
// their ends, so the shadows close to the car stay as sharp as before. Views with fewer than three cascades or without
// fixed ends are left as they are.

namespace
{
    constexpr float FarShadowDistance = 650.0f;
    constexpr uint32_t FixedEndCount = 3;

    SafetyHookMid FixedEndsHook;

    // The fixed cascade ends of a view are copied to the stack for the cascade setup: ebx = the view, xmm0 = the last
    // of the three ends, about to be written
    // view + 0x14A80: the number of cascades
    void RaiseLastCascade(SafetyHookContext& regs)
    {
        // With fewer cascades the last one also covers the road close to the car
        if (*reinterpret_cast<uint32_t*>(regs.ebx + 0x14A80) != FixedEndCount)
            return;

        regs.xmm0.f32[0] = std::max(regs.xmm0.f32[0], FarShadowDistance);
    }

    void Apply()
    {
        (void)(FixSettings().Bool("GRAPHICS.FarShadows") ? FixedEndsHook.enable() : FixedEndsHook.disable());
    }
}

class FarShadows
{
public:
    FarShadows()
    {
        WFP::onInitEvent() += []()
        {
            // Only reached for views with fixed cascade ends; the others go on two instructions later
            auto pattern = hook::pattern("F3 0F 11 44 24 78 8D 44 24 70 8B BF 84 89 00 00");
            FixedEndsHook = safetyhook::create_mid(pattern.get_first(), RaiseLastCascade, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("GRAPHICS.FarShadows", []() { Apply(); });
        };
    }
} FarShadows;

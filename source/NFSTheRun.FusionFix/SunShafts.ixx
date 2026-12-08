module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d11.h>

export module SunShafts;

import ComVars;
import SunShaftsPass;

namespace
{
    constexpr float Strength = 0.02f;

    // The sky of a view. The sun's light comes from the same direction.
    struct Sky
    {
        float sunColour[3];
        uint8_t pad0C[0x48];
        float sunRotationX;     // degrees above the horizon
        float sunRotationY;
        uint8_t pad5C[0x1DC];
        float sunScale;
    };
    static_assert(offsetof(Sky, sunRotationX) == 0x54);
    static_assert(offsetof(Sky, sunScale) == 0x238);

    struct Texture
    {
        uint8_t pad00[0x68];
        ID3D11Texture2D* resource;
    };

    // The world is complete, motion blur, bloom and the colours of the screen follow: ebx = the renderer, edi = the view
    SafetyHookMid SceneHook;
    void DrawSunShafts(SafetyHookContext& regs)
    {
        const auto& sky = *reinterpret_cast<const Sky*>(regs.edi + 0x14A00);
        constexpr float radians = 3.14159265f / 180.0f;
        const float x = sky.sunRotationX * radians, y = sky.sunRotationY * radians;

        static SunShaftsPass pass;
        pass.Render(
        {
            .scene = (*reinterpret_cast<Texture* const*>(regs.ebx + 0x8A00))->resource,
            .depth = (*reinterpret_cast<Texture* const*>(regs.ebx + 0x8A58))->resource,
            .sun = { std::sin(y) * std::cos(x), std::sin(x), std::cos(y) * std::cos(x) },
            .disc = (std::max)({ sky.sunColour[0], sky.sunColour[1], sky.sunColour[2] }) * sky.sunScale,
            .viewProjection = reinterpret_cast<const float*>(regs.edi + 0x420),
            .strength = Strength,
        });
    }

    // The hook is only in place while the setting needs it
    void Apply()
    {
        (void)(FixSettings().Bool("GRAPHICS.SunShafts") ? SceneHook.enable() : SceneHook.disable());
    }
}

class SunShafts
{
public:
    SunShafts()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("8B 83 84 89 00 00 80 B8 AE 01 00 00 00 74 ? 80 BF 62 11 00 00 00");
            SceneHook = safetyhook::create_mid(pattern.get_first(), DrawSunShafts, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("GRAPHICS.SunShafts", []() { Apply(); });
        };
    }
} SunShafts;

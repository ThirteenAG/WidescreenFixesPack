#pragma once
#include "Shared/Console/Viewport.hpp"

namespace console::gta
{
    // The camera stores the tangent of each half-angle, followed by its reciprocal.
    struct ViewWindow
    {
        float x, y;
    };

    inline ViewWindow Project(float horizontal, float aspect, float factor, bool preserveFrame)
    {
        constexpr float base = 4.0f / 3.0f;
        float halfWidth = horizontal * factor;
        if (preserveFrame && aspect < base)
            return { halfWidth, halfWidth / aspect };
        return { halfWidth * (aspect / base), halfWidth / base };
    }

    inline Transform Hud(float width, float aspect, float constraint, float scale, float x, float y)
    {
        constexpr float base = 4.0f / 3.0f;
        if (aspect < base)
            scale *= aspect / base;
        return Transform::anchored(base, aspect, scale, x, y, hud_edge(x, width, aspect, constraint));
    }
}

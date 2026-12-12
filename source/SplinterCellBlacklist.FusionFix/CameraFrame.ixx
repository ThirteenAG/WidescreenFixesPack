module;

#include <stdafx.h>
#include <algorithm>
#include <cmath>
#include <iterator>

export module CameraFrame;

export namespace CameraFrame
{
    constexpr float Reference = 16.0f / 9.0f;
    constexpr float Radians = 3.14159265358979323846f / 180.0f;

    inline bool Cinematic(int kind, int mode)
    {
        return kind == 8 || (kind == 2 && (mode == 248 || mode == 249 || mode == 250));
    }

    // A blend between two cameras (CameraEntity_Blender), its angle goes from one camera's to the other's
    inline bool Blend(int kind)
    {
        return kind == 4;
    }

    // Aiming over the shoulder or through a scope, and throwing (the modes named _Zoom, _Scope and _Arc)
    inline bool Aiming(int mode)
    {
        constexpr int modes[] =
        {
            3, 4, 7, 8, 11, 12, 14, 15, 16, 17, 21, 22, 51, 54, 59, 61,
            63, 66, 70, 71, 72, 80, 82, 84, 91, 97, 102, 104, 106, 108, 110, 112,
            114, 115, 117, 119, 121, 123, 125, 126, 128, 130, 131, 133, 135, 136, 138, 140,
            141, 143, 145, 146, 148, 150, 151, 153, 155, 156, 158, 160, 161, 163, 165, 166,
            168, 169, 171, 173, 174, 176, 178, 179, 181, 183, 184, 186, 189, 191, 192, 193,
            195, 197, 198, 200, 201, 203, 204, 206, 210, 212, 214, 216, 218, 220, 222, 224,
            225, 227, 254, 256, 318, 319, 321, 322, 325, 326, 327, 328, 330, 331, 334, 335,
            336, 337, 346, 352, 354, 364, 366, 388, 390
        };
        return std::binary_search(std::begin(modes), std::end(modes), mode);
    }

    // Cameras that don't follow the player: gadgets, the remote sniper, drones, turrets, fixed and cinematic cameras, kills and Mark and
    // Execute shots, scripted events, interactive screens, rails
    inline bool Authored(int mode)
    {
        return (mode >= 230 && mode <= 252) || (mode >= 258 && mode <= 316) || (mode >= 338 && mode <= 340) || mode == 384 || mode == 391;
    }

    // The camera that follows the player (CameraEntity_Mode), whatever the player does: all of its modes have to be wider or narrower
    // together, the view would jump when the player climbs, carries a body, peeks or runs otherwise
    inline bool Gameplay(int kind, int mode)
    {
        return kind == 2 && mode >= 0 && !Aiming(mode) && !Authored(mode);
    }

    inline bool Valid(float angle, float aspect)
    {
        return std::isfinite(angle) && angle > 0.0f && angle < 180.0f && std::isfinite(aspect) && aspect > 0.0f;
    }

    inline float Horizontal(float angle, float aspect)
    {
        return Valid(angle, aspect) ? 2.0f * std::atan(std::tan(angle * Radians * 0.5f) * aspect / Reference) / Radians : angle;
    }

    inline float Target(float angle, float factor, float aspect)
    {
        if (!Valid(angle, aspect))
            return angle;
        factor = std::isfinite(factor) ? std::clamp(factor, 0.5f, 2.0f) : 1.0f;
        if (factor == 1.0f)
            return angle;
        const auto maximum = 2.0f * std::atan(std::tan(75.0f * Radians) * Reference / aspect) / Radians;
        return std::clamp(angle * factor, 1.0f, std::max(1.0f, maximum));
    }

    inline float SceneInput(float angle, float aspect, bool nativeCorrection, bool wideSupport, bool limit)
    {
        if (!Valid(angle, aspect))
            return angle;
        const bool nativeWide = nativeCorrection && aspect > Reference;
        if ((!wideSupport || nativeWide) && !limit)
            return angle;
        float horizontal = wideSupport || nativeWide ? Horizontal(angle, aspect) : angle;
        if (nativeWide && (!limit || horizontal <= 150.0f))
            return angle;
        if (limit)
            horizontal = std::min(horizontal, 150.0f);
        if (nativeWide)
            return 2.0f * std::atan(std::tan(horizontal * Radians * 0.5f) * Reference / aspect) / Radians;
        return horizontal;
    }
}

module;

#include "stdafx.h"
#include <numbers>

export module Wheels;

import Engine;

namespace Wheels
{
    constexpr ptrdiff_t pWorld = 0x140;
    constexpr ptrdiff_t fFraction = 0x8CC;

    // The vehicle keeps two sets of wheel angles, one step apart.
    constexpr ptrdiff_t fStep = 0x40C;
    constexpr ptrdiff_t fRemainder = 0x410;
    constexpr ptrdiff_t aAngles = 0x23D0;
    constexpr ptrdiff_t aPreviousAngles = 0x2470;
    constexpr ptrdiff_t pWheelIndices = 0x2A18;

    uint8_t** ppPhysics = nullptr;

    struct Quaternion
    {
        float x, y, z, w;
    };

    Quaternion* (*GetRotation)(uint8_t* vehicle, Quaternion* rotation, uint32_t wheel) = nullptr;
    Quaternion* OnGetRotation(uint8_t* vehicle, Quaternion* rotation, uint32_t wheel)
    {
        auto result = GetRotation(vehicle, rotation, wheel);
        auto index = (*reinterpret_cast<uint32_t**>(vehicle + pWheelIndices))[wheel];
        auto angle = reinterpret_cast<float*>(vehicle + aAngles)[index];
        auto previous = reinterpret_cast<float*>(vehicle + aPreviousAngles)[index];
        if (angle == previous)
            return result;

        // The wheels step at 30 Hz. Include the fraction of the current physics step in the time since the last turn.
        auto world = *reinterpret_cast<uint8_t**>(*ppPhysics + pWorld);
        auto fraction = *reinterpret_cast<float*>(world + fFraction);
        auto step = *reinterpret_cast<float*>(vehicle + fStep);
        auto remainder = *reinterpret_cast<float*>(vehicle + fRemainder);
        auto blend = std::clamp((remainder + step * fraction) * 30.0f, 0.0f, 1.0f);

        // Roll back only the unshown part of the spin about the wheel's local X axis. Keep the steering and camber.
        auto turn = std::remainder(angle - previous, 2.0f * std::numbers::pi_v<float>);
        auto halfAngle = turn * (1.0f - blend) * 0.5f;
        auto s = std::sin(halfAngle);
        auto c = std::cos(halfAngle);
        auto [x, y, z, w] = *result;
        *result = { x * c + w * s, y * c + z * s, z * c - y * s, w * c - x * s };
        return result;
    }
}

class WheelsInit
{
public:
    WheelsInit()
    {
        WFP::onInitEventAsync() += []()
        {
            auto physics = Engine::Pattern("48 8B 0D ? ? ? ? E8 ? ? ? ? FF C8 41 39 C7 4C 8B 7C 24 70 75 0E");
            Wheels::ppPhysics = reinterpret_cast<uint8_t**>(physics.get_first<uint8_t>(7) + *physics.get_first<int32_t>(3));

            auto rotation = Engine::Pattern("48 8B 81 18 2A 00 00 45 89 C0 46 8B 0C 80 48 8B 81 40 2A 00 00 49 C1 E1 06 41 0F 28 44 01 10");
            Wheels::GetRotation = Engine::ReplaceVirtual(rotation.get_first(), Wheels::OnGetRotation);
        };
    }
} WheelsInit;

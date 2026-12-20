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
    constexpr ptrdiff_t pVehicleData = 0x21F0;
    constexpr ptrdiff_t vSteeringAxis = 0xFE0;
    constexpr ptrdiff_t fWheelX = 0xA70;
    constexpr ptrdiff_t bSteers = 0xAF4;
    constexpr ptrdiff_t nWheelStride = 0x240;
    constexpr ptrdiff_t aSteering = 0x23B0;
    constexpr ptrdiff_t aPreviousSteering = 0x2450;
    constexpr ptrdiff_t aAngles = 0x23D0;
    constexpr ptrdiff_t aPreviousAngles = 0x2470;
    constexpr ptrdiff_t pWheelIndices = 0x2A18;

    uint8_t** ppPhysics = nullptr;

    struct Quaternion
    {
        float x, y, z, w;
    };

    using RotationGetter = Quaternion* (*)(uint8_t*, Quaternion*, uint32_t);
    RotationGetter GetRotation = nullptr;
    RotationGetter GetUnspunRotation = nullptr;

    Quaternion* Interpolate(uint8_t* vehicle, Quaternion* result, uint32_t wheel, bool spin)
    {
        auto index = (*reinterpret_cast<uint32_t**>(vehicle + pWheelIndices))[wheel];
        auto steering = reinterpret_cast<float*>(vehicle + aSteering)[index] - reinterpret_cast<float*>(vehicle + aPreviousSteering)[index];
        auto turn = spin ? reinterpret_cast<float*>(vehicle + aAngles)[index] - reinterpret_cast<float*>(vehicle + aPreviousAngles)[index] : 0.0f;
        if (steering == 0.0f && turn == 0.0f)
            return result;

        // The wheels step at 30 Hz. Include the fraction of the current physics step in the time since the last turn.
        auto world = *reinterpret_cast<uint8_t**>(*ppPhysics + pWorld);
        auto fraction = *reinterpret_cast<float*>(world + fFraction);
        auto step = *reinterpret_cast<float*>(vehicle + fStep);
        auto remainder = *reinterpret_cast<float*>(vehicle + fRemainder);
        auto blend = std::clamp((remainder + step * fraction) * 30.0f, 0.0f, 1.0f);

        auto half = (1.0f - blend) * 0.5f;

        // The steering axis is in vehicle space. Mirror its X component for the left wheel
        // and convert from the vehicle simulation's coordinates to the model's (-X, Z, Y).
        auto hub = vehicle + index * nWheelStride;
        if (steering != 0.0f && *reinterpret_cast<bool*>(hub + bSteers))
        {
            auto data = *reinterpret_cast<uint8_t**>(vehicle + pVehicleData);
            auto axis = reinterpret_cast<float*>(data + vSteeringAxis);
            auto side = *reinterpret_cast<float*>(hub + fWheelX) < 0.0f ? -1.0f : 1.0f;
            auto angle = -steering * half;
            auto scale = std::sin(angle) / std::sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
            auto a = -side * axis[0] * scale;
            auto b = axis[2] * scale;
            auto c = axis[1] * scale;
            auto d = std::cos(angle);
            auto [x, y, z, w] = *result;
            *result = { d * x + a * w + b * z - c * y, d * y + b * w + c * x - a * z,
                        d * z + c * w + a * y - b * x, d * w - a * x - b * y - c * z };
        }

        // Spin is applied last, about the wheel's local X axis.
        if (turn != 0.0f)
        {
            auto angle = std::remainder(turn, 2.0f * std::numbers::pi_v<float>) * half;
            auto s = std::sin(angle);
            auto c = std::cos(angle);
            auto [x, y, z, w] = *result;
            *result = { x * c + w * s, y * c + z * s, z * c - y * s, w * c - x * s };
        }
        return result;
    }

    Quaternion* OnGetRotation(uint8_t* vehicle, Quaternion* rotation, uint32_t wheel)
    {
        return Interpolate(vehicle, GetRotation(vehicle, rotation, wheel), wheel, true);
    }

    // Parts attached to the hub follow steering and camber without spinning.
    Quaternion* OnGetUnspunRotation(uint8_t* vehicle, Quaternion* rotation, uint32_t wheel)
    {
        return Interpolate(vehicle, GetUnspunRotation(vehicle, rotation, wheel), wheel, false);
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

            auto unspun = Engine::Pattern("48 8B 81 18 2A 00 00 45 89 C0 46 8B 0C 80 48 8B 81 40 2A 00 00 49 C1 E1 06 41 0F 28 44 01 20");
            Wheels::GetUnspunRotation = Engine::ReplaceVirtual(unspun.get_first(), Wheels::OnGetUnspunRotation);
        };
    }
} WheelsInit;

#pragma once
#include "Shared/NFS/Vibration.hpp"

// Controller vibration of the Underground games. The PC versions still work out the vibration of the two controller
// ports from the same events, but don't pass it on to the controller.
namespace NFSPortRumble
{
    // Plays up to three effects on a motor; the strength is the strongest one's, 0-255
    struct Rumbler
    {
        void* envelopes[3];
        float times[3];
        float intensities[3];
        int8_t priorities[3];
        int32_t strength;
        int32_t previousStrength;
    };
    static_assert(sizeof(Rumbler) == 48);

    // The effects only use the first rumbler of a port
    using Port = std::array<Rumbler, 2>;

    inline GameRef<std::array<Port, 2>> Ports;
    inline NFSVibration::Motors PadMotors;

    // The game takes every device with force feedback for a steering wheel. Without any force actuators counted for
    // a pad it gets no steering wheel forces.
    inline void KeepWheelForcesOffPads(bool (*isPad)(int joystick))
    {
        static bool (*IsPad)(int joystick) = isPad;
        auto pattern = hook::pattern("40 83 F8 02 7F 07 89 04 B5 ? ? ? ? 5F B8 01 00 00 00");
        static auto ForceActuatorHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            constexpr int MaxActuators = 2;
            if (IsPad(regs.esi))
                regs.eax = MaxActuators;
        });
    }

    // Once per frame, with whether the player is driving with a pad now and the XInput slot of the pad
    inline void Frame(bool driving, int pad, bool bothMotors)
    {
        if (!driving || pad < 0)
        {
            PadMotors.Stop();
            return;
        }

        auto& ports = Ports.get();
        float strength = std::max(ports[0][0].strength, ports[1][0].strength) / 255.0f;
        PadMotors.Set(pad, strength, bothMotors ? strength : 0.0f);
    }

    // The window messages that stop the motors
    inline void Message(UINT msg, WPARAM wParam)
    {
        if (msg == WM_CLOSE || msg == WM_DESTROY || (msg == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE))
            PadMotors.Stop();
    }
}

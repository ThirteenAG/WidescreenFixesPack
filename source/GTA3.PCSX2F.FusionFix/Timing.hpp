#pragma once
#include "ps2/patches.hpp"

namespace timing
{
    // CHud::Draw flashes money, status, wanted stars and radar using individual counter bits.
    constexpr uintptr_t periods[] = {
        0x2D0000, 0x2D0068, 0x2D00D0, 0x2D01D4, 0x2D0280, 0x2D02BC,
        0x2D042C, 0x2D04D8, 0x2D060C, 0x2D1050, 0x2D1294, 0x2D185C,
        0x2FED40, // rampage countdown
        0x2922AC, 0x292BC8, // player update intervals of 16 and 32 ticks
        0x2F6980, // radio name lasts 60 original frames
        0x2DB960, 0x31FE28, // lightning duration and helicopter blink
        0x365CB0, 0x365CBC, 0x366190, 0x36619C, 0x3661A8, // plane impact sequence
        0x366410, 0x36641C, 0x3668F0, 0x3668FC, 0x366908,
        0x20B948, 0x20B9B0, 0x20C050, 0x20C094, // chase sample offsets and capacity
        0x3348D0, 0x3348F8, // local far-emitter frame index
        0x217B44, // WAIT parameter collection
        0x1BF504, // vehicle countdown conversion
        0x1B9040, // player boat input dispatch
        0x1BB17C, 0x1BB24C, 0x1BB330, // boat brake, throttle and rudder
        0x1A6E48, // ProcessControlInputs steering response
        0x28FA5C, // CPhysical::ProcessControl angular damping
        0x1B0CD4, // Dodo lift bias
        0x1B0160, // rear handbrake force per frame, high half of 20000.0f
        0x1CD780, // FinishLaunchCB player impulse
        0x1CD6C0, 0x1CD6E0, 0x1CD6F4, 0x1CD720, 0x1CD734, // horizontal launch speeds
        // Single-phase periodic checks use an AND mask of N-1.
        0x198BAC, 0x199E58, 0x19CE0C, 0x1A0C1C, 0x1B14D4, 0x1B25BC, 0x1B28DC,
        0x1CB438, 0x1CF9DC, 0x1D5A64, 0x1D6BBC, 0x1DCBE0, 0x1E0328, 0x1E1E64,
        0x1E6348, 0x1EBCC4, 0x1ED858, 0x1F5920, 0x1F59CC, 0x20C044, 0x253E68,
        0x2A85EC, 0x2A8D70, 0x2C04C8, 0x2C4264, 0x2D69B8,
        0x309734, 0x3097A8, 0x309990, 0x310808, 0x312D00, 0x314CE8,
        0x315014, 0x3312E4, 0x366BE0
    };
    constexpr unsigned periodCount = sizeof(periods) / sizeof(*periods);
    pcsx2::Patch patches[periodCount + 1];
    bool available;
    bool enabled;
    float remainder[3], previousStep;
    uint32_t cachedFrame, whole;
    bool cached, pending;
    pcsx2::GameFunction<void()> particles, clouds, processWorld;
    pcsx2::GameCallback<float(float)> verticalCallback;
    pcsx2::GameCallback<void()> worldCallback;
    pcsx2::GameCallback<void()> particleCallback, cloudCallback;
    pcsx2::GameFunction<void(uintptr_t, uintptr_t, int)> collect;
    pcsx2::GameCallback<void(uintptr_t, uintptr_t, int)> collectCallback;
    pcsx2::GameCallback<uint32_t(float)> clipped, elapsed, scriptStep;

    template<unsigned I>
    uint32_t Milliseconds(float value)
    {
        if (enabled)
        {
            value += remainder[I];
            remainder[I] = value - float(uint32_t(value));
        }
        return uint32_t(value);
    }

    uint32_t ScriptStep(float value)
    {
        if (!enabled)
            return uint32_t(value);
        // The script engine and every active on-screen timer share this frame's time.
        const auto frame = *reinterpret_cast<volatile uint32_t*>(0x4169C4);
        if (!cached || frame != cachedFrame)
        {
            cached = true;
            cachedFrame = frame;
            whole = Milliseconds<2>(value);
        }
        return whole;
    }

    float StepScale()
    {
        return *reinterpret_cast<float*>(0x4169BC) * (30.0f / 50.0f);
    }

    float VerticalSpeed(float speed)
    {
        // The stop test compares absolute vertical speed to 0.005. At high FPS
        // a single gravity step can fall below that threshold at the apex.
        float share = StepScale();
        return enabled && share > 0 && share < 1 ? std::fabs(speed) / share : std::fabs(speed);
    }

    pcsx2::GameCallback<uint32_t(float)> vehicleTick;

    uint32_t VehicleTick(float value)
    {
        // ProcessDelayedExplosion truncates 27.8 ticks at 30 Hz. Truncating
        // both half steps independently loses one tick per pair. Split the
        // original integer decrement, sharing the phase across all vehicles.
        const auto frame = *reinterpret_cast<volatile uint32_t*>(0x4169C4);
        return (uint32_t(value * 2.0f) + (frame & 1u)) >> 1;
    }

    using BoatInput = void(uintptr_t, int);
    pcsx2::GameFunction<BoatInput> boatInput;
    pcsx2::GameCallback<BoatInput> boatCallback;

    void BoatThrottle(uintptr_t boat, int pad)
    {
        const float before = *reinterpret_cast<const float*>(boat + 0x340);
        boatInput(boat, pad);
        auto& thrust = *reinterpret_cast<float*>(boat + 0x218);
        // The native 30 Hz update applies the full filtered throttle before
        // integrating motion. Predict the next half step on acceleration only.
        // Keep the actual input history at +340 intact for the next update.
        if (before >= 0.0f && thrust > before)
            thrust += std::sqrt(0.9f) * (thrust - before);
    }

    pcsx2::GameFunction<void(uintptr_t)> waterResistance;
    pcsx2::GameCallback<void(uintptr_t)> waterCallback;

    void WaterResistance(uintptr_t boat)
    {
        if (!enabled)
            return waterResistance(boat);

        // CBoat divides each local velocity coefficient by drag once per
        // update. Two half steps must retain the original fraction together.
        // Leave the native transforms and the resulting pitch torque intact.
        const auto forward = reinterpret_cast<const float*>(boat + 0x10);
        const auto velocity = reinterpret_cast<const float*>(boat + 0x94);
        const float mass = *reinterpret_cast<const float*>(boat + 0xDC);
        const float volume = *reinterpret_cast<const float*>(boat + 0x354);
        const float speed = forward[0] * velocity[0] + forward[1] * velocity[1] + forward[2] * velocity[2];
        const float drag = 1.0f + (speed * speed + 0.05f) * 0.001f * mass * volume * volume;
        auto resistance = reinterpret_cast<float*>(boat + 0x2F8);
        const float saved[] = { resistance[0], resistance[1], resistance[2] };
        for (int i = 0; i < 3; ++i)
            if (saved[i] > 0.0f)
                resistance[i] = std::sqrt(saved[i] * drag);
        waterResistance(boat);
        for (int i = 0; i < 3; ++i)
            resistance[i] = saved[i];
    }

    void World()
    {
        if (!enabled)
            return processWorld();
        // Both normal and low-friction wheel paths read this coefficient directly.
        auto& rolling = *reinterpret_cast<float*>(0x440454);
        const float original = rolling;
        rolling *= StepScale();
        processWorld();
        rolling = original;
    }

    void Particles()
    {
        if (!enabled)
            return particles();
        // This call includes CParticleObject::UpdateAll. Preserve the elapsed simulation
        // time as well as the per-update fade and emission rates.
        auto& step = *reinterpret_cast<float*>(0x4169BC);
        if (!pending)
        {
            previousStep = step;
            pending = true;
            return;
        }
        pending = false;
        const float saved = step;
        step += previousStep;
        particles();
        step = saved;
    }

    void Clouds()
    {
        if (!enabled)
            return clouds();
        auto& rotation = *reinterpret_cast<float*>(0x416FC8);
        auto& spin = *reinterpret_cast<uint32_t*>(0x416FCC);
        const float start = rotation;
        const auto oldSpin = spin;
        clouds();
        rotation = start + (rotation - start) * 0.5f;
        // The wind term already uses the timestep. Only the base 18 units are per frame.
        spin = oldSpin + (spin - oldSpin > 9 ? spin - oldSpin - 9 : 0);
    }

    pcsx2::GameCallback<void(uintptr_t, uintptr_t, int)> waitCallback;

    void WaitParameters(uintptr_t script, uintptr_t ip, int count)
    {
        collect(script, ip, count);
        if (!*reinterpret_cast<uint8_t*>(0x4F1913))
            return;

        // Cinematic WAIT chains resume on the first update at or beyond
        // their deadline. The original clock advances by 33 whole ms at
        // normal speed. Preserve those boundaries without delaying WAIT 0.
        auto& delay = *reinterpret_cast<int32_t*>(0x4D2F60);
        const float share = StepScale();
        if (delay > 0 && delay <= INT32_MAX - 32 && share > 0.49f && share < 0.51f)
            delay = ((delay + 32) / 33) * 33;
    }

    void Parameters(uintptr_t script, uintptr_t ip, int count)
    {
        collect(script, ip, count);
        if (!enabled)
            return;
        // ROTATE_OBJECT and SLIDE_OBJECT take fixed increments per script update.
        auto parameters = reinterpret_cast<float*>(0x4D2F60);
        float share = StepScale();
        if (count == 4)
            parameters[2] *= share;
        else
        {
            for (int i = 4; i <= 6; ++i)
                parameters[i] *= share;
        }
    }

    void Set(bool sixty)
    {
        if (!available || enabled == sixty)
            return;
        for (unsigned i = 0; i <= periodCount; ++i)
        {
            auto status = sixty ? patches[i].enable() : patches[i].disable();
            if (status != PCSX2_HOOK_OK)
            {
                while (i)
                {
                    --i;
                    if (sixty)
                        patches[i].disable();
                    else
                        patches[i].enable();
                }
                std::snprintf(OSDText[0], OSDStringSize, "GTA III frame rate patch failed (%u)", unsigned(status));
                return;
            }
        }
        enabled = sixty;
        remainder[0] = remainder[1] = remainder[2] = 0;
        pending = cached = false;
    }

    void Install()
    {
        if (waitCallback.bind(WaitParameters) != PCSX2_HOOK_OK ||
            vehicleTick.bind(VehicleTick) != PCSX2_HOOK_OK ||
            boatInput.bind(0x1BB130) != PCSX2_HOOK_OK || boatCallback.bind(BoatThrottle) != PCSX2_HOOK_OK)
            return;
        waterResistance.bind(0x1B89E0);
        waterCallback.bind(WaterResistance);
        injector::MakeCALL(0x1BA890, waterCallback.address());
        processWorld.bind(0x2A85D0);
        worldCallback.bind(World);
        injector::MakeCALL(0x27A8E4, worldCallback.address());
        verticalCallback.bind(VerticalSpeed);
        injector::MakeCALL(0x1B19E4, verticalCallback.address());
        particles.bind(0x2C62C0);
        particleCallback.bind(Particles);
        injector::MakeCALL(0x27A874, particleCallback.address());
        clouds.bind(0x318D40);
        cloudCallback.bind(Clouds);
        injector::MakeCALL(0x27A8B4, cloudCallback.address());
        scriptStep.bind(ScriptStep);
        injector::MakeCALL(0x21FA74, scriptStep.address());
        injector::MakeCALL(0x2B8978, scriptStep.address());
        clipped.bind(Milliseconds<0>);
        elapsed.bind(Milliseconds<1>);
        injector::MakeCALL(0x2A1CC4, clipped.address());
        injector::MakeCALL(0x2A1D28, elapsed.address());
        collect.bind(0x220640);
        collectCallback.bind(Parameters);
        injector::MakeCALL(0x35DB04, collectCallback.address());
        injector::MakeCALL(0x35E2F4, collectCallback.address());
        // TheGame waits until frameCount reaches two VBlanks before updating CTimer.
        static constexpr uint32_t single = 0x28420001;
        auto status = patches[periodCount].create(injector::detail::backend, 0x27CEAC, &single, 1);
        bool periodic = false;
        for (unsigned i = 0; i < periodCount && status == PCSX2_HOOK_OK; ++i)
        {
            const auto instruction = *reinterpret_cast<const uint32_t*>(periods[i]);
            // An AND mask for every Nth frame changes from N-1 to 2N-1.
            const auto address = periods[i];
            if (address == 0x1B9040 || address == 0x1BF504 || address == 0x217B44)
            {
                // Restore the native calls when returning to 30 Hz.
                const auto target = address == 0x1B9040 ? boatCallback.address() :
                    address == 0x1BF504 ? vehicleTick.address() : waitCallback.address();
                const uint32_t call = 0x0C000000u | (target >> 2);
                status = patches[i].create(injector::detail::backend, address, &call, 1);
                continue;
            }
            if (address == 0x28FA5C || address == 0x1BB17C || address == 0x1BB24C || address == 0x1BB330)
            {
                // Two half steps must retain the original fraction. Angular
                // damping multiplies velocity directly. Boat filters instead
                // store the fraction of the remaining input gap to close.
                const float rate = address == 0x28FA5C ? std::sqrt(0.99f) :
                    1.0f - std::sqrt(address == 0x1BB330 ? 0.8f : 0.9f);
                const auto low = *reinterpret_cast<const uint32_t*>(address + 4);
                uint32_t bits;
                std::memcpy(&bits, &rate, sizeof(bits));
                const uint32_t pair[] = { (instruction & 0xFFFF0000) | (bits >> 16),
                                          (low & 0xFFFF0000) | (bits & 0xFFFF) };
                status = patches[i].create(injector::detail::backend, address, pair, 2);
                continue;
            }
            if (address == 0x1A6E48)
            {
                // Steering closes 0.2 * timestep of the remaining gap. Two
                // half steps must leave the same gap as one 30 Hz update.
                constexpr float step = 50.0f / 60.0f;
                const float rate = (1.0f - std::sqrt(1.0f - 0.2f * 2.0f * step)) / step;
                uint32_t bits;
                std::memcpy(&bits, &rate, sizeof(bits));
                const uint32_t pair[] = { 0x3C020000 | (bits >> 16), 0x34430000 | (bits & 0xFFFF) };
                status = patches[i].create(injector::detail::backend, address, pair, 2);
                continue;
            }
            if (address >= 0x1CD6C0 && address <= 0x1CD734)
            {
                // The corrected player arc reaches the floor after 35 half
                // steps instead of 18 full steps. Preserve horizontal travel
                // for the idle speed and both locomotion blends. FinishLaunchCB
                // still keeps faster existing momentum.
                const auto low = *reinterpret_cast<const uint32_t*>(address + 4);
                uint32_t bits = (instruction << 16) | (low & 0xFFFF);
                float speed;
                std::memcpy(&speed, &bits, sizeof(speed));
                speed *= 36.0f / 35.0f;
                std::memcpy(&bits, &speed, sizeof(bits));
                const uint32_t pair[] = { (instruction & 0xFFFF0000) | (bits >> 16),
                                          (low & 0xFFFF0000) | (bits & 0xFFFF) };
                status = patches[i].create(injector::detail::backend, address, pair, 2);
                continue;
            }
            const bool interval = address == 0x2922AC || address == 0x292BC8 || address == 0x3661A8 ||
                address == 0x366908;
            const bool shift = address == 0x20B948 || address == 0x20B9B0 || address == 0x20C050;
            periodic |= address == 0x198BAC;
            // Initialise s0 in the close-list branch delay slot. The nonempty
            // loop also leaves s0 zero on exit. Reuse its old clear for SRL v1,1
            // so emitter buckets rotate without modifying the global frame count.
            // Gravity is applied before displacement. Halving the step adds
            // half the step difference times gravity to the effective launch
            // velocity. For a 70-unit ped this is 70 * 0.008 * (50/60) / 2
            // force units. The closest LUI-only value to 8.5 - 0.233 is 8.25.
            // The Dodo samples pitch and vertical slip before applying lift.
            // At half steps it climbs less even at matched airspeed. Runway
            // tests at two release speeds put the 60 Hz bias at 0.51171875.
            const uint32_t replacement = address == 0x1B0CD4 ? 0x3C023F03 :
                address == 0x1CD780 ? 0x3C024104 :
                address == 0x3348D0 ? 0x00008025 :
                address == 0x3348F8 ? 0x00031842 : address == 0x1B0160 ? 0x3C02461C :
                shift ? instruction + 0x40 : instruction + (instruction & 0xFFFF) + unsigned(periodic || interval);
            status = patches[i].create(injector::detail::backend, periods[i], &replacement, 1);
        }
        available = status == PCSX2_HOOK_OK;
        if (status != PCSX2_HOOK_OK)
            std::snprintf(OSDText[0], OSDStringSize, "GTA III frame rate patch failed (%u)", unsigned(status));
    }
}

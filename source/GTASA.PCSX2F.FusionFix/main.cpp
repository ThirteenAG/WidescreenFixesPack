#include "ps2/runtime.hpp"
#include "ps2/patches.hpp"
#include "ps2/game_abi.hpp"
#include "Shared/Console/PS2Display.hpp"
#include "Shared/Console/PS2Settings.hpp"
#include "Shared/Console/GtaRw/Projection.hpp"
#include "Shared/Console/Cutscene.hpp"
#include <cstdio>
#include <cstring>
#include "Cheats.hpp"
#ifdef WFP_CONSOLE_DEBUG
#include "Debug.hpp"
#endif
#include "Radio.hpp"
#include "Controls.hpp"
#include "Icons.hpp"

PCSX2F_CFG_SETTINGS();
PCSX2F_STATE_LOAD_GENERATION();
PCSX2F_EFFECTIVE_ASPECT()

extern "C"
{
    int CompatibleCRCList[] = { 0x2C6BE434 };
    int PCSX2Data[PCSX2Data_Size] = { 1 };
    char OSDText[OSDStringNum][OSDStringSize] = { { 1 } };
    char FrameLimitUnthrottle;
}

namespace
{
    constexpr uintptr_t aspectCalls[] = { 0x245F9C, 0x2468F0, 0x246970, 0x246A58 };
    constexpr uintptr_t cameraCall = 0x21DFE4;
    pcsx2::GameCallback<float()> aspectCallback;
    pcsx2::GameCallback<void(float)> cameraCallback;
    console::ps2settings::Value settings[] = {
        { "MAIN", "HudScale", "1.0" },
        { "MAIN", "HudAspectRatioConstraint", "Auto" },
        { "MAIN", "ForceAspectRatio", "Auto" },
        { "MAIN", "FOVFactor", "1.0" },
        { "MAIN", "SkipIntro", "1" },
        { "MAIN", "UnthrottleEmuDuringLoading", "1" },
        { "CONTROLS", "ModernControlScheme", "1" },
        { "CONTROLS", "PCControlScheme", "0" },
        { "MAIN", "MouseSensitivity", "1.0" },
        { "MAIN", "InvertMouseY", "0" },
        { "MAIN", "FPSLimit", "30" },
        { "MAIN", "CutsceneBorders", "3" },
        { "CONTROLS", "HoldVehicleCamera", "0" },
        { "MAIN", "SubtitlesScale", "1.0" },
        { "MAIN", "GamepadIcons", "0" },
        { "MAIN", "GamepadCameraSpeed", "1.0" },
        { "MAIN", "InvertGamepadY", "0" },
        { "MAIN", "LockRadioStation", "0" },
        { "MAIN", "DisableBlur", "1" },
        { "MISC", "VCSCamShake", "0" },
        { "MISC", "VCSCamShakeMinSpeed", "117" },
        { "MISC", "VCSCamShakeIntensity", "100" },
        { "MISC", "ReplaceTextShadowWithOutline", "0" },
        { "MISC", "DisableWhiteCrosshairDot", "0" },
        { "MISC", "FullscreenMap", "1" },
        { "MAIN", "TextLanguage", "auto" }
    };
    console::ps2settings::LiveValues liveSettings{ settings };
    float forcedAspect{};
    float hudAspect{};
    bool vehicleShake{};
    int textOutline{};
    int shakeSpeed{ 117 }, shakeStrength{ 100 };
    float hudScale{ 1.0f };
    float fovFactor{ 1.0f };
    float subtitlesScale{ 1.0f };
    bool loaded{};
    constexpr console::CutsceneFrame cinematicFrame{ 16.0f / 9.0f };
    int borderSides{ 3 };
    bool drawingBorders{};
    pcsx2::GameFunction<void(float)> updateStep;
    pcsx2::GameCallback<void(float)> stepCallback;

    volatile float spinDamping = 0.99f;
    volatile float bikeStopSpeed = 0.005f;
    float objectStep = 1.0f;
    float* transmissionBlend{};
    SafetyMipsMid transmission;
    SafetyMipsMid jumpLaunch;

    void AdjustJump(SafetyMipsContext& registers)
    {
        if (*reinterpret_cast<const uint8_t*>(0x66804C) != 1)
            return;
        const auto ped = uintptr_t(registers.s2);
        if (!*reinterpret_cast<const uintptr_t*>(ped + 0x4B8))
            return;

        // Gravity is applied before displacement. Two half steps give
        // the player a higher arc than one full step. At 60 Hz a launch
        // of 8.25 restores the apex, but leaves 35 half steps of travel
        // in place of 18 full steps. Compensate before adding platform speed.
        const float fraction = console::bounded(2.0f - *reinterpret_cast<const float*>(0x66C1B4) * 1.2f, 0.0f, 1.0f, 0.0f);
        registers.f21 = float(registers.f21) * (1.0f - fraction / 34.0f);
        const float travel = 1.0f + fraction / 35.0f;
        const float minimum = float(registers.f20);
        registers.f20 = minimum * travel;

        // On solid ground the task keeps the existing velocity above
        // the minimum. Scale both sides of that comparison equally.
        const auto task = uintptr_t(registers.s0);
        if (*reinterpret_cast<const uintptr_t*>(ped + 0x5A8) ||
            *reinterpret_cast<const uintptr_t*>(task + 0x1C) ||
            *reinterpret_cast<const uint8_t*>(task + 0x22))
            return;
        auto* velocity = reinterpret_cast<float*>(ped + 0x44);
        if (velocity[0] * velocity[0] + velocity[1] * velocity[1] >= minimum * minimum)
        {
            velocity[0] *= travel;
            velocity[1] *= travel;
        }
    }

    bool samplingDrive{};

    void ScaleInertia(SafetyMipsContext& registers)
    {
        // The transmission compares the current fraction of the gear's
        // speed range with its previous sample. Convert that difference to
        // a 30 Hz interval before multiplying by engine inertia.
        if (!samplingDrive && objectStep > 0.0f && objectStep < 1.0f)
            registers.f4 = float(registers.f4) / objectStep;
    }

    using Collect = void(uintptr_t, int);
    pcsx2::GameFunction<Collect> collect;
    pcsx2::GameCallback<Collect> motionHook;
    SafetyMipsMid scriptClock;

    // The script pool ends where ScriptSpace begins.
    bool ValidThread(uintptr_t thread)
    {
        return thread >= 0x6AD370 && thread < 0x6B2770 && (thread - 0x6AD370) % 0xE0 == 0;
    }

    bool arcade{}, lowrider{};

    void UpdateMinigames()
    {
        bool mainRunning = false, basketball = false, dancing = false, cabinet = false, contest = false;
        unsigned remaining = 96;
        for (auto thread = *reinterpret_cast<const uintptr_t*>(0x66BC88); thread;
             thread = *reinterpret_cast<const uintptr_t*>(thread))
        {
            if (!remaining-- || !ValidThread(thread))
                return;
            const auto* name = reinterpret_cast<const char*>(thread + 8);
            switch (*name)
            {
            case 'b': basketball |= !std::memcmp(name, "bball", 6); break;
            case 'l': contest |= !std::memcmp(name, "lowr", 5); break;
            case 'm': mainRunning |= !std::memcmp(name, "main", 5); break;
            case 'd':
                dancing |= !std::memcmp(name, "dance", 6);
                cabinet |= !std::memcmp(name, "dual", 5);
                break;
            case 's': cabinet |= !std::memcmp(name, "shtr", 5); break;
            case 'g': cabinet |= !std::memcmp(name, "grav", 5); break;
            case 'n': cabinet |= !std::memcmp(name, "none", 5); break;
            }
        }
        sa::controls::dancing = dancing;
        arcade = cabinet;
        lowrider = contest;

        // An orphaned basketball global prevents the next instance from
        // creating a ball. Require the exact test in the US 3.00 script.
        auto& busy = *reinterpret_cast<int32_t*>(0x6B45A0);
        constexpr uint8_t test[] = { 0x38, 0x00, 0x02, 0x30, 0x1E, 0x04, 0x00 };
        if (mainRunning && !basketball && busy == 1 &&
            !std::memcmp(reinterpret_cast<const void*>(0x6B2770 + 0x19ECB), test, sizeof(test)))
            busy = 0;
    }

    void UpdateGymDelay(float step)
    {
        // All four gym scripts do WAIT 0, increment global 8838, then
        // accept Cancel if the result exceeds 20. The increment itself
        // is about to execute. Count elapsed 30 Hz steps up to that test.
        static int previous{};
        static float elapsed{};
        auto& counter = *reinterpret_cast<int32_t*>(0x6BAFA8);
        if (counter < 1 || counter > 20 || counter - 1 != previous || step >= 1.0f)
        {
            elapsed = float(counter);
            previous = counter;
            return;
        }
        constexpr uint8_t increment[] = { 0x08, 0x00, 0x02, 0x38, 0x88, 0x04, 0x01 };
        auto thread = *reinterpret_cast<const uintptr_t*>(0x66BC88);
        for (unsigned i = 0; thread && i < 96; ++i, thread = *reinterpret_cast<const uintptr_t*>(thread))
        {
            if (!ValidThread(thread))
                return;
            if (std::memcmp(reinterpret_cast<const char*>(thread + 8), "gym", 3))
                continue;
            const auto ip = *reinterpret_cast<const uintptr_t*>(thread + 20);
            if (ip < 0x6B2770 || ip > 0x1FFFFF8 || std::memcmp(reinterpret_cast<const void*>(ip), increment, sizeof(increment)))
                continue;
            elapsed += step;
            const int next = int(elapsed + step);
            previous = counter = next > 0 ? next - 1 : 0;
            return;
        }
        elapsed = float(counter);
        previous = counter;
    }

    void ScriptMilliseconds(SafetyMipsContext& registers)
    {
        UpdateMinigames();
        const bool sixty = *reinterpret_cast<const uint8_t*>(0x66804C) == 1;
        UpdateGymDelay(sixty ? console::bounded(*reinterpret_cast<const float*>(0x66C1B4) * 0.6f, 0.0f, 1.0f, 1.0f) : 1.0f);
        // The script service computes two integer deltas independently of
        // CTimer. s3 advances both timers of each active thread, s1 advances
        // the six vehicle checks. Keep separate remainders across stalls.
        static float clipped{}, unclipped{};
        if (!sixty)
        {
            clipped = unclipped = 0.0f;
            return;
        }
        const auto carry = [](uintptr_t source, float& remainder, uint32_t& result)
        {
            const float step = *reinterpret_cast<const float*>(source);
            if (step > 0.0f && step < 5000.0f)
            {
                const float ms = remainder + step * 20.0f;
                result = uint32_t(ms);
                remainder = ms - float(result);
            }
        };
        carry(0x66C1B0, clipped, registers.s1);
        carry(0x66C1B4, unclipped, registers.s3);
    }

    void CollectMotion(uintptr_t script, int count)
    {
        collect(script, count);
        auto* params = reinterpret_cast<float*>(0x6FEB10);
        // ROTATE_OBJECT takes a single angular step. SLIDE_OBJECT takes
        // three axis steps. Neither opcode scales them before interpolation.
        if (count == 4)
            params[2] *= objectStep;
        else if (count == 8)
            for (int i = 4; i <= 6; ++i)
                params[i] *= objectStep;
    }

    SafetyMipsMid integrate, rotor;
    uintptr_t sampledVehicle{};
    float initialX{}, initialY{}, initialZ{};
    SafetyMipsMid suspensionSample;
    float spinX{}, spinY{};
    SafetyMipsMid planePoint, skidSpring;
    bool secondSkidStep{};
    unsigned skidContacts{};

    void HelicopterSprings(SafetyMipsContext& registers)
    {
        secondSkidStep = false;
        static uintptr_t owner{};
        static uint32_t lastFrame{};
        static float compression[4]{};
        if (!sampledVehicle || registers.s2 != sampledVehicle ||
            *reinterpret_cast<const int*>(sampledVehicle + 0x5D0) != 3)
            return;
        const auto& pad = *reinterpret_cast<const sa::controls::Controller*>(0x7016C0);
        if (!pad.cross || objectStep < 0.4f || objectStep > 0.6f)
        {
            owner = 0;
            skidContacts = 0;
            return;
        }

        // The rotor unloads the landing gear in just two 30 Hz steps.
        // A second spring sample halfway through each impulse removes
        // support too soon. Pair the solver's local compression samples
        // while in contact. Leave the actual collision records alone.
        const auto frame = *reinterpret_cast<const uint32_t*>(0x66C1B8);
        auto* current = reinterpret_cast<float*>(registers.sp + 0x110);
        if (owner == sampledVehicle && lastFrame + 1 == frame)
        {
            owner = 0;
            secondSkidStep = true;
            for (int i = 0; i < 4; ++i)
                if (current[i] < 1.0f && compression[i] < 1.0f)
                    current[i] = compression[i];
            return;
        }
        bool contact = false;
        skidContacts = 0;
        for (int i = 0; i < 4; ++i)
        {
            compression[i] = current[i];
            contact |= current[i] < 1.0f;
        }
        owner = contact ? sampledVehicle : 0;
        lastFrame = frame;
    }

    void RunwayPoint(SafetyMipsContext& registers)
    {
        if (!sampledVehicle || registers.s2 != sampledVehicle || registers.s3 >= 4 ||
            objectStep < 0.25f || objectStep >= 1.0f)
            return;

        auto* contact = reinterpret_cast<float*>(registers.sp + 0xE0 + 12 * registers.s3);
        const auto type = *reinterpret_cast<const int*>(sampledVehicle + 0x5D0);
        if (type == 3)
        {
            // Use the same unloading sample for the matching damper.
            static float vertical[4]{};
            const auto line = unsigned(registers.s3);
            if (!secondSkidStep)
            {
                vertical[line] = contact[2];
                skidContacts |= 1u << line;
            }
            else if (skidContacts & (1u << line))
                contact[2] = vertical[line];
            return;
        }
        if (type != 4)
            return;

        // The wing impulse follows the suspension. Even at steady speed
        // the damper sees a downward impulse from gravity minus the
        // spring, before lift balances it. Reconstruct that intermediate
        // velocity over the original step for the tire load calculation.
        const auto* offset = reinterpret_cast<const float*>(registers.sp + 0x80 + 12 * registers.s3);
        const auto* speed = reinterpret_cast<const float*>(sampledVehicle + 0x44);
        const float dz = speed[2] - initialZ;
        const float pitch = (speed[3] - spinX) * offset[1] - (speed[4] - spinY) * offset[0];
        contact[2] += (dz + pitch) * (1.0f / objectStep - 1.0f);
    }

    void SampleSpring(SafetyMipsContext& registers)
    {
        if (!sampledVehicle || registers.s4 != sampledVehicle || registers.a0 >= 4 ||
            objectStep < 0.25f || objectStep >= 1.0f ||
            *reinterpret_cast<const int*>(sampledVehicle + 0x5D0) != 9)
            return;
        const auto* speed = reinterpret_cast<const float*>(sampledVehicle + 0x44);
        const auto* offset = reinterpret_cast<const float*>(registers.sp + 0x140 + 12 * registers.a0);
        auto* contact = reinterpret_cast<float*>(registers.sp + 0x170 + 12 * registers.a0);
        const float dz = speed[2] - initialZ;
        const float pitch = (speed[3] - spinX) * offset[1] - (speed[4] - spinY) * offset[0];
        // CBike samples the wheel after the spring impulse. Averaged over
        // one original interval, the shorter steps sample half the step
        // difference early. Include angular velocity at this contact so
        // the rear brake disengages when the wheel lifts off the ground.
        contact[2] += (dz + pitch) * (0.5f / objectStep - 0.5f);
    }

    void RotorVelocity(SafetyMipsContext& registers)
    {
        if (!sampledVehicle || registers.s3 != sampledVehicle || objectStep <= 0.0f || objectStep >= 1.0f)
            return;
        // Gravity is already in the velocity when FlyingControl computes
        // lift. Sample both damping terms at the original end of the
        // gravity step without changing the physical velocity itself.
        const auto matrix = *reinterpret_cast<const uintptr_t*>(sampledVehicle + 0x14);
        const float gravity = *reinterpret_cast<const float*>(0x663E6C);
        const float correction = gravity * (50.0f / 30.0f) * (1.0f - objectStep);
        registers.f2 = float(registers.f2) - correction;
        // The rotor-axis dot product doubles only on ascent (16EA44).
        const float projection = float(registers.f22);
        const float speed = std::min(projection, projection * 0.5f) -
            correction * *reinterpret_cast<const float*>(matrix + 0x28);
        registers.f22 = std::max(speed, speed * 2.0f);
    }

    void SampleVehicle()
    {
        sampledVehicle = 0;
        const auto player = *reinterpret_cast<const uintptr_t*>(0x70A160);
        if (!player || !(*reinterpret_cast<const uint8_t*>(player + 0x4A5) & 1))
            return;
        const auto vehicle = *reinterpret_cast<const uintptr_t*>(player + 0x5CC);
        if (!vehicle)
            return;
        // Only the player vehicle, excluding trains, trailers and scripted aircraft.
        const auto type = *reinterpret_cast<const int*>(vehicle + 0x5D0);
        if ((type < 0 || type > 5) && type != 9 && type != 10)
            return;
        const auto* speed = reinterpret_cast<const float*>(vehicle + 0x44);
        initialX = speed[0];
        initialY = speed[1];
        initialZ = speed[2];
        spinX = speed[3];
        spinY = speed[4];
        sampledVehicle = vehicle;
    }

    using Drive = float(uintptr_t, float*, uint8_t*, float*, float*, float*, float*, unsigned, unsigned);
    pcsx2::GameFunction<Drive> drive;
    pcsx2::GameCallback<Drive> driveCallback;

    float DriveAcceleration(uintptr_t box, float* throttle, uint8_t* gear, float* change,
                            float* speed, float* previous, float* inertia, unsigned wheels, unsigned boost)
    {
        // The native upshift compares speed once at the start of each
        // 30 Hz interval. Checking halfway through it puts the second
        // half of the same impulse into a higher gear. Keep that sample
        // for the remaining fraction while the controls are unchanged.
        static uintptr_t owner{};
        static uint32_t lastFrame{};
        static float pedal{}, remaining{}, acceleration{};
        static unsigned contacts{}, mode{};
        const auto frame = *reinterpret_cast<const uint32_t*>(0x66C1B8);
        const auto vehicle = reinterpret_cast<uintptr_t>(gear) - 0x4BC;
        if (!sampledVehicle || vehicle != sampledVehicle || *reinterpret_cast<const int*>(vehicle + 0x5D0) > 2 ||
            objectStep <= 0.0f || objectStep >= 1.0f ||
            !wheels || *throttle <= 0.0f || !transmissionBlend)
        {
            if (owner == vehicle)
                owner = 0;
            return drive(box, throttle, gear, change, speed, previous, inertia, wheels, boost);
        }
        if (owner == vehicle && lastFrame + 1 == frame && contacts == wheels && mode == boost &&
            pedal == *throttle && remaining >= objectStep * 0.5f)
        {
            lastFrame = frame;
            remaining -= objectStep;
            return acceleration * objectStep;
        }
        owner = vehicle;
        lastFrame = frame;
        pedal = *throttle;
        contacts = wheels;
        mode = boost;
        remaining = 1.0f - objectStep;
        const float blend = *transmissionBlend;
        *transmissionBlend = 0.85f;
        samplingDrive = true;
        const float impulse = drive(box, throttle, gear, change, speed, previous, inertia, wheels, boost);
        samplingDrive = false;
        *transmissionBlend = blend;
        acceleration = impulse / objectStep;
        return impulse;
    }

    void IntegrateVehicle(SafetyMipsContext& registers)
    {
        if (!sampledVehicle || registers.s1 != sampledVehicle)
            return;
        // ApplySpeed integrates the final velocity over the whole step.
        // For constant acceleration that leads the continuous solution by
        // half a step times delta-v. Match the 30 Hz lead along the
        // powered axis, leaving the actual velocity untouched.
        const auto* speed = reinterpret_cast<const float*>(sampledVehicle + 0x44);
        const float deltaX = speed[0] - initialX;
        const float deltaY = speed[1] - initialY;
        const float dt = *reinterpret_cast<const float*>(0x66C1B0);
        const float fullStep = objectStep * (50.0f / 30.0f);
        if (dt <= 0.0f || fullStep <= 0.0f || objectStep >= 1.0f)
            return;
        const float lead = (50.0f / 30.0f - fullStep) * 0.5f * (dt / fullStep);
        const auto matrix = *reinterpret_cast<const uintptr_t*>(sampledVehicle + 0x14);
        auto* position = reinterpret_cast<float*>(matrix + 0x30);
        // Project onto the drive axis. Exclude coasting, lateral slip
        // and the nonlinear stop/reverse transition (less than one
        // original step of forward motion left at this deceleration).
        const auto& pad = *reinterpret_cast<const sa::controls::Controller*>(0x7016C0);
        const auto type = *reinterpret_cast<const int*>(sampledVehicle + 0x5D0);
        if (type == 3)
        {
            if (pad.cross || pad.square)
                position[2] += (speed[2] - initialZ) * lead;
            return;
        }
        const auto* forward = reinterpret_cast<const float*>(matrix + 0x10);
        const float delta = deltaX * forward[0] + deltaY * forward[1];
        const float longitudinal = initialX * forward[0] + initialY * forward[1];
        // Pedalling already advances with the BMX animation.
        if (delta > 0.0f && type == 10)
            return;
        if (longitudinal < 0.0f || (delta > 0.0f ? !pad.cross : !pad.square) ||
            longitudinal + delta + delta / objectStep <= 0.0f)
            return;
        position[0] += forward[0] * delta * lead;
        position[1] += forward[1] * delta * lead;
    }

    void UpdateStep(float cycles)
    {
        updateStep(cycles);
        sampledVehicle = 0;
        // The native timer truncates each frame's delta to whole milliseconds.
        // At one field per frame that loses about 40 ms per second. Carry the
        // remainder without changing the floating point step used by physics.
        static float fraction{};
        if (*reinterpret_cast<const uint8_t*>(0x66804C) != 1)
        {
            objectStep = 1.0f;
            spinDamping = 0.99f;
            bikeStopSpeed = 0.005f;
            if (transmissionBlend)
                *transmissionBlend = 0.85f;
            fraction = 0.0f;
            return;
        }
        // The game measures each step in fiftieths of a second. Compute
        // this once per frame, outside the per-entity air resistance loop.
        objectStep = console::bounded(*reinterpret_cast<const float*>(0x66C1B0) * (30.0f / 50.0f), 0.0f, 1.0f, 1.0f);
        SampleVehicle();
        spinDamping = std::pow(0.99f, objectStep);
        bikeStopSpeed = 0.005f * objectStep;
        if (transmissionBlend)
            *transmissionBlend = std::pow(0.85f, objectStep);
        const auto ticksPerMs = *reinterpret_cast<const uint32_t*>(0x66C1EC);
        if (!ticksPerMs || cycles <= 0.0f)
            return;
        const float delta = cycles / float(ticksPerMs);
        if (delta >= 300.0f)
            return;
        fraction += delta - float(uint32_t(delta));
        if (fraction >= 1.0f)
        {
            fraction -= 1.0f;
            ++*reinterpret_cast<uint32_t*>(0x66C194);
            ++*reinterpret_cast<uint32_t*>(0x66C198);
            ++*reinterpret_cast<uint32_t*>(0x66C19C);
        }
    }

    // Each instruction has a frame interval or a single frame-counter bit
    // as its immediate. Double that immediate only at the one-field cap.
    struct FrameInterval
    {
        uintptr_t site;
        uint32_t instruction;
        bool periodicMask{};
        pcsx2::Patch patch{};
    };

    FrameInterval frameIntervals[] =
    {
        // Upside-down vehicle fire check and two garage occupancy checks.
        // These use frame & (period - 1), unlike a single flashing bit.
        { 0x2626BC, 0x3042001F, true },
        { 0x2E565C, 0x3063001F, true }, { 0x2E6AC4, 0x3063001F, true },
        // Player group catch-up, weather region and low-altitude weather checks.
        { 0x1A1EBC, 0x3042007F, true },
        { 0x2BC620, 0x3042000F, true }, { 0x2BDCB4, 0x30420007, true },
        // Vehicle siren, AI and police checks. Keep the seed and comparison
        // phase intact. Each branch still runs once per full period.
        { 0x14C6E0, 0x30630007, true }, { 0x14DCAC, 0x3042000F, true },
        { 0x18F718, 0x3084001F, true }, { 0x1B8670, 0x30630007, true },
        { 0x1B8820, 0x30630007, true }, { 0x1BC3B8, 0x3084000F, true },
        { 0x1E0970, 0x3084003F, true },
        // World checks and garage maintenance. Only change the bird spawn
        // test, leaving the separate six-slot index used for culling alone.
        { 0x2A2D6C, 0x3084001F, true }, { 0x2E2E28, 0x3084000F, true },
        { 0x4B99F8, 0x308401FF, true },
        // Conversation and ambient weapon audio.
        { 0x55FCB8, 0x3042003F, true }, { 0x598B20, 0x306303FF, true },
        // The talking ped alternates two equal phases. Scale the period
        // and the halfway comparison together.
        { 0x19B324, 0x30630007, true }, { 0x19B328, 0x2C610004 },
        // Ped speech uses (frame + random seed) modulo 16384. Keep the
        // per-ped staggering while preserving the period in game seconds.
        { 0x1957D8, 0x30423FFF, true }, { 0x2BBF4C, 0x30423FFF, true },
        { 0x3BF6B4, 0x30423FFF, true }, { 0x41889C, 0x30423FFF, true },
        { 0x43020C, 0x30423FFF, true }, { 0x45F73C, 0x30423FFF, true },
        // HUD, radar and rampage flashing
        { 0x2A9920, 0x30630008 }, { 0x2A9A80, 0x30630008 },
        { 0x2A9BA8, 0x30630008 }, { 0x2A9C10, 0x30630008 },
        { 0x2A9C70, 0x30630008 }, { 0x2AC8CC, 0x30630008 },
        { 0x2AA578, 0x30420004 }, { 0x2AA618, 0x30420004 },
        { 0x2ADC8C, 0x30630004 }, { 0x2ADDD8, 0x30630004 },
        { 0x2D17B0, 0x30420001 },
        // Fixed-phase and seeded periodic branches. Preserve one hit per
        // period. Do not expand any mask used as an array index.
        { 0x11BF88, 0x30630003, true },
        { 0x133710, 0x30420003, true },
        { 0x15E2F8, 0x24030014 },
        { 0x173578, 0x30630002 },
        { 0x182158, 0x3063001F, true },
        { 0x194CB4, 0x3042001F, true },
        { 0x1955DC, 0x30420003, true },
        { 0x1A28B4, 0x30630003, true },
        { 0x1A6880, 0x3084001F, true },
        { 0x1A9714, 0x30840007, true },
        { 0x1B4374, 0x30630010 },
        { 0x1C5C04, 0x30840007, true },
        { 0x1C7678, 0x30630003, true },
        { 0x261914, 0x3042000F, true },
        { 0x26BF50, 0x30630004 },
        { 0x2838D4, 0x3063003F, true },
        { 0x284010, 0x30840007, true },
        { 0x29817C, 0x3042000F, true },
        { 0x29A97C, 0x30420003, true },
        { 0x29A9B0, 0x3063003F, true },
        { 0x2CD7DC, 0x3042003F, true },
        { 0x301F18, 0x30630003, true },
        { 0x31E450, 0x3084001F, true },
        { 0x3AC9F4, 0x30840007, true },
        { 0x469214, 0x3063007F, true },
        { 0x4692F4, 0x3063007F, true },
        { 0x478958, 0x30420007, true },
        { 0x4C2FB4, 0x30420007, true },
        { 0x50C56C, 0x30A4001F, true },
        { 0x58218C, 0x3084000F, true },
        // Frontend and bullet pass sounds have a five-frame cooldown.
        { 0x55ADC0, 0x24420005 }, { 0x55AEC8, 0x24420005 },
        { 0x55B108, 0x24420005 }, { 0x55B2A8, 0x24420005 },
        { 0x55B3E0, 0x24420005 }, { 0x55B518, 0x24420005 },
        { 0x55B650, 0x24420005 }, { 0x55BD18, 0x24420005 }
    };

    bool intervalsReady{};

    void InstallFrameIntervals()
    {
        for (auto& entry : frameIntervals)
        {
            const auto replacement = entry.instruction + (entry.instruction & 0xFFFF) + unsigned(entry.periodicMask);
            if (*reinterpret_cast<const uint32_t*>(entry.site) != entry.instruction ||
                entry.patch.create(injector::detail::backend, entry.site, &replacement, 1) != PCSX2_HOOK_OK)
            {
                std::snprintf(OSDText[7], OSDStringSize, "SA frame interval site rejected");
                return;
            }
        }
        intervalsReady = true;
    }

    void ApplyFrameRate()
    {
        if (!intervalsReady)
            return;
        long fps{};
        const bool sixty = console::ps2settings::integer(settings[10], fps) && fps == 60;
        // The vblank handler counts fields before presenting. Leave the other bytes alone.
        auto& interval = *reinterpret_cast<volatile uint8_t*>(0x66804C);
        if (interval != 1 && interval != 2)
            return;
        for (auto& entry : frameIntervals)
        {
            if (entry.patch && entry.patch.enabled() != sixty &&
                (sixty ? entry.patch.enable() : entry.patch.disable()) != PCSX2_HOOK_OK)
            {
                for (auto& previous : frameIntervals)
                {
                    if (&previous == &entry)
                        break;
                    if (previous.patch.enabled() != (interval == 1))
                        interval == 1 ? previous.patch.enable() : previous.patch.disable();
                }
                std::snprintf(OSDText[7], OSDStringSize, "SA frame interval switch failed");
                return;
            }
        }
        interval = sixty ? 1 : 2;
    }

    float ReadMultiplier(const console::ps2settings::Value& setting, float minimum, float maximum)
    {
        char* end{};
        const auto value = std::strtof(setting.value, &end);
        if (end == setting.value)
            return 1.0f;
        while (*end == ' ' || *end == '\t')
            ++end;
        return *end ? 1.0f : console::bounded(value, minimum, maximum, 1.0f);
    }

    void ReadSettings()
    {
        vehicleShake = console::ps2settings::boolean(settings[19], false);
        long value{};
        shakeSpeed = console::ps2settings::integer(settings[20], value) && value >= 30 && value <= 250 ? int(value) : 117;
        shakeStrength = console::ps2settings::integer(settings[21], value) && value >= 10 && value <= 300 ? int(value) : 100;
        textOutline = console::ps2settings::integer(settings[22], value) && value >= 0 && value <= 2 ? int(value) : 0;
        hudScale = ReadMultiplier(settings[0], 0.5f, 1.5f);
        hudAspect = console::parse_hud_aspect(settings[1].value);
        forcedAspect = console::parse_forced_aspect(settings[2].value);
        fovFactor = ReadMultiplier(settings[3], 0.5f, 2.0f);
        sa::controls::modern = console::ps2settings::boolean(settings[6], true);
        sa::controls::keyboard = console::ps2settings::boolean(settings[7], false);
        sa::controls::sensitivity = ReadMultiplier(settings[8], 0.05f, 10.0f);
        sa::controls::invert = console::ps2settings::boolean(settings[9], false);
        sa::controls::holdVehicle = console::ps2settings::boolean(settings[12], false);
        subtitlesScale = ReadMultiplier(settings[13], 0.5f, 2.0f);
        long icons{};
        sa::icons::family = console::ps2settings::integer(settings[14], icons) && icons >= 0 && icons <= 3 ? int(icons) : 0;
        sa::controls::stickSpeed = ReadMultiplier(settings[15], 0.25f, 4.0f);
        sa::controls::stickInvert = console::ps2settings::boolean(settings[16], false);
        sa::radio::enabled = console::ps2settings::boolean(settings[17], false);
        if (!sa::radio::enabled)
            sa::radio::station = -1;
        long sides{};
        borderSides = console::ps2settings::integer(settings[11], sides) && sides >= 0 && sides <= 3 ? int(sides) : 3;
        if (loaded)
            ApplyFrameRate();
    }

    pcsx2::GameFunction<uintptr_t(uintptr_t)> beginCamera;
    pcsx2::GameCallback<uintptr_t(uintptr_t)> beginHook;

    uintptr_t BeginView(uintptr_t camera)
    {
#ifdef WFP_CONSOLE_DEBUG
        if (sa::debug::ApplyView(camera))
            return beginCamera(camera);
#endif
        if (!vehicleShake || camera != *reinterpret_cast<const uintptr_t*>(0x66CA7C) ||
            *reinterpret_cast<const uint8_t*>(0x6FF0CD) || *reinterpret_cast<const uint8_t*>(0x700508))
            return beginCamera(camera);
        const auto active = *reinterpret_cast<const uint8_t*>(0x6FF0E9);
        if (*reinterpret_cast<const int16_t*>(0x6FF210 + 568 * active) != 18)
            return beginCamera(camera);

        const auto player = *reinterpret_cast<const uintptr_t*>(0x70A160);
        if (!player || !(*reinterpret_cast<const uint8_t*>(player + 0x4A5) & 1))
            return beginCamera(camera);
        const auto vehicle = *reinterpret_cast<const uintptr_t*>(player + 0x5CC);
        const auto table = vehicle ? *reinterpret_cast<const uintptr_t*>(vehicle) : 0;
        // Only automobiles, monster trucks and quads use this effect.
        // The object's pointer includes the two words before method zero.
        if (table != 0x65BDE0 && table != 0x65D440 && table != 0x65DB70)
            return beginCamera(camera);
        const auto* velocity = reinterpret_cast<const float*>(vehicle + 0x44);
        const float speed = std::sqrt(velocity[0] * velocity[0] + velocity[1] * velocity[1] + velocity[2] * velocity[2]);
        const float ramp = console::bounded((speed - shakeSpeed / 180.0f) / 0.35f, 0.0f, 1.0f, 0.0f);
        if (ramp == 0.0f)
            return beginCamera(camera);

        // Sample at 30 Hz without consuming the game's random sequence.
        // Leave the camera target and the input history unchanged.
        uint32_t noise = *reinterpret_cast<const uint32_t*>(0x66C194) / 33 + 1;
        noise = (noise ^ (noise >> 16)) * 0x7FEB352Du;
        noise ^= noise >> 15;
        const auto frame = *reinterpret_cast<const uintptr_t*>(camera + 4);
        auto* local = reinterpret_cast<float*>(frame + 0x40);
        auto* world = reinterpret_cast<float*>(frame + 0x80);
        float previous[6];
        for (int i = 0; i < 3; ++i)
        {
            previous[i] = local[i];
            previous[i + 3] = world[i];
            const float offset = (float(noise & 15) - 7.5f) * ramp * shakeStrength / 20000.0f;
            noise >>= 4;
            local[i] += offset;
            world[i] += offset;
        }
        const auto result = beginCamera(camera);
        for (int i = 0; i < 3; ++i)
        {
            local[i] = previous[i];
            world[i] = previous[i + 3];
        }
        return result;
    }

    float DisplayAspect()
    {
        return forcedAspect > 0.0f ? forcedAspect : console::ps2Aspect(PCSX2Data);
    }

    float CalculateAspect()
    {
        const float aspect = DisplayAspect();
        *reinterpret_cast<float*>(0x66B96C) = aspect;
        return aspect;
    }

    struct alignas(16) Vertex
    {
        float x, y;
        float attributes[14];
    };
    static_assert(sizeof(Vertex) == 64);

    using Primitive = int(int, Vertex*, int);
    pcsx2::GameCallback<Primitive> primitiveCallback;
    pcsx2::GameCallback<void()> hudCallback, menuCallback, fadeCallback;
    pcsx2::GameFunction<void()> renderHud, renderMenus, renderAfterFade;
    pcsx2::GameCallback<void()> radarCallback;
    pcsx2::GameFunction<void()> renderRadar;
    Primitive* drawPrimitive{};
    bool frontend{};
    bool artwork{};
    pcsx2::GameCallback<sa::icons::Draw> artworkCallback;

    void DrawArtwork(void* sprite, const console::Rect* rect, const uint32_t* color)
    {
        artwork = true;
        sa::icons::draw(sprite, rect, color);
        artwork = false;
    }
    bool radar{};
    bool reticle{};
    bool clipRing{};
    pcsx2::GameFunction<void()> renderReticle;
    pcsx2::GameCallback<void()> reticleCallback;

    float ScopeScale()
    {
        return (640.0f / 448.0f) / DisplayAspect();
    }

    void DrawReticle()
    {
        const auto active = *reinterpret_cast<const uint8_t*>(0x6FF0E9);
        const auto mode = *reinterpret_cast<const int16_t*>(0x6FF210 + 568 * active);
        reticle = mode == 7 || mode == 8;
        renderReticle();
        reticle = false;
    }

    void DrawRadar()
    {
        // LOWR switches to a fixed camera for the wager. The panel covers
        // the radar until the contest hides it. Keep navigation on approach.
        if (lowrider)
        {
            const auto camera = *reinterpret_cast<const uint8_t*>(0x6FF0E9);
            if (camera < 3 && *reinterpret_cast<const int16_t*>(0x6FF210 + 568 * camera) == 15)
                return;
        }
        radar = true;
        renderRadar();
        radar = false;
    }
    constexpr uintptr_t flushCalls[] = { 0x2A682C, 0x2A6BA4 };
    pcsx2::GameCallback<void()> fontCallback;
    pcsx2::GameFunction<void()> flushFonts;
    using FontScale = void(float, float);
    pcsx2::GameFunction<FontScale> setScale, setLanguageScale;
    pcsx2::GameCallback<FontScale> subtitleCallback, languageCallback;

    bool IsCall(uintptr_t address, uintptr_t target)
    {
        return *reinterpret_cast<const uint32_t*>(address) == (0x0C000000u | (target >> 2));
    }

    pcsx2::GameFunction<void(float)> speedEffect;
    pcsx2::GameCallback<void(float)> speedCallback;
    pcsx2::GameFunction<uint32_t()> randomNumber;
    pcsx2::GameCallback<uint32_t()> lightningHook;

    uint32_t LightningRoll()
    {
        // The storm runs one probability test per update, either starting
        // a burst or ending one. The intra-burst flicker has its own timer.
        static float credit{};
        static uint32_t startTime{}, firstFrame{};
        static bool tracking{};
        if (*reinterpret_cast<const uint8_t*>(0x66804C) != 1)
        {
            credit = 0.0f;
            tracking = false;
            return randomNumber();
        }
        credit += objectStep;
        if (credit < 1.0f)
            return 0xFFFF;
        credit -= 1.0f;
        const auto roll = randomNumber();
        const auto now = *reinterpret_cast<const uint32_t*>(0x66C194);
        const auto frame = *reinterpret_cast<const uint32_t*>(0x66C1B8);
        auto& start = *reinterpret_cast<uint32_t*>(0x66C510);
        if (!*reinterpret_cast<const uint8_t*>(0x66C508))
        {
            if ((roll & 0xFFFF) < 200)
            {
                tracking = true;
                firstFrame = frame;
                startTime = now;
            }
        }
        else if (tracking && (roll & 0xFF) < 24)
        {
            // Thunder delay is derived from the burst length in 30 Hz frames.
            if (start == firstFrame)
                start = frame - ((now - startTime) * 30 + 500) / 1000;
            tracking = false;
        }
        return roll;
    }

    void DrawSpeedEffect(float speed)
    {
        if (!console::ps2settings::boolean(settings[18], true))
            speedEffect(speed);
    }

    pcsx2::GameCallback<void(int)> shadowHook;

    void SetFontShadow(int size)
    {
        // SetDropShadowPosition and SetEdge are mutually exclusive. Clear
        // both edge fields on a reset so the next string inherits no outline.
        const auto edge = uint8_t(uint8_t(size) ? textOutline : 0);
        *reinterpret_cast<uint8_t*>(0x7C2ED6) = edge ? 0 : uint8_t(size);
        *reinterpret_cast<uint8_t*>(0x7C2EDB) = edge;
        *reinterpret_cast<uint8_t*>(0x7C2EDC) = edge;
    }

    SafetyMipsMid boatBrake, planing;

    void PlaningLift(SafetyMipsContext& registers)
    {
        // Buoyancy already supplies an impulse for this frame. The extra
        // step in speed² * AqPlaneForce * buoyancy.z * step / 2 would
        // halve lift at 60 Hz. Keep the separate impulse limit per step.
        if (objectStep > 0.0f && objectStep < 1.0f)
            registers.f6 = float(registers.f6) / objectStep;
    }

    void SmoothBoatBrake(SafetyMipsContext& registers)
    {
        // The first sample has to cross the original pressure threshold.
        // Below 0.05 the game clears the state instead of accumulating it.
        // The first sample therefore spends a full tick. Hold that
        // pressure for the rest of the tick before applying the decay.
        static uintptr_t boat{};
        static uint32_t firstFrame{};
        static float hold{};
        const auto frame = *reinterpret_cast<const uint32_t*>(0x66C1B8);
        if (objectStep >= 1.0f || float(registers.f3) <= 0.0f)
        {
            boat = registers.s1;
            firstFrame = frame;
            hold = 1.0f - objectStep;
            return;
        }
        float elapsed = objectStep;
        if (boat == registers.s1 && firstFrame + 1 == frame && float(registers.f2) > 0.0f)
            elapsed = std::max(0.0f, elapsed - hold);
        registers.f0 = 1.0f - std::pow(0.9f, elapsed);
    }

    using SwimmingResistance = void(uintptr_t, uintptr_t);
    pcsx2::GameFunction<SwimmingResistance> swim;
    pcsx2::GameCallback<SwimmingResistance> swimCallback;

    void Swim(uintptr_t task, uintptr_t ped)
    {
        if (objectStep <= 0.0f || objectStep >= 1.0f)
            return swim(task, ped);

        // Animation supplies displacement over this frame. Swimming
        // treats it as a target speed, then applies time-based drag.
        // Convert only those two inputs to the original 30 Hz units.
        auto* shift = reinterpret_cast<float*>(ped + 0x510);
        const float x = shift[0], y = shift[1];
        shift[0] = x / objectStep;
        shift[1] = y / objectStep;
        swim(task, ped);
        shift[0] = x;
        shift[1] = y;
    }

    void InstallGameplayFixes()
    {
        if (*reinterpret_cast<const uint32_t*>(0x171E30) == 0xC7860940 &&
            *reinterpret_cast<const uint32_t*>(0x171E54) == 0x3C023F00 &&
            IsCall(0x171F14, 0x24C5E0))
            planing = safetymips::create_mid<&PlaningLift>(0x171E54);

        const auto* brake = reinterpret_cast<const uint32_t*>(0x1602E0);
        if (brake[0] == 0x3C023DCC && brake[1] == 0x3442CCCD && brake[5] == 0 &&
            brake[6] == 0x46020002 && brake[7] == 0x46001880)
            boatBrake = safetymips::create_mid<&SmoothBoatBrake>(0x1602F4);

        if (IsCall(0x46827C, 0x469DD0) && !swim.bind(0x469DD0) && !swimCallback.bind(Swim))
            injector::MakeCALL(0x46827C, swimCallback.address());

        if (*reinterpret_cast<const uint32_t*>(0x2A8CA0) == 0x3C01007C &&
            *reinterpret_cast<const uint32_t*>(0x2A8CA4) == 0xA0242ED6 &&
            *reinterpret_cast<const uint32_t*>(0x2A8CB8) == 0xA0202EDC &&
            !shadowHook.bind(SetFontShadow))
        {
            // MakeJMP also clears the delay slot.
            injector::MakeJMP(0x2A8CA0, shadowHook.address());
        }

        // DrawCrossHairs runs inside CHud::Draw, before either weapon icon.
        // Keep depth writes off for the remaining 2D draws. The original
        // exit enables them even though the icon resets them after drawing.
        if (*reinterpret_cast<const uint32_t*>(0x2AB3C0) == 0x24040008 &&
            *reinterpret_cast<const uint32_t*>(0x2AB3C4) == 0x0040F809 &&
            *reinterpret_cast<const uint32_t*>(0x2AB3C8) == 0x24050001)
            injector::WriteMemory<uint32_t>(0x2AB3C8, 0x24050000);

        if (IsCall(0x2BC808, 0x550948) && IsCall(0x2BC8C0, 0x550948) &&
            !randomNumber.bind(0x550948) && !lightningHook.bind(LightningRoll))
        {
            injector::MakeCALL(0x2BC808, lightningHook.address());
            injector::MakeCALL(0x2BC8C0, lightningHook.address());
        }
        // Only the two speed-dependent draws. Leave heat haze, grading,
        // goggles and the other passes in the original effects renderer.
        if (IsCall(0x515EAC, 0x519850) && IsCall(0x515EC0, 0x519850) &&
            !speedEffect.bind(0x519850) && !speedCallback.bind(DrawSpeedEffect))
        {
            injector::MakeCALL(0x515EAC, speedCallback.address());
            injector::MakeCALL(0x515EC0, speedCallback.address());
        }

        if (IsCall(0x581618, 0x565950) && IsCall(0x330AB8, 0x581640) &&
            *reinterpret_cast<const uint32_t*>(0x5662E4) == 0x822300E1 &&
            *reinterpret_cast<const uint32_t*>(0x5662E8) == 0x2402FFFF)
            sa::radio::Install();

        // The only load of the transmission smoothing coefficient is at
        // 166CCC, immediately before the old and new acceleration are mixed.
        if (*reinterpret_cast<const uint32_t*>(0x166C34) == 0xC4800054 &&
            *reinterpret_cast<const uint32_t*>(0x166C38) == 0x44820800 &&
            *reinterpret_cast<const uint32_t*>(0x166C40) == 0x46002002 &&
            *reinterpret_cast<const uint32_t*>(0x166C44) == 0x46000801 &&
            *reinterpret_cast<const uint32_t*>(0x166CCC) == 0xC7839CD4 &&
            *reinterpret_cast<const uint32_t*>(0x166CDC) == 0x46030841)
        {
            transmission = safetymips::create_mid<&ScaleInertia>(0x166C34);
            if (transmission)
                transmissionBlend = reinterpret_cast<float*>(0x665544);
        }
        if (!transmissionBlend)
            std::snprintf(OSDText[8], OSDStringSize, "SA transmission patch failed (%u)", unsigned(transmission.error()));

        if (*reinterpret_cast<const uint32_t*>(0x4C7068) == 0x3C024108 &&
            *reinterpret_cast<const uint32_t*>(0x4C7094) == 0x3C010089 &&
            *reinterpret_cast<const uint32_t*>(0x4C7098) == 0x9022E2BC &&
            IsCall(0x4C70D4, 0x24C5E0))
            jumpLaunch = safetymips::create_mid<&AdjustJump>(0x4C7094);

        if (*reinterpret_cast<const uint32_t*>(0x1F9F1C) == 0x3C10006F &&
            *reinterpret_cast<const uint32_t*>(0x1F9F20) == 0x0000902D)
            scriptClock = safetymips::create_mid<&ScriptMilliseconds>(0x1F9F1C);

        if (IsCall(0x3113C0, 0x1F7830) && IsCall(0x311C38, 0x1F7830) &&
            !collect.bind(0x1F7830) && !motionHook.bind(CollectMotion))
        {
            injector::MakeCALL(0x3113C0, motionHook.address());
            injector::MakeCALL(0x311C38, motionHook.address());
        }

        // Only the angular branch of ApplyAirResistance uses a fixed 0.99.
        // Load the current value in f1 and keep the original scratch register.
        const auto* spin = reinterpret_cast<const uint32_t*>(0x24DEAC);
        if (spin[0] == 0x3C033F7D && spin[1] == 0x346370A4 && spin[2] == 0x44830800)
        {
            const auto address = reinterpret_cast<uintptr_t>(&spinDamping);
            injector::WriteMemory<uint32_t>(0x24DEAC, 0x3C030000 | ((address + 0x8000) >> 16));
            injector::WriteMemory<uint32_t>(0x24DEB0, 0xC4610000 | (address & 0xFFFF));
            injector::MakeNOP(0x24DEB4);
        }
    }

    void InstallSubtitles()
    {
        // Set the scale before the game measures and wraps each line.
        if (!IsCall(0x2AEFB8, 0x2A8910) || !IsCall(0x2AEFFC, 0x2A8930) || !IsCall(0x2AF0A8, 0x2A8930) ||
            setLanguageScale.bind(0x2A8930) ||
            subtitleCallback.bind([](float w, float h) { setScale(w * subtitlesScale, h * subtitlesScale); }) ||
            languageCallback.bind([](float w, float h) { setLanguageScale(w * subtitlesScale, h * subtitlesScale); }))
        {
            std::snprintf(OSDText[5], OSDStringSize, "SA subtitles patch failed");
            return;
        }
        injector::MakeCALL(0x2AEFB8, subtitleCallback.address());
        injector::MakeCALL(0x2AEFFC, languageCallback.address());
        injector::MakeCALL(0x2AF0A8, languageCallback.address());
    }

    struct FontLine
    {
        uint32_t flags;
        float x, y, width, height;
        uint8_t style[23];
        uint8_t centred;
        uint8_t font[4];
    };
    static_assert(sizeof(FontLine) == 48);

    using ScriptPanel = void(int, int);
    pcsx2::GameFunction<ScriptPanel> drawPanel, drawGrid;
    pcsx2::GameCallback<ScriptPanel> panelCallback, gridCallback;
    pcsx2::GameFunction<void()> drawTimers;
    pcsx2::GameCallback<void()> timerCallback;
    bool drawingPanel{};
    float panelX{}, panelY{};

    void DrawFonts()
    {
        // The font renderer consumes aligned records followed by zero-terminated text.
        const auto end = *reinterpret_cast<const uintptr_t*>(0x66C378);
        const bool menu = *reinterpret_cast<const uint8_t*>(0x700508) != 0;
        const bool modern = sa::controls::modern && !sa::controls::dancing &&
            !(sa::controls::keyboard && sa::controls::usingKeys) &&
            !menu && !*reinterpret_cast<const uint8_t*>(0x6FF0CD);
        const bool centred = menu || arcade;
        const bool diagram = menu && sa::controls::controllerDiagram &&
            sa::controls::vehicleDiagram && sa::controls::modern;
        for (uintptr_t cursor = 0x7C3100; cursor + sizeof(FontLine) < end;)
        {
            auto& line = *reinterpret_cast<FontLine*>(cursor);
            // Ammo is centred under the weapon, not on the screen. Long
            // centred titles can begin at the left edge, never at the right.
            const float x = centred ? 320.0f : line.x > 448.0f ? 640.0f :
                !line.centred && line.x < 130.0f ? 0.0f : 320.0f;
            const float y = centred ? 224.0f : line.y < 150.0f ? 0.0f : line.y > 298.0f ? 448.0f : 224.0f;
            const auto transform = console::gta::Hud(640.0f, DisplayAspect(), hudAspect, centred ? 1.0f : hudScale,
                drawingPanel ? panelX : x, drawingPanel ? panelY : y);
            line.x = transform.x(line.x);
            line.y = transform.y(line.y);
            line.width *= transform.scaleX;
            line.height *= transform.scaleY;
            cursor += sizeof(FontLine);
            while (cursor < end && *reinterpret_cast<const char*>(cursor))
            {
                auto* text = reinterpret_cast<char*>(cursor);
                if ((modern || diagram) && cursor + 2 < end && text[0] == '~' && text[1] && text[2] == '~')
                {
                    if (modern)
                        text[1] = sa::controls::ModernPrompt(text[1], sa::controls::drivingNow);
                    else if (text[1] == 'C')
                        text[1] = 'u'; // R3 glyph embedded in the sub-mission and landing gear labels
                    cursor += 3;
                }
                else
                    ++cursor;
            }
            cursor = (cursor + 4) & ~uintptr_t(3);
        }
        const auto scale = console::gta::Hud(640.0f, DisplayAspect(), hudAspect, 1.0f, 320.0f, 224.0f);
        sa::icons::widthScale = scale.scaleX / scale.scaleY;
        flushFonts();
    }

    void DrawPanel(pcsx2::GameFunction<ScriptPanel>& render, int id, int bright)
    {
        const unsigned index = id & 0xFF;
        const auto panel = index < 2 ? reinterpret_cast<const uintptr_t*>(0x66CFC8)[index] : 0;
        if (!panel || *reinterpret_cast<const uint8_t*>(0x700508))
            return render(id, bright);

        // The shop price column and the item names straddle the normal
        // HUD thresholds. Keep the whole panel on its original anchor.
        DrawFonts();
        const auto position = reinterpret_cast<const float*>(panel + 0x40C);
        panelX = position[0] < 160.0f ? 0.0f : position[0] > 480.0f ? 640.0f : 320.0f;
        panelY = position[1] < 150.0f ? 0.0f : position[1] > 298.0f ? 448.0f : 224.0f;
        drawingPanel = true;
        render(id, bright);
        DrawFonts();
        drawingPanel = false;
    }

    void DrawTimers()
    {
        // Both GXT labels end at x=518. Their left edges depend on the
        // string and can straddle the HUD threshold even within a shadow.
        if (*reinterpret_cast<const uintptr_t*>(0x66C378) > 0x7C3100)
            DrawFonts();
        panelX = 640.0f;
        panelY = 0.0f;
        drawingPanel = true;
        drawTimers();
        if (*reinterpret_cast<const uintptr_t*>(0x66C378) > 0x7C3100)
            DrawFonts();
        drawingPanel = false;
    }

    void InstallPanels()
    {
        if (IsCall(0x2B01E8, 0x2ADA70) && !drawTimers.bind(0x2ADA70) && !timerCallback.bind(DrawTimers))
            injector::MakeCALL(0x2B01E8, timerCallback.address());
        else
            std::snprintf(OSDText[9], OSDStringSize, "SA timer patch failed");

        if (IsCall(0x52D4D0, 0x52D500) && IsCall(0x52D4E0, 0x52E920) &&
            !drawPanel.bind(0x52D500) && !drawGrid.bind(0x52E920) &&
            !panelCallback.bind([](int id, int bright) { DrawPanel(drawPanel, id, bright); }) &&
            !gridCallback.bind([](int id, int bright) { DrawPanel(drawGrid, id, bright); }))
        {
            injector::MakeCALL(0x52D4D0, panelCallback.address());
            injector::MakeCALL(0x52D4E0, gridCallback.address());
        }
        else
            std::snprintf(OSDText[9], OSDStringSize, "SA script menu patch failed");
    }

    int DrawRing(const Vertex* vertices)
    {
        // The four mirrored siteM16 sprites also carry part of the dot
        // in their common corner. Clip just that corner of the triangle
        // fan. The arc, tick marks and original texture remain unchanged.
        Vertex fan[] = { vertices[0], vertices[1], vertices[2], vertices[2], vertices[3] };
        const auto trim = [](Vertex& corner, const Vertex& towards)
        {
            corner.x += (towards.x - corner.x) * 0.2f;
            corner.y += (towards.y - corner.y) * 0.2f;
            for (int i = 2; i <= 3; ++i)
                corner.attributes[i] += (towards.attributes[i] - corner.attributes[i]) * 0.2f;
        };
        trim(fan[2], fan[1]);
        trim(fan[3], fan[4]);
        return drawPrimitive(5, fan, 5);
    }

    int DrawPrimitive(int type, Vertex* vertices, int count)
    {
        if (drawingBorders || sa::icons::drawing || count < 1)
            return drawPrimitive(type, vertices, count);

        float left = vertices[0].x, right = left;
        float top = vertices[0].y, bottom = top;
        for (int i = 1; i < count; ++i)
        {
            const auto& v = vertices[i];
            if (v.x < left) left = v.x;
            if (v.x > right) right = v.x;
            if (v.y < top) top = v.y;
            if (v.y > bottom) bottom = v.y;
        }

        // Full-width fades and the camera's cinematic bars cover the viewport.
        if (left <= 0.0f && right >= 640.0f && (!arcade || frontend))
            return drawPrimitive(type, vertices, count);

        const float cx = (left + right) * 0.5f;
        const float cy = (top + bottom) * 0.5f;
        const float x = frontend ? 320.0f : cx < 192.0f ? 0.0f : cx > 448.0f ? 640.0f : 320.0f;
        const float y = frontend ? 224.0f : cy < 150.0f ? 0.0f : cy > 298.0f ? 448.0f : 224.0f;
        auto transform = console::gta::Hud(640.0f, DisplayAspect(), hudAspect, frontend ? 1.0f : hudScale,
            drawingPanel ? panelX : x, drawingPanel ? panelY : y);
        // The cabinet draws its background in tiles. Keep those, the
        // moving sprites and the score in one coordinate system.
        if (arcade && !frontend)
            transform = console::gta::Hud(640.0f, DisplayAspect(), 0.0f, 1.0f, 320.0f, 224.0f);
        if (artwork)
            transform.offsetX = 640.0f * (1.0f - transform.scaleX);
        if (reticle)
        {
            transform.scaleX = ScopeScale();
            transform.offsetX = 320.0f * (1.0f - transform.scaleX);
            transform.scaleY = 1.0f;
            transform.offsetY = 0.0f;
        }
        if (radar)
        {
            // The four disc quadrants span (36,340) to (138,424) on the 640x448 canvas.
            constexpr float correction = (84.0f / 448.0f) / (102.0f / 640.0f * (4.0f / 3.0f));
            transform = console::gta::Hud(640.0f, DisplayAspect(), hudAspect, hudScale, 0.0f, 448.0f);
            transform.offsetX += 36.0f * transform.scaleX * (1.0f - correction);
            transform.scaleX *= correction;
        }
        for (int i = 0; i < count; ++i)
        {
            auto& v = vertices[i];
            v.x = transform.x(v.x);
            v.y = transform.y(v.y);
        }
        const int result = clipRing && type == 5 && count == 4 ? DrawRing(vertices) : drawPrimitive(type, vertices, count);
        for (int i = 0; i < count; ++i)
        {
            auto& v = vertices[i];
            v.x = (v.x - transform.offsetX) / transform.scaleX;
            v.y = (v.y - transform.offsetY) / transform.scaleY;
        }
        return result;
    }

    void MaskOutside(const console::Rect& image, float sideBottom = 448.0f);

    pcsx2::GameFunction<void(const console::Rect*, const uint32_t*)> fillRect;
    pcsx2::GameCallback<void(const console::Rect*, const uint32_t*)> mapMask;
    pcsx2::GameCallback<float()> mapSide, mapTop;
    bool mapBoundsInstalled{};

    bool FullscreenMap()
    {
        return mapBoundsInstalled && *reinterpret_cast<const uint8_t*>(0x700524) &&
            console::ps2settings::boolean(settings[24], true);
    }

    float MapSideInset()
    {
        if (!FullscreenMap())
            return 60.0f;

        // PrintMap works in unscaled menu coordinates. Expand its tile
        // selection and frame together, leaving the pan origin at 320.
        const auto transform = console::gta::Hud(640.0f, DisplayAspect(), 0.0f, 1.0f, 320.0f, 224.0f);
        return std::floor(320.0f - 320.0f / transform.scaleX);
    }

    void DrawMapSideMask(const console::Rect* rect, const uint32_t* color)
    {
        // The native side strips run from 0 to the inset and from
        // 640 - inset to 640. A negative inset reverses both strips.
        if (!FullscreenMap())
            fillRect(rect, color);
    }

    void InstallMapBounds()
    {
        if (IsCall(0x238B20, 0x23B3E0) && IsCall(0x238B38, 0x23B3E0) &&
            IsCall(0x2392F8, 0x2B21A0) && IsCall(0x23933C, 0x2B21A0) &&
            IsCall(0x238AE4, 0x23B3F0) && !mapSide.bind(MapSideInset) && !mapMask.bind(DrawMapSideMask) &&
            !mapTop.bind([]() { return FullscreenMap() ? 0.0f : 60.0f; }))
        {
            // Keep the bottom inset for the two lines of pad instructions.
            injector::MakeCALL(0x238AE4, mapTop.address());
            injector::MakeCALL(0x238B20, mapSide.address());
            injector::MakeCALL(0x238B38, mapSide.address());
            injector::MakeCALL(0x2392F8, mapMask.address());
            injector::MakeCALL(0x23933C, mapMask.address());
            mapBoundsInstalled = true;
        }
        else
            std::snprintf(OSDText[9], OSDStringSize, "SA map bounds patch failed");
    }

    void DrawLayer(pcsx2::GameFunction<void()>& render, bool menu)
    {
        // Only intercept the game's 2D passes. Post-processing shares this driver.
        auto& primitive = *reinterpret_cast<Primitive**>(0x825B60);
        drawPrimitive = primitive;
        frontend = menu;
        sa::controls::controllerDiagram = false;
        primitive = reinterpret_cast<Primitive*>(primitiveCallback.address());
        render();
        if (menu && sa::controls::controllerDiagram)
            sa::icons::DrawDiagram();
        primitive = drawPrimitive;
        if (arcade && !menu && !*reinterpret_cast<const uint8_t*>(0x700508))
        {
            const auto transform = console::gta::Hud(640.0f, DisplayAspect(), 0.0f, 1.0f, 320.0f, 224.0f);
            MaskOutside(transform.rect({ 0.0f, 448.0f, 640.0f, 0.0f }));
        }
        // The interactive map clears the entire raster to sea blue.
        // Cover the overscan after the map and its cursor have rendered.
        if (menu && *reinterpret_cast<const uint8_t*>(0x700508) &&
            *reinterpret_cast<const uint8_t*>(0x700611) == 5 && !FullscreenMap())
        {
            const auto transform = console::gta::Hud(640.0f, DisplayAspect(), 0.0f, 1.0f, 320.0f, 224.0f);
            // The sea ends at row 390. The control legend below it can
            // extend past the map's right edge on ultrawide displays.
            MaskOutside(transform.rect({ 0.0f, 448.0f, 640.0f, 0.0f }), transform.y(390.0f));
        }
    }

    volatile float sectorPriority = 0.36f;
    volatile float buildingAngle = 0.7f;
    volatile float skyHalfWidth = 1.4f;

    void InstallSkyWidth()
    {
        // Each of the five sky bands builds 1.4 in v0. Replace only
        // lui/ori, preserving the interleaved stores and each mtc1.
        struct WidthLoad
        {
            uintptr_t upper, lower;
        };
        constexpr WidthLoad loads[] = {
            { 0x2EE210, 0x2EE218 }, { 0x2EE4E0, 0x2EE4E8 }, { 0x2EE78C, 0x2EE794 },
            { 0x2EEAB4, 0x2EEAB8 }, { 0x2EEE0C, 0x2EEE14 }
        };
        for (const auto& load : loads)
        {
            if (*reinterpret_cast<const uint32_t*>(load.upper) != 0x3C023FB3 ||
                *reinterpret_cast<const uint32_t*>(load.lower) != 0x34423333)
            {
                std::snprintf(OSDText[9], OSDStringSize, "SA sky width patch failed");
                return;
            }
        }
        const auto address = reinterpret_cast<uintptr_t>(&skyHalfWidth);
        for (const auto& load : loads)
        {
            injector::WriteMemory<uint32_t>(load.upper, 0x3C020000 | ((address + 0x8000) >> 16));
            injector::WriteMemory<uint32_t>(load.lower, 0x8C420000 | (address & 0xFFFF));
        }
    }

    struct alignas(16) SpriteProjection
    {
        float horizontalFov, verticalFov, width;
    };
    volatile SpriteProjection spriteProjection{ 70.0f, 70.0f, 640.0f };

    void InstallSpriteProjection()
    {
        // CalcScreenCoors uses 640 and 448 both to locate a point and to
        // size its sprite. Leave the projected position alone. The size
        // calculations each divide by FOV, so give each its own divisor.
        const auto* code = reinterpret_cast<const uint32_t*>(0x11D1D0);
        const auto* clouds = reinterpret_cast<const uint32_t*>(0x2EC384);
        if (code[0] != 0xE6630000 || code[1] != 0xE6410000 || code[2] != 0xC7819A90 ||
            code[3] != 0xC6600000 || code[7] != 0xC7819A90 || clouds[0] != 0x3C034420 ||
            clouds[4] != 0x44830800 || clouds[10] != 0xC7839A90)
        {
            std::snprintf(OSDText[9], OSDStringSize, "SA sprite projection patch failed");
            return;
        }
        const auto base = reinterpret_cast<uintptr_t>(&spriteProjection);
        const uint32_t high = 0x3C030000 | ((base + 0x8000) >> 16);
        injector::WriteMemory<uint32_t>(0x11D1D0, high);
        injector::WriteMemory<uint32_t>(0x11D1D8, 0xC4610000 | (base & 0xFFFF));
        injector::WriteMemory<uint32_t>(0x11D1DC, 0x46001806); // mov.s f0, f3
        injector::WriteMemory<uint32_t>(0x11D1EC, 0xC4610000 | ((base + 4) & 0xFFFF));
        // The cloud pass also builds sprite dimensions for the sky directly.
        injector::WriteMemory<uint32_t>(0x2EC384, high);
        injector::WriteMemory<uint32_t>(0x2EC394, 0xC4610000 | ((base + 8) & 0xFFFF));
        injector::WriteMemory<uint32_t>(0x2EC3AC, 0xC4630000 | ((base + 4) & 0xFFFF));
    }

    // Replace lui/ori/mtc1 with a load from the module. All three sites
    // use v1 as a scratch register and leave the result in f0.
    bool MatchesFloat(uintptr_t site, uint32_t bits)
    {
        const auto* code = reinterpret_cast<const uint32_t*>(site);
        return code[0] == (0x3C030000 | (bits >> 16)) &&
            code[1] == (0x34630000 | (bits & 0xFFFF)) && code[2] == 0x44830000;
    }

    void LoadFloat(uintptr_t site, volatile float* value)
    {
        const auto address = reinterpret_cast<uintptr_t>(value);
        injector::WriteMemory<uint32_t>(site, 0x3C030000 | ((address + 0x8000) >> 16));
        injector::WriteMemory<uint32_t>(site + 4, 0xC4600000 | (address & 0xFFFF));
        injector::MakeNOP(site + 8);
    }

    void InstallStreamingAngles()
    {
        // ScanWorld already uses the RenderWare view window. The sector
        // callbacks use separate angular tests after the five-point scan.
        if (!MatchesFloat(0x272740, 0x3EB851EC) || !MatchesFloat(0x272CE8, 0x3F333333))
        {
            std::snprintf(OSDText[9], OSDStringSize, "SA streaming angle patch failed");
            return;
        }
        LoadFloat(0x272740, &sectorPriority);
        LoadFloat(0x272CE8, &buildingAngle);
    }

    void SetCameraFOV(float degrees)
    {
        if (liveSettings.update(*reinterpret_cast<const uint32_t*>(0x66C194)))
            ReadSettings();

        // CameraSize divides the horizontal view window by the aspect.
        // Adjust the angle before the camera builds its frustum.
        const bool cinematic = *reinterpret_cast<const uint8_t*>(0x6FF0CD) != 0;
        const float original = cinematic ? cinematicFrame.aspect : 4.0f / 3.0f;
        const float viewport = CalculateAspect();
        const float aspect = cinematic ? cinematicFrame.fovAspect(viewport) :
            (viewport < original ? original : viewport);
        constexpr float halfRadians = 3.14159265f / 360.0f;
        const float nativeDegrees = degrees;
        if (aspect != original)
            degrees = std::atan(std::tan(degrees * halfRadians) * (aspect / original)) / halfRadians;
        const float framedDegrees = degrees;
        if (!cinematic && fovFactor != 1.0f)
        {
            const auto active = *reinterpret_cast<const uint8_t*>(0x6FF0E9);
            const auto mode = *reinterpret_cast<const int16_t*>(0x6FF210 + 568 * active);
            if (mode == 4 || mode == 18 || mode == 48 || mode == 50 || mode == 54)
                degrees = console::bounded(degrees * fovFactor, 1.0f, 150.0f, degrees);
        }
#ifdef WFP_CONSOLE_DEBUG
        degrees = emu_debug::lens(degrees);
#endif
        // Keep the native margins on either side of the added field of
        // view. Never reduce streaming coverage when aiming or zooming.
        const float extra = degrees > nativeDegrees ? (degrees - nativeDegrees) * halfRadians : 0.0f;
        sectorPriority = 0.36f + extra;
        buildingAngle = 0.7f + extra;
        const float ratio = viewport / (4.0f / 3.0f);
        skyHalfWidth = std::max(1.4f * std::max(1.0f, ratio), std::tan(degrees * halfRadians));
        const float spriteFov = framedDegrees > 0.0f ? nativeDegrees * (degrees / framedDegrees) : 70.0f;
        spriteProjection.horizontalFov = ratio > 1.0f ? spriteFov * ratio : spriteFov;
        spriteProjection.verticalFov = ratio < 1.0f ? spriteFov / ratio : spriteFov;
        spriteProjection.width = 640.0f / ratio;
        *reinterpret_cast<float*>(0x665300) = degrees;
    }

    void Rejected(pcsx2_hook_status status)
    {
        std::snprintf(OSDText[0], OSDStringSize, "SA patch failed (%u) at %08X",
            unsigned(status), unsigned(injector::FirstFailure().address));
    }

    using Splash = void(void*, const console::Rect*, const uint32_t*);
    using ProgressBar = void(float, float, float, int, int, int, int, int, const uint32_t*, const uint32_t*);
    pcsx2::GameFunction<ProgressBar> drawBar;
    pcsx2::GameCallback<ProgressBar> barCallback;
    pcsx2::GameFunction<Splash> drawSplash;
    pcsx2::GameFunction<Splash> drawQuarter;
    pcsx2::GameCallback<Splash> quarterHook;

    void DrawQuarter(void* sprite, const console::Rect* rect, const uint32_t* color)
    {
        clipRing = console::ps2settings::boolean(settings[23], false);
        drawQuarter(sprite, rect, color);
        clipRing = false;
    }
    pcsx2::GameCallback<Splash> splashCallback;
    pcsx2::GameCallback<void(const console::Rect*, const uint32_t*)> dotHook;

    void DrawCrosshairDot(const console::Rect* rect, const uint32_t* color)
    {
        if (!console::ps2settings::boolean(settings[23], false))
            fillRect(rect, color);
    }
    pcsx2::GameCallback<void(const console::Rect*, const uint32_t*)> borderCallback;
    pcsx2::GameCallback<void(const console::Rect*, const uint32_t*)> scopeCallback;
    pcsx2::GameFunction<void(int)> beginLoading, endLoading;
    pcsx2::GameCallback<void(int)> beginCallback, endCallback;

    void DrawScopeMask(const console::Rect* native, const uint32_t* color)
    {
        // Keep the outside edge at the viewport boundary and overlap the texture by one pixel.
        auto rect = *native;
        if (rect.left < 320.0f)
            rect.right = 321.0f - 210.0f * ScopeScale();
        else
            rect.left = 319.0f + 210.0f * ScopeScale();
        drawingBorders = true;
        fillRect(&rect, color);
        drawingBorders = false;
    }

    void DrawBorders(const console::Rect*, const uint32_t* color)
    {
        // Retain the native transition and render state. Both bars are drawn together.
        console::CutsceneBorderAnimation borders;
        borders.amount = console::bounded(*reinterpret_cast<const float*>(0x6FF1D4) / 30.0f, 0.0f, 1.0f, 0.0f);
        drawingBorders = true;
        borders.draw(cinematicFrame.window(DisplayAspect(), 640.0f, 448.0f), 640.0f, 448.0f,
            [&](const console::Rect& rect) { fillRect(&rect, color); }, borderSides);
        drawingBorders = false;
    }

    void DrawProgress(float x, float y, float progress, int width, int height, int delta,
        int percent, int border, const uint32_t* color, const uint32_t* background)
    {
        const auto transform = console::gta::Hud(640.0f, DisplayAspect(), 0.0f, 1.0f, 320.0f, 224.0f);
        drawBar(transform.x(x), transform.y(y), progress, int(width * transform.scaleX + 0.5f),
            int(height * transform.scaleY + 0.5f), delta, percent, border, color, background);
    }

    void MaskOutside(const console::Rect& image, float sideBottom)
    {
        const uint32_t black = 0xFF000000;
        if (image.left > 0.0f)
        {
            const console::Rect left{ 0.0f, sideBottom, image.left, 0.0f };
            const console::Rect right{ image.right, sideBottom, 640.0f, 0.0f };
            fillRect(&left, &black);
            fillRect(&right, &black);
        }
        if (image.top > 0.0f)
        {
            const console::Rect top{ 0.0f, image.top, 640.0f, 0.0f };
            const console::Rect bottom{ 0.0f, 448.0f, 640.0f, image.bottom };
            fillRect(&top, &black);
            fillRect(&bottom, &black);
        }
    }

    void DrawSplash(void* sprite, const console::Rect* rect, const uint32_t* color)
    {
        const auto transform = console::gta::Hud(640.0f, DisplayAspect(), 0.0f, 1.0f, 320.0f, 224.0f);
        const auto image = transform.rect(*rect);
        MaskOutside(image);
        drawSplash(sprite, &image, color);
    }

    pcsx2::GameFunction<void()> setupMovie;
    pcsx2::GameCallback<void()> movieHook;

    void SetupMovie()
    {
        // MPEG.NM shares this address range with other overlays. Only adjust
        // the GS sprite after the loader has installed the movie decoder.
        if (*reinterpret_cast<const uint32_t*>(0x89A658) == 0x3C027880 &&
            *reinterpret_cast<const uint32_t*>(0x89A668) == 0x34466C00 &&
            *reinterpret_cast<const uint32_t*>(0x89A6A4) == 0x34028780 &&
            *reinterpret_cast<const uint32_t*>(0x89A6B8) == 0x34469400)
        {
            // 640 x 240 per field, in 12.4 coordinates about (2048, 2048).
            const float ratio = DisplayAspect() / (4.0f / 3.0f);
            const int dx = ratio > 1.0f ? int(5120.0f / ratio + 0.5f) : 5120;
            const int dy = ratio < 1.0f ? int(1920.0f * ratio + 0.5f) : 1920;
            injector::WriteMemory<uint16_t>(0x89A658, 0x8000 - dy);
            injector::WriteMemory<uint16_t>(0x89A668, 0x8000 - dx);
            injector::WriteMemory<uint16_t>(0x89A6A4, 0x8000 + dy);
            injector::WriteMemory<uint16_t>(0x89A6B8, 0x8000 + dx);
            injector::FlushCaches();
        }
        setupMovie();
    }

    void StartLoading(int value)
    {
        FrameLimitUnthrottle = console::ps2settings::boolean(settings[5], true);
        beginLoading(value);
    }

    void FinishLoading(int value)
    {
        endLoading(value);
        FrameLimitUnthrottle = false;
        loaded = true;
        ApplyFrameRate();
    }

    using LoadAt = void(const float*);
    pcsx2::GameFunction<LoadAt> loadScene, loadCollision;
    pcsx2::GameCallback<LoadAt> sceneHook, collisionHook;

    void LoadArea(pcsx2::GameFunction<LoadAt>& load, const float* position)
    {
        // These calls synchronously drain the model queue. Restore the
        // previous flag because a new game can load a scene inside a splash.
        const char previous = FrameLimitUnthrottle;
        if (console::ps2settings::boolean(settings[5], true))
            FrameLimitUnthrottle = true;
        load(position);
        FrameLimitUnthrottle = previous;
    }

    void InstallAreaLoading()
    {
        constexpr uintptr_t scenes[] = {
            0x2A1EF8, 0x2A28FC, 0x2BAD00, 0x314FC8,
            0x3C6FB0, 0x4BD5E8, 0x4BD620, 0x59BC10
        };
        constexpr uintptr_t collisions[] = { 0x2A1EE0, 0x2A28F0, 0x3C6F8C };
        bool valid = true;
        for (auto call : scenes)
            valid &= IsCall(call, 0x2C42D0);
        for (auto call : collisions)
            valid &= IsCall(call, 0x2C4610);
        if (!valid || loadScene.bind(0x2C42D0) || loadCollision.bind(0x2C4610) ||
            sceneHook.bind([](const float* position) { LoadArea(loadScene, position); }) ||
            collisionHook.bind([](const float* position) { LoadArea(loadCollision, position); }))
        {
            std::snprintf(OSDText[2], OSDStringSize, "SA area loading patch failed");
            return;
        }
        for (auto call : scenes)
            injector::MakeCALL(call, sceneHook.address());
        for (auto call : collisions)
            injector::MakeCALL(call, collisionHook.address());
    }

    void InstallLoading()
    {
        constexpr uintptr_t calls[] = { 0x592F64, 0x592FC8, 0x59305C };
        bool valid = IsCall(0x245848, 0x592B70) && IsCall(0x24672C, 0x592D10);
        for (auto call : calls)
            valid &= IsCall(call, 0x2B0A70);
        if (!valid || !IsCall(0x59321C, 0x2B0C10) || drawBar.bind(0x2B0C10) || barCallback.bind(DrawProgress) ||
            drawSplash.bind(0x2B0A70) ||
            beginLoading.bind(0x592B70) || endLoading.bind(0x592D10) ||
            splashCallback.bind(DrawSplash) || beginCallback.bind(StartLoading) || endCallback.bind(FinishLoading))
        {
            std::snprintf(OSDText[2], OSDStringSize, "SA loading patch failed");
            return;
        }
        for (auto call : calls)
            injector::MakeCALL(call, splashCallback.address());
        injector::MakeCALL(0x59321C, barCallback.address());
        injector::MakeCALL(0x245848, beginCallback.address());
        injector::MakeCALL(0x24672C, endCallback.address());
    }
}

#include "Menu.hpp"

extern "C" void init()
{
    if (injector::InitializeCheckedRuntime(Rejected) != PCSX2_HOOK_OK)
        return;

    bool valid = IsCall(cameraCall, 0x1130C0);
    valid &= IsCall(0x27B640, 0x27B670);
    valid &= MatchesFloat(0x32931C, 0x3BA3D70A);
    valid &= IsCall(0x21A920, 0x2B21A0) && IsCall(0x21A960, 0x2B21A0);
    valid &= IsCall(0x247204, 0x2B21A0) && IsCall(0x24722C, 0x2B21A0) && IsCall(0x2B0198, 0x2AA900);
    valid &= IsCall(0x2B0274, 0x2AC870);
    valid &= IsCall(0x246A44, 0x246FC0) && IsCall(0x246AB0, 0x2472A0) && IsCall(0x246AE8, 0x2472D0);
    for (auto site : aspectCalls)
        valid &= IsCall(site, 0x1130D0);
    valid &= *reinterpret_cast<const uint32_t*>(0x2A8730) == (0x08000000u | (0x2A6090 >> 2));
    for (auto site : { 0x2A6BB4, 0x2A6BC8, 0x2A6BD4 })
        valid &= *reinterpret_cast<const uint32_t*>(site) == 0x3C01007C;
    for (auto site : flushCalls)
        valid &= IsCall(site, 0x2A6090);
    if (!valid)
        return Rejected(PCSX2_HOOK_INVALID_STATE);

    auto status = cameraCallback.bind(SetCameraFOV);
    if (status == PCSX2_HOOK_OK)
        status = setScale.bind(0x2A8910);
    if (status == PCSX2_HOOK_OK)
        status = updateStep.bind(0x27B670);
    if (status == PCSX2_HOOK_OK)
        status = stepCallback.bind(UpdateStep);
    if (status == PCSX2_HOOK_OK)
        status = fillRect.bind(0x2B21A0);
    if (status == PCSX2_HOOK_OK)
        status = borderCallback.bind(DrawBorders);
    if (status == PCSX2_HOOK_OK)
        status = scopeCallback.bind(DrawScopeMask);
    if (status == PCSX2_HOOK_OK)
        status = renderReticle.bind(0x2AA900);
    if (status == PCSX2_HOOK_OK)
        status = reticleCallback.bind(DrawReticle);
    if (status == PCSX2_HOOK_OK)
        status = aspectCallback.bind(CalculateAspect);
    if (status == PCSX2_HOOK_OK)
        status = primitiveCallback.bind(DrawPrimitive);
    if (status == PCSX2_HOOK_OK)
        status = hudCallback.bind([] { DrawLayer(renderHud, false); });
    if (status == PCSX2_HOOK_OK)
        status = menuCallback.bind([] { DrawLayer(renderMenus, true); });
    if (status == PCSX2_HOOK_OK)
        status = fadeCallback.bind([] { DrawLayer(renderAfterFade, false); });
    if (status == PCSX2_HOOK_OK)
        status = fontCallback.bind(DrawFonts);
    if (status == PCSX2_HOOK_OK)
        status = flushFonts.bind(0x2A6090);
    if (status == PCSX2_HOOK_OK)
        status = renderHud.bind(0x246FC0);
    if (status == PCSX2_HOOK_OK)
        status = renderMenus.bind(0x2472A0);
    if (status == PCSX2_HOOK_OK)
        status = renderAfterFade.bind(0x2472D0);
    if (status == PCSX2_HOOK_OK)
        status = renderRadar.bind(0x2AC870);
    if (status == PCSX2_HOOK_OK)
        status = radarCallback.bind(DrawRadar);
    if (status != PCSX2_HOOK_OK)
        return Rejected(status);

    sa::controls::LoadSettings(settings);
    ReadSettings();
    InstallGameplayFixes();
    // At minimum spread the game adds a solid square to the textured dot.
    constexpr uintptr_t quarters[] = { 0x2AADA4, 0x2AADE4, 0x2AAE24, 0x2AAE60 };
    bool ring = IsCall(0x2AAD38, 0x2B21A0);
    for (auto site : quarters)
        ring &= IsCall(site, 0x2B0A70);
    if (ring && !dotHook.bind(DrawCrosshairDot) && !drawQuarter.bind(0x2B0A70) && !quarterHook.bind(DrawQuarter))
    {
        injector::MakeCALL(0x2AAD38, dotHook.address());
        for (auto site : quarters)
            injector::MakeCALL(site, quarterHook.address());
    }
    // Only the vertical test. Gravity adds less speed per step at 60 Hz
    // and the unscaled cutoff can hold an unpowered bike in midair.
    LoadFloat(0x32931C, &bikeStopSpeed);
    if (IsCall(0x14C108, 0x166730) && !drive.bind(0x166730) && !driveCallback.bind(DriveAcceleration))
        injector::MakeCALL(0x14C108, driveCallback.address());
    if (*reinterpret_cast<const uint32_t*>(0x24D9F8) == 0x8E220014)
        integrate = safetymips::create_mid<&IntegrateVehicle>(0x24D9F8);
    if (*reinterpret_cast<const uint32_t*>(0x16EB14) == 0x0260202D)
        rotor = safetymips::create_mid<&RotorVelocity>(0x16EB14);
    if (*reinterpret_cast<const uint32_t*>(0x326D18) == 0x00041040 && IsCall(0x326D34, 0x257680))
        suspensionSample = safetymips::create_mid<&SampleSpring>(0x326D18);
    InstallFrameIntervals();
    if (*reinterpret_cast<const uint32_t*>(0x15C7E0) == 0x00131040 && IsCall(0x15C7FC, 0x257680))
        planePoint = safetymips::create_mid<&RunwayPoint>(0x15C7E0);
    if (*reinterpret_cast<const uint32_t*>(0x15C24C) == 0x8E430014 && IsCall(0x15C570, 0x257450))
        skidSpring = safetymips::create_mid<&HelicopterSprings>(0x15C24C);
    InstallLoading();
    InstallAreaLoading();
    injector::MakeCALL(0x27B640, stepCallback.address());
    InstallSubtitles();
    sa::menu::Install();
    if (IsCall(0x2A5BC4, 0x2B0A70) && !sa::icons::draw.bind(0x2B0A70) && !sa::icons::hook.bind(sa::icons::DrawButton))
    {
        injector::MakeCALL(0x2A5BC4, sa::icons::hook.address());
        sa::icons::installed = true;
        if (IsCall(0x2343E0, 0x2B0A70) && !artworkCallback.bind(DrawArtwork))
            injector::MakeCALL(0x2343E0, artworkCallback.address());
        if (*reinterpret_cast<const uint32_t*>(0x2A65DC) == 0x46010002 &&
            *reinterpret_cast<const uint32_t*>(0x2A65E0) == 0x46001000)
            sa::icons::advance = safetymips::create_mid<&sa::icons::AdvanceButton>(0x2A65DC);
    }
    injector::MakeCALL(0x21A920, borderCallback.address());
    injector::MakeNOP(0x21A960);
    injector::MakeCALL(0x247204, scopeCallback.address());
    injector::MakeCALL(0x24722C, scopeCallback.address());
    injector::MakeCALL(0x2B0198, reticleCallback.address());
    if (IsCall(0x2433DC, 0x2479A0) && !sa::cheats::increment.bind(0x2D2B40) &&
        !sa::controls::updatePads.bind(0x2479A0) &&
        !sa::controls::findVehicle.bind(0x263E40) && !sa::controls::padHook.bind(sa::controls::Update))
    {
        if (*reinterpret_cast<const uint32_t*>(0x240368) == 0x92220035 &&
            *reinterpret_cast<const uint32_t*>(0x240774) == 0x005D1021 &&
            *reinterpret_cast<const uint32_t*>(0x240778) == 0x244400F0)
            sa::controls::layout = safetymips::create_mid<&sa::controls::ControllerLayout>(0x240774);
        if (sa::controls::layout && IsCall(0x2408C8, 0x2A6F30) &&
            !sa::controls::behindHook.bind(sa::controls::PrintBehind) &&
            !sa::controls::printBehind.bind(0x2A6F30))
            injector::MakeCALL(0x2408C8, sa::controls::behindHook.address());
        if (*reinterpret_cast<const uint32_t*>(0x20B2AC) == 0x461FB580)
            sa::controls::swing = safetymips::create_mid<&sa::controls::VehicleSwing>(0x20B2AC);
        injector::MakeCALL(0x2433DC, sa::controls::padHook.address());
    }
    else
        std::snprintf(OSDText[3], OSDStringSize, "SA controls patch failed");
    if (IsCall(0x39B418, 0x33D9F0) && !beginCamera.bind(0x33D9F0) && !beginHook.bind(BeginView))
    {
#ifdef WFP_CONSOLE_DEBUG
        sa::debug::Install();
#endif
        injector::MakeCALL(0x39B418, beginHook.address());
    }
    else
        std::snprintf(OSDText[3], OSDStringSize, "SA camera update patch failed");
    // Keep the centre flag in the record's padding. Long mission titles and
    // their outlines can start on opposite sides of the left HUD threshold.
    // Both replaced loads repeat the same lui at, 0x7C from 0x2A6BB4.
    injector::WriteMemory<uint32_t>(0x2A6BC8, 0x90232EB9); // lbu v1, 0x2EB9(at)
    injector::WriteMemory<uint32_t>(0x2A6BD4, 0xA083002B); // sb v1, 0x2B(a0)
    // DrawFonts tail-calls the same renderer as the style and capacity flushes.
    injector::MakeJMP(0x2A8730, fontCallback.address());
    if (console::ps2settings::boolean(settings[4], true))
    {
        // Keep MPEG overlay setup and shutdown, including the display reset.
        if (IsCall(0x245960, 0x89AB60) && IsCall(0x245980, 0x89AB60))
        {
            injector::MakeNOP(0x245960);
            injector::MakeNOP(0x245980);
        }
        else
            std::snprintf(OSDText[1], OSDStringSize, "SA intro patch failed");
    }
    else if (IsCall(0x245930, 0x89AA90) && !setupMovie.bind(0x89AA90) && !movieHook.bind(SetupMovie))
        injector::MakeCALL(0x245930, movieHook.address());
    for (auto site : flushCalls)
        injector::MakeCALL(site, fontCallback.address());
    injector::MakeCALL(0x246A44, hudCallback.address());
    injector::MakeCALL(0x246AB0, menuCallback.address());
    injector::MakeCALL(0x246AE8, fadeCallback.address());
    injector::MakeCALL(0x2B0274, radarCallback.address());
    for (auto site : aspectCalls)
        injector::MakeCALL(site, aspectCallback.address());
    injector::MakeCALL(cameraCall, cameraCallback.address());
    InstallMapBounds();
    InstallPanels();
    InstallStreamingAngles();
    InstallSkyWidth();
    InstallSpriteProjection();
    injector::FlushCaches();
}

extern "C" int main()
{
    return 0;
}

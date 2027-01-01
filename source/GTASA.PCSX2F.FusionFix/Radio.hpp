#pragma once

namespace sa::radio
{
    using Start = void(uintptr_t, int8_t*);
    using Tune = void(uintptr_t, int);
    inline pcsx2::GameFunction<Start> start;
    inline pcsx2::GameFunction<Tune> tune;
    inline pcsx2::GameCallback<Start> startHook;
    inline pcsx2::GameCallback<Tune> tuneHook;
    inline SafetyMipsMid stopHook;
    inline bool enabled{}, scripted{};
    inline int8_t station = -1;

    inline void StartVehicle(uintptr_t manager, int8_t* audio)
    {
        // Type 0 is a civilian radio. The police channel is station 0,
        // and this disc has no user tracks, so off is station 12.
        if (enabled && !scripted && station > 0 && audio && audio[0x17] == 0)
        {
            audio[0x16] = station;
            *reinterpret_cast<int*>(manager + 0x70) = station;
        }
        start(manager, audio);
    }

    inline void StopVehicle(SafetyMipsContext& registers)
    {
        // Observe the station before the game converts an idle radio (-1)
        // to off when writing the settings back to the vehicle.
        const auto* audio = reinterpret_cast<const int8_t*>(registers.s0);
        const auto current = *reinterpret_cast<const int8_t*>(registers.s1 + 0xE1);
        if (enabled && !scripted && audio && audio[0x17] == 0 && current >= 1 && current <= 12)
            station = current;
        scripted = false;
    }

    inline void MissionTune(uintptr_t engine, int requested)
    {
        scripted = true;
        tune(engine, requested);
    }

    inline void Install()
    {
        if (start.bind(0x565950) || startHook.bind(StartVehicle) ||
            tune.bind(0x581640) || tuneHook.bind(MissionTune))
            return;
        stopHook = safetymips::create_mid<&StopVehicle>(0x5662E4);
        if (stopHook)
        {
            injector::MakeCALL(0x581618, startHook.address());
            injector::MakeCALL(0x330AB8, tuneHook.address());
        }
    }
}

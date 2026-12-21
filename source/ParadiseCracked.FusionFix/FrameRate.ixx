module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/FrameLimit.hpp"

export module FrameRate;

import ComVars;

// The game moves everything by its clock, a count of seconds read from the CPU's time stamp counter. It measured
// the counter's speed over a 100 ms Sleep at startup (often off by several percent, so the whole game ran slow),
// and kept the time in a float that drops more and more of each short frame the longer the game runs. The clock now
// comes from the precise system timer, summed in double precision. Frames are paced by MAIN.FPSLimit instead of the
// game's own limiter, which slept 15 ms whenever the last 25 frames averaged above 100 per second.
export namespace ParadiseFrameRate
{
    inline float* game_time = nullptr;
    inline bool* game_timePaused = nullptr;
    inline int64_t lastTick = 0;
    inline double time = 0.0;
    inline std::atomic<int> limit{ 60 };
    inline std::atomic<float> Speed{ 1.0f };  // game speed from the debug menu
    inline HWND window = nullptr;

    inline void __cdecl Clock()
    {
        const int64_t now = FrameLimit::Now();
        if (lastTick != 0 && !*game_timePaused)
        {
            // The game sets its clock back to 0 when it calibrates; keep counting from there
            if (*game_time == 0.0f)
                time = 0.0;
            double step = double(now - lastTick) / double(FrameLimit::Frequency());
            if constexpr (WFP::DeveloperOverlay)
                step *= Speed.load(std::memory_order_relaxed);
            time += step;
            *game_time = float(time);
        }
        lastTick = now;
    }

    void Init()
    {
        auto clock = hook::pattern("55 8B EC 83 EC 0C 53 8D 45 F4 56 89 45 FC 0F 31 8B 5D FC");
        auto timeRead = hook::pattern("1B 35 ? ? ? ? 80 3D ? ? ? ? 00 89 75 F8");
        game_timePaused = *timeRead.get_first<bool*>(8);
        auto timeWrite = hook::pattern("D8 35 ? ? ? ? D8 05 ? ? ? ? D9 1D");
        game_time = *timeWrite.get_first<float*>(8);
        injector::MakeJMP(clock.get_first(), Clock, true);

        // The frame callback: pace it at its start, and skip the game's own Sleep
        auto frame = hook::pattern("56 57 8B F1 E8 ? ? ? ? FF 15 ? ? ? ? 8B 10 8B C8 FF 12");
        static auto paceHook = safetyhook::create_mid(frame.get_first(), [](SafetyHookContext&)
        {
            static FrameLimit::Pacer pacer;
            if (!window)
                window = GetActiveWindow();
            pacer.Wait(FrameLimit::Rate(limit.load(std::memory_order_relaxed), window));
        });
        auto sleep = hook::pattern("D8 1D ? ? ? ? DF E0 F6 C4 41 75 41 8B 4E 04");
        injector::WriteMemory<uint8_t>(sleep.get_first(11), 0xEB, true);

        limit = FixSettings().Int("MAIN.FPSLimit");
        FixSettings().OnChange("MAIN.FPSLimit", []
        {
            limit = FixSettings().Int("MAIN.FPSLimit");
        });
    }
}

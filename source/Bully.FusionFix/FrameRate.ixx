module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/FrameLimit.hpp"

export module FrameRate;

import ComVars;

// The game waits for 1/31 s per frame (1/35 s in music class, which sets its own rate) and moves everything by the
// time since the previous frame. Frames are paced by MAIN.FPSLimit instead; music class keeps the game's rate.
// The game's millisecond clock (timers, the time of day, scripts) dropped the fraction of every frame's time,
// so it ran slower the shorter the frames were; the fraction is carried over now. A rule meant for slowed-down
// time also stretched every frame shorter than 10 ms to 10 ms whenever the game sped time up; it's left out, so
// the game runs at the same speed at any frame rate.
export namespace BullyFrameRate
{
    inline std::atomic<int> limit{ 30 };
    inline int* game_classRate = nullptr;
    inline int64_t* game_frameTicks = nullptr;
    inline uint32_t* game_tickRate = nullptr;
    inline float* game_timeScale = nullptr;
    inline double fraction = 0.0;

    void Init()
    {
        limit = FixSettings().Int("MAIN.FPSLimit");
        FixSettings().OnChange("MAIN.FPSLimit", []
        {
            limit = FixSettings().Int("MAIN.FPSLimit");
        });

        auto wait = hook::pattern("A1 ? ? ? ? 85 C0 8B 7C 24 10 8B 6C 24 14 7E 03");
        game_classRate = *wait.get_first<int*>(1);
        static auto paceHook = safetyhook::create_mid(wait.get_first(), [](SafetyHookContext&)
        {
            static FrameLimit::Pacer pacer;
            const int classRate = *game_classRate;
            pacer.Wait(classRate > 0 ? classRate : FrameLimit::Rate(limit.load(std::memory_order_relaxed), GetActiveWindow()));
        });
        // The game's own wait loop is skipped
        auto loop = hook::pattern("3B EE 7F 2D 7C 04 3B FB 73 27 6A 01");
        injector::WriteMemory<uint16_t>(loop.get_first(), 0x2FEB, true);

        // Whole milliseconds of the frame (ecx) are added to the clock; the frame's exact time comes from the same
        // counter ticks, time scale and tick rate the game used
        auto frame = hook::pattern("DF 2D ? ? ? ? B8 D3 4D 62 10 F7 25 ? ? ? ? D9 05");
        game_frameTicks = *frame.get_first<int64_t*>(2);
        game_tickRate = *frame.get_first<uint32_t*>(13);
        game_timeScale = *frame.get_first<float*>(19);
        auto clock = hook::pattern("8B 4C 24 0C 01 0D ? ? ? ? D9 6C 24 08");
        static auto clockHook = safetyhook::create_mid(clock.get_first(4), [](SafetyHookContext& regs)
        {
            const float exact = float(double(*game_frameTicks) * *game_timeScale) / float(*game_tickRate / 1000);
            fraction += double(exact) - double(int32_t(regs.ecx));
            if (fraction >= 1.0)
            {
                const auto whole = int32_t(fraction);
                regs.ecx += whole;
                fraction -= whole;
            }
            else if (fraction < 0.0)
                fraction = 0.0;
        });

        auto stretch = hook::pattern("7A 35 38 1D ? ? ? ? 75 2D 38 1D");
        injector::WriteMemory<uint8_t>(stretch.get_first(), 0xEB, true);
    }
}

module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/FrameLimit.hpp"

export module FrameRate;

import ComVars;

// The game's frame step waited until 10 ms had passed since the previous frame (100 frames per second at most) and
// handed the game the frame's time in whole milliseconds, dropping the rest of each frame's time, so the game ran
// slower the shorter its frames were (4% at 240 frames per second, 13% at 144). The engine's own frame step, used
// outside missions, also slept to 10 ms. Frames are paced by MAIN.FPSLimit instead, and the part of a millisecond
// left over from one frame is carried into the next, so the game's time matches real time at any frame rate.
export namespace HD2FrameRate
{
    inline std::atomic<int> Limit{ 100 };
    inline SafetyHookInline EngineStepHook;
    inline std::atomic<uint64_t> GameStepTime{ 0 };

    inline int Rate()
    {
        return FrameLimit::Rate(Limit.load(std::memory_order_relaxed), GetActiveWindow());
    }

    // Milliseconds since the previous frame, from minimum to maximum
    inline uint32_t __fastcall GameStep(uint32_t minimum, uint32_t maximum)
    {
        static FrameLimit::Pacer pacer;
        static int64_t base = 0;
        GameStepTime = GetTickCount64();
        const int64_t frequency = FrameLimit::Frequency();
        pacer.Wait(Rate());
        int64_t now = FrameLimit::Now();
        if (base == 0)
            base = now - frequency * minimum / 1000;
        // A frame needs at least a whole millisecond for the game to move on
        const int64_t least = base + (frequency + 999) / 1000;
        while (now < least)
        {
            YieldProcessor();
            now = FrameLimit::Now();
        }
        const auto elapsed = uint32_t((now - base) * 1000 / frequency);
        if (elapsed > maximum)
        {
            base = now;
            return maximum;
        }
        base += int64_t(elapsed) * frequency / 1000;
        return elapsed;
    }

    inline uint32_t __stdcall EngineStep(void* driver, uint32_t minimum, uint32_t maximum)
    {
        // In missions the game's frame step paces the frames
        static FrameLimit::Pacer pacer;
        if (GetTickCount64() - GameStepTime.load(std::memory_order_relaxed) > 500)
            pacer.Wait(Rate());
        return EngineStepHook.stdcall<uint32_t>(driver, std::min<uint32_t>(minimum, 1), maximum);
    }

    void Init(HMODULE graphics)
    {
        Limit = FixSettings().Int("MAIN.FPSLimit");
        FixSettings().OnChange("MAIN.FPSLimit", []
        {
            Limit = FixSettings().Int("MAIN.FPSLimit");
        });
        auto engineStep = hook::pattern(graphics, "8B 44 24 04 8B 08 56 8B 35 ? ? ? ? 57 50 FF 91 08 01 00 00");
        EngineStepHook = safetyhook::create_inline(engineStep.get_first(), EngineStep);
        // The mission loop's call of the game's frame step: ecx = 10 ms, edx = 100 ms
        auto gameStep = hook::pattern("BA 64 00 00 00 B9 0A 00 00 00 E8 ? ? ? ? 8B 4F 14 8B F0");
        injector::MakeCALL(gameStep.get_first(10), GameStep, true);
    }
}

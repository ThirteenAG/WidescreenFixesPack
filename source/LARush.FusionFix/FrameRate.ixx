module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include "Shared/FrameLimit.hpp"
#include "Shared/D3D9Options.hpp"

export module FrameRate;

import ComVars;

// The game advances its simulation by one tick per frame, 30 ticks per second, and waited for the next frame by
// polling the coarse system tick count until 30 ms had passed, which gives about 31.3 frames per second, so the game
// ran 4% fast. Its slow motion works by raising the ticks per second (and the physics steps and time steps that
// come from it) while frames stay at 30. MAIN.FPSLimit uses the same rates the other way around: at 60 frames per
// second every rate is doubled, so each frame advances half as much and the game keeps its speed. That needs a
// whole number of ticks per frame of 1/30 s, so the limit is a multiple of 30. Frames are paced on the precise clock.
export namespace LARushFrameRate
{
    inline std::atomic<int> Limit{ 60 };
    inline int* game_slowMotion = nullptr;
    inline int* game_tickRate = nullptr;
    inline float* game_stepScale = nullptr;
    inline float* game_tickTime = nullptr;
    inline float* game_physicsRate = nullptr;
    inline float* game_physicsTime = nullptr;
    inline float* game_frameScale = nullptr;

    // Frames per 1/30 s
    inline int Multiplier()
    {
        const int limit = Limit.load(std::memory_order_relaxed);
        const int rate = limit < 0 ? FrameLimit::MonitorRate(GetActiveWindow()) : limit;
        int multiplier = std::clamp(limit < 0 ? rate / 30 : (rate + 15) / 30, 1, 8);
        // The menu frame limit, when it applies, lowers the frame rate further: the ticks follow it
        if (const int menu = D3D9Options::frameLimit.load(std::memory_order_relaxed); menu > 0)
            multiplier = std::clamp(menu / 30, 1, multiplier);
        return multiplier;
    }

    // The rates the game sets for its slow motion factor, for this many frames per 1/30 s
    inline void ApplyRates(int multiplier)
    {
        const int factor = std::max(1, *game_slowMotion) * multiplier;
        *game_tickRate = 30 * factor;
        *game_stepScale = 2.0f / factor;
        *game_tickTime = 1.0f / (30.0f * factor);
        if (*game_physicsRate > 0.0f)
        {
            *game_physicsRate = 60.0f * factor;
            *game_physicsTime = 1.0f / (60.0f * factor);
        }
        *game_frameScale = 1.0f / factor;
    }

    void Init()
    {
        BindLiveSetting("MAIN.FPSLimit", Limit);

        auto slowMotion = hook::pattern("8B 0D ? ? ? ? 3B C5 0F 4C C5 3B C8 0F 84 ? ? ? ? F3 0F 10 0D ? ? ? ? F3 0F 2A C0 51 F3 0F 5E C8 A3 ? ? ? ? F3 0F 11 0C 24 E8");
        game_slowMotion = *slowMotion.get_first<int*>(2);
        game_frameScale = *reinterpret_cast<float**>(injector::GetBranchDestination(slowMotion.get_first(0x2E)).as_int() + 10);
        auto rates = hook::pattern("A1 ? ? ? ? F3 0F 10 0D ? ? ? ? 8B D0 6B D2 3C 0F 2F 0D ? ? ? ? F3 0F 10 0D ? ? ? ? F3 0F 2A C2 76 17 "
            "0F 28 D1 F3 0F 5E D0 F3 0F 11 05 ? ? ? ? F3 0F 11 15 ? ? ? ? F3 0F 10 15 ? ? ? ? 8B C8 6B C9 1E 83 F8 04 F3 0F 2A C0 "
            "F3 0F 5E D0 F3 0F 59 05 ? ? ? ? F3 0F 5E C8 89 0D ? ? ? ? F3 0F 11 15 ? ? ? ? F3 0F 11 0D");
        game_physicsRate = *rates.get_first<float*>(9);
        game_physicsTime = *rates.get_first<float*>(58);
        game_tickRate = *rates.get_first<int*>(100);
        game_stepScale = *rates.get_first<float*>(108);
        game_tickTime = *rates.get_first<float*>(116);

        // Before each present the game polls the tick count until 30 ms have passed (unless its wait is off)
        auto wait = hook::pattern("A1 ? ? ? ? 85 C0 75 57 57 8B 3D");
        static auto paceHook = safetyhook::create_mid(wait.get_first(5), [](SafetyHookContext& regs)
        {
            static FrameLimit::Pacer pacer;
            static int applied = 1;
            if (regs.eax != 0)
                return;
            const int multiplier = Multiplier();
            if (multiplier != 1 || applied != 1)
                ApplyRates(multiplier);
            applied = multiplier;
            pacer.Wait(30 * multiplier);
            regs.eax = 1;
        });
    }
}

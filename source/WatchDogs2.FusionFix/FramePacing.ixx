module;

#include "stdafx.h"
#include "Shared/FrameLimit.hpp"

export module FramePacing;

import Engine;

namespace FramePacing
{
    constexpr ptrdiff_t nWaitTicks = 0x88;
    constexpr ptrdiff_t nFpsLimit = 0x98;

    // The main loop waits here before advancing the clock and reading the next frame's input.
    void Wait(uint8_t* clock)
    {
        static FrameLimit::Pacer pacer;
        auto rate = *reinterpret_cast<int*>(clock + nFpsLimit);
        if (!rate)
        {
            pacer.Reset();
            return;
        }

        auto start = FrameLimit::Now();
        pacer.Wait(rate);
        *reinterpret_cast<int64_t*>(clock + nWaitTicks) += FrameLimit::Now() - start;
    }
}

class FramePacingInit
{
public:
    FramePacingInit()
    {
        WFP::onInitEventAsync() += []()
        {
            auto wait = Engine::Pattern("48 8B 0D ? ? ? ? E8 ? ? ? ? 48 89 D9 E8 ? ? ? ? 80 BF 96 01 00 00 00");
            static auto hook = safetyhook::create_inline(reinterpret_cast<void*>(injector::GetBranchDestination(wait.get_first(7)).as_int()), FramePacing::Wait);
        };
    }
} FramePacingInit;

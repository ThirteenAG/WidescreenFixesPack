module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Cutscenes;

import Engine;

// On screens wider than 16:9 the game keeps cutscenes in a 16:9 box with bars at the sides. Without them cutscenes fill
// the width of the screen like the gameplay cameras. Video files are 16:9 and keep the bars.

namespace CutsceneBorders
{
    enum Bars
    {
        None = 0,
        Pillarbox = 2,
    };

    std::atomic<int> nBars = Pillarbox;
}

class Cutscenes
{
public:
    Cutscenes()
    {
        WFP::onInitEvent() += []()
        {
            auto read = []() { CutsceneBorders::nBars = FixSettings().Int("MAIN.CutsceneBorders"); };
            read();
            FixSettings().OnChange("MAIN.CutsceneBorders", read);

            // The game decides each frame whether the picture stays 16:9. Cutscene: bpl, a scripted camera: sil.
            auto movies = hook::pattern("48 8D 0D ? ? ? ? E8 ? ? ? ? 84 C0 74 ? 40 B5 01");
            using IsPlayingVideoFn = bool (*)(void* movies);
            static auto pMovies = Engine::Operand<void>(movies.get_first(3));
            static auto IsPlayingVideo = reinterpret_cast<IsPlayingVideoFn>(injector::GetBranchDestination(movies.get_first(7)).get<void>());

            auto decide = hook::pattern("40 84 ED 48 8B 08");
            static auto shDecide = safetyhook::create_mid(decide.get_first(), [](SafetyHookContext& regs)
            {
                if (CutsceneBorders::nBars == CutsceneBorders::Pillarbox)
                    return;
                if ((regs.rbp & 0xFF) && !IsPlayingVideo(pMovies))
                    regs.rbp &= ~uintptr_t(0xFF);
                regs.rsi &= ~uintptr_t(0xFF);
            });
        };
    }
} Cutscenes;

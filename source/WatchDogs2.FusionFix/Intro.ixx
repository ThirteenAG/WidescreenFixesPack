module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Intro;

import Engine;

// The game starts with the Ubisoft and NVIDIA logo movies and the legal screen. Each of these start-up operations is
// done right away without them when the game can't show them yet, so they now always take that way.
export namespace Intro
{
    // CPlayVideoIntro::Execute (the Ubisoft logo)
    constexpr auto pPlayVideoIntroExecute = "48 89 5C 24 08 57 48 83 EC 60 48 89 CF 48 8B 0D ? ? ? ? 48 89 D3 E8 ? ? ? ? 84 C0 75 08 E8 ? ? ? ? EB 53";
}

class IntroInit
{
public:
    IntroInit()
    {
        WFP::onInitEventAsync() += []()
        {
            if (!FixSettings().Bool("MAIN.SkipIntro"))
                return;

            auto pattern = Engine::Pattern(Intro::pPlayVideoIntroExecute);
            injector::MakeNOP(pattern.get_first(30), 2, true);

            // CPlayNvidiaLogo::Execute
            pattern = Engine::Pattern("48 89 5C 24 08 57 48 83 EC 60 48 89 CF 48 8B 0D ? ? ? ? 48 89 D3 E8 ? ? ? ? 84 C0 75 0B E8 ? ? ? ? EB 5A");
            injector::MakeNOP(pattern.get_first(30), 2, true);

            // CDriverLegalPrepareLoadingScreenOperation::Execute (the legal screen)
            pattern = Engine::Pattern("48 89 5C 24 08 57 48 83 EC 60 48 89 CF 48 8B 0D ? ? ? ? 48 89 D3 E8 ? ? ? ? 84 C0 75 0C E8 ? ? ? ? EB 57");
            injector::MakeNOP(pattern.get_first(30), 2, true);
        };
    }
} IntroInit;

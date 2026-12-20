module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Intro;

import Engine;

// The game starts with the Ubisoft and NVIDIA logo movies and the photosensitivity warning. Each of the start-up
// operations that show them is done right away without them when the game can't show them yet, so they now always take
// that way. The notice that the game is a work of fiction is shown while the game signs in and stays.
export namespace Intro
{
    // CPlayVideoIntro::Execute, CPlayNvidiaLogo::Execute and CDriverLegalPrepareLoadingScreenOperation::Execute
    constexpr auto pExecute = "56 57 48 83 EC 58 48 89 D6 48 89 CF 48 8B 05 ? ? ? ? 48 31 E0 48 89 44 24 50 48 8B 0D ? ? ? ? E8 ? ? ? ? 84 C0 74 49 "
                              "0F 57 C0 0F 29 44 24 20 0F 29 44 24 30 0F 29 44 24 40 48 8D 05 ? ? ? ? 48 89 44 24 20 48 8D 05 ? ? ? ? "
                              "48 89 44 24 30 48 C7 44 24 38 00 00 00 00 48 89 7C 24 28 48 8D 4C 24 20 E8 ? ? ? ? E8 ? ? ? ? EB 05 "
                              "E8 ? ? ? ? 48 89 F1 48 89 C2 E8";
}

namespace StartupOperation
{
    // The result of an operation that is done, and the copy of a result into the one the operation returns
    const void* (*Done)() = nullptr;
    void* (*SetResult)(void* result, const void* value) = nullptr;

    void* Execute(void* /*operation*/, void* result)
    {
        return SetResult(result, Done());
    }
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

            auto pattern = Engine::Pattern(Intro::pExecute).count(3);
            StartupOperation::Done = reinterpret_cast<const void* (*)()>(injector::GetBranchDestination(pattern.get(0).get<void>(116)).as_int());
            StartupOperation::SetResult = reinterpret_cast<void* (*)(void*, const void*)>(injector::GetBranchDestination(pattern.get(0).get<void>(127)).as_int());
            pattern.for_each_result([](hook::pattern_match match)
            {
                Engine::ReplaceVirtual(Engine::VirtualEntry(match.get<void>(0)), StartupOperation::Execute);
            });
        };
    }
} IntroInit;

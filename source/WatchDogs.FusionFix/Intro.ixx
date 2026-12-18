module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Intro;

import Engine;

// The game starts with the Ubisoft logo movie and the legal screen before the title screen
namespace LogoMovie
{
    // CPlayVideoIntro::Start: plays the movie and goes on when it ends; the logo is skipped as if it couldn't be played
    void Start(void* operation)
    {
        Engine::FinishOperation(operation);
    }
}

namespace LegalScreen
{
    // CDriverLegalPrepareLoadingScreenOperation
    constexpr ptrdiff_t fShownAt = 104; // the game time when the legal screen came up, negative until then

    void (*Update)(uint8_t* operation) = nullptr;

    // The legal screen stays for 3 seconds once it is shown; it ends as soon as it is shown
    void OnUpdate(uint8_t* operation)
    {
        if (*reinterpret_cast<float*>(operation + fShownAt) >= 0.0f)
            Engine::FinishOperation(operation);
        else
            Update(operation);
    }
}

class Intro
{
public:
    Intro()
    {
        WFP::onInitEventAsync() += []()
        {
            if (!FixSettings().Bool("MAIN.SkipIntro"))
                return;

            // CPlayVideoIntro::Start
            Engine::Virtual logo[] =
            {
                { Engine::Pattern("40 53 48 81 EC D0 00 00 00 48 8B D9 48 8B 0D ? ? ? ? E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? 48 8B 0D ? ? ? ? 45 33 D2 4C 8D 05").get_first(), 7, reinterpret_cast<void*>(LogoMovie::Start) },
            };
            Engine::ReplaceVirtuals(logo);

            // CDriverLegalPrepareLoadingScreenOperation::Update
            Engine::Virtual legal[] =
            {
                { Engine::Pattern("40 53 48 83 EC 20 48 8B D9 E8 ? ? ? ? 48 8B 48 08 48 8B 01 FF 50 40 84 C0 0F 84 ? ? ? ? F3 0F 10 4B 68 0F 2F 0D").get_first(), 8, reinterpret_cast<void*>(LegalScreen::OnUpdate), reinterpret_cast<void**>(&LegalScreen::Update) },
            };
            Engine::ReplaceVirtuals(legal);
        };
    }
} Intro;

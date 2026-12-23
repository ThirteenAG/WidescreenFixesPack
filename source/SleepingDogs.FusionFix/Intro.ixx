module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Intro;

import Engine;

// MAIN.SkipIntro: the legal notice stays only as long as the game loads behind it, the start-up screen opens with the
// title instead of the logo video, and the notice about saving after it needs no confirmation. MAIN.SkipPressStart: the title goes on to the main menu by itself.

namespace SplashScreen
{
    enum State
    {
        Title = 3,
    };

    constexpr size_t pState = 0x90;
    constexpr size_t pAttractMode = 0x98;
    constexpr size_t pStartMusic = 0x99;

    bool bSkipVideo = false;
    bool bSkipPrompt = false;
    bool bStarting = false;

    using PlayTitleFn = void (*)(void* screen);
    using ExitFn = void (*)(void* screen);
    using HashFn = uint32_t (*)(const char* text, uint32_t previous);
    PlayTitleFn PlayTitle = nullptr;
    ExitFn Exit = nullptr;
    HashFn Hash = nullptr;

    SafetyHookInline shInit{};
    void Init(void* screen, void* data)
    {
        bStarting = true;
        shInit.unsafe_call<void>(screen, data);
        bStarting = false;
    }

    SafetyHookInline shPlayVideo{};
    void PlayVideo(void* screen)
    {
        if (!bSkipVideo || !bStarting || Engine::Field<bool>(screen, pAttractMode))
            return shPlayVideo.unsafe_call<void>(screen);
        Engine::Field<bool>(screen, pStartMusic) = true;
        PlayTitle(screen);
    }

    // A screen message with the controllers it comes from after it. The first one is a pad when there is one, or else the
    // keyboard.
    struct InputMessage
    {
        uint8_t message[0x38]{};
        uint32_t button = 0;
        uint32_t controllers = 1;
        uint8_t rest[0x20]{};
    };

    using HandleMessageFn = bool (*)(void* screen, uint32_t hash, void* message);
    HandleMessageFn HandleMessage = nullptr;

    SafetyHookInline shUpdate{};
    void Update(void* screen, float delta)
    {
        shUpdate.unsafe_call<void>(screen, delta);
        if (!bSkipPrompt || Engine::Field<int>(screen, pState) != Title || Engine::Field<bool>(screen, pAttractMode))
            return;
        bSkipPrompt = false;
        InputMessage message;
        HandleMessage(screen, Hash("BUTTON_START_PRESSED", ~0u), &message);
    }

    SafetyHookInline shShowSavingNotice{};
    void ShowSavingNotice(void* screen)
    {
        if (bSkipVideo)
            Exit(screen);
        else
            shShowSavingNotice.unsafe_call<void>(screen);
    }
}

class Intro
{
public:
    Intro()
    {
        WFP::onInitEvent() += []()
        {
            using namespace SplashScreen;

            bSkipVideo = FixSettings().Bool("MAIN.SkipIntro");
            bSkipPrompt = FixSettings().Bool("MAIN.SkipPressStart");
            if (!bSkipVideo && !bSkipPrompt)
                return;

            if (bSkipVideo)
            {
                auto legal = hook::pattern("41 B9 01 00 00 00 4C 8D 05 ? ? ? ? 41 8D 51 02");
                static auto pShortestTime = Engine::Operand<float>(legal.get_first(9));
                static auto shLegal = safetyhook::create_mid(legal.get_first(), [](SafetyHookContext&)
                {
                    *pShortestTime = 0.1f;
                });
            }

            auto hash = hook::pattern("44 8B C2 4C 8B C9 48 85 C9 74");
            Hash = reinterpret_cast<HashFn>(hash.get_first());
            auto playTitle = hook::pattern("48 89 5C 24 08 57 48 83 EC 20 48 8B F9 C7 81 90 00 00 00 03 00 00 00");
            PlayTitle = reinterpret_cast<PlayTitleFn>(playTitle.get_first());
            auto exit = hook::pattern("40 53 48 83 EC 20 48 8B D9 C7 81 90 00 00 00 0B 00 00 00");
            Exit = reinterpret_cast<ExitFn>(exit.get_first());

            auto init = hook::pattern("40 53 48 83 EC 20 48 8B D9 E8 ? ? ? ? 80 3D ? ? ? ? 00 74 ? C6 83 98 00 00 00 01");
            shInit = safetyhook::create_inline(init.get_first(), Init);
            auto playVideo = hook::pattern("48 89 5C 24 08 57 48 83 EC 20 48 8B F9 C7 81 90 00 00 00 01 00 00 00");
            shPlayVideo = safetyhook::create_inline(playVideo.get_first(), PlayVideo);
            auto update = hook::pattern("40 53 48 83 EC 30 48 8B D9 48 8B 0D ? ? ? ? 0F 29 74 24 20");
            shUpdate = safetyhook::create_inline(update.get_first(), Update);
            auto handleMessage = hook::pattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 8B 81 90 00 00 00");
            HandleMessage = reinterpret_cast<HandleMessageFn>(handleMessage.get_first());
            auto notice = hook::pattern("40 57 48 83 EC 40 48 C7 44 24 30 FE FF FF FF 48 89 5C 24 58 48 89 74 24 60 48 8B F9 41 83 C8 FF");
            shShowSavingNotice = safetyhook::create_inline(notice.get_first(), ShowSavingNotice);
        };
    }
} Intro;

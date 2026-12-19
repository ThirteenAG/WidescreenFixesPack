module;

#include "stdafx.h"

export module Services;

import Engine;

// Without a connection to the Ubisoft services, the connection the game starts on its own at start fails while the main
// menu comes up, and the menu waits behind "The game services are not available" until OK is clicked. Nothing waits
// on that message, OK only closes it, and the main menu shows its own notice of the missing services, so it is left
// out. Only that first connection the game starts by itself is concerned: once it is done, or once a connection the
// player asked for (Premium Content, Ubisoft Club) starts, the message shows as before.
namespace Services
{
    // OnlineConnection
    constexpr ptrdiff_t nRequest = 0x1C;    // what the connection is made for
    constexpr int32_t RequestByGame[] = { 9, 16 }; // the game's own requests, not the player's

    // a step of the connection
    constexpr ptrdiff_t nStepResult = 0x1C;
    constexpr int32_t StepDone = 2;

    std::atomic<bool> bStartup{ true };
    uintptr_t pAfterPost = 0;

    bool IsByGame(uintptr_t connection)
    {
        auto request = *reinterpret_cast<int32_t*>(connection + nRequest);
        return std::ranges::contains(RequestByGame, request);
    }
}

class ServicesInit
{
public:
    ServicesInit()
    {
        WFP::onInitEventAsync() += []()
        {
            // a step of the connection has ended (rbx = the connection, rdi = the step)
            auto pattern = Engine::Pattern("8B 47 1C 85 C0 74 ? 83 F8 02 0F 85 ? ? ? ? 45 31 C9 45 31 C0 B2 01 4C 89 F1 E8");
            static auto StepHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (!Services::IsByGame(regs.rbx) || *reinterpret_cast<int32_t*>(regs.rdi + Services::nStepResult) == Services::StepDone)
                    Services::bStartup = false;
            });

            // the failed connection posts the error (0x200001A, no callback)
            pattern = Engine::Pattern("41 B9 04 00 00 00 48 8D 45 ? F2 0F 11 45 ? 45 8D 41 05 89 FA 48 89 44 24 20 E8");
            Services::pAfterPost = reinterpret_cast<uintptr_t>(pattern.get_first(31));
            static auto PostHook = safetyhook::create_mid(pattern.get_first(26), [](SafetyHookContext& regs)
            {
                if (Services::IsByGame(regs.rbx) && Services::bStartup.exchange(false))
                    regs.rip = Services::pAfterPost;
            });
        };
    }
} ServicesInit;

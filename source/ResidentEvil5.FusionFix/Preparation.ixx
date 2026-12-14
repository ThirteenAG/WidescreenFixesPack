module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Preparation;

// The item management screen (ORGANIZE, BUY, READY) before a chapter and after a continue: MAIN.StartOnReady (live) opens
// it with the cursor on READY, where the game's Back button puts it as well, so confirming repeatedly starts the game.
// READY still asks the game's question first. ITEM MANAGEMENT in the main menu is the same screen; READY only leaves it
// there, so it keeps starting on ORGANIZE.

namespace
{
    constexpr uint32_t InGame = 0x18C;       // screen: 1 when a game is running, 0 in the main menu

    // Player's part of the screen; the constructor fills it through a pointer to its player number
    constexpr ptrdiff_t PlayerNumber = 0x03; // signed byte: below 0 for a partner controlled by the game
    constexpr ptrdiff_t Remote = 0x05;       // byte: the online partner
    constexpr ptrdiff_t Cursor = 0x19;       // byte: 0 ORGANIZE, 1 BUY, 2 READY

    constexpr uint8_t CursorReady = 2;
}

export namespace Preparation
{
    void Init()
    {
        // The end of the constructor's loop over the two players (esi = screen, edi = player number)
        auto pattern = hook::pattern("83 44 24 14 01 83 C5 04 81 C7 64 0A 00 00 81 FD 98 04 00 00");
        static auto PlayerHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            static auto& startOnReady = FixSettings().Int("MAIN.StartOnReady");
            if (!startOnReady || !*reinterpret_cast<uint32_t*>(regs.esi + InGame))
                return;

            auto player = reinterpret_cast<uint8_t*>(regs.edi) - PlayerNumber;
            if (int8_t(player[PlayerNumber]) >= 0 && !player[Remote])
                player[Cursor] = CursorReady;
        });
    }
}

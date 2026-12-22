module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <dolphin/dolphin.h>
#include "Shared/Dolphin/lightsync.h"

export module LightSync;

import Game;

// Logitech LIGHTSYNC (MAIN.LightSyncRGB): the player's condition for the keyboard's lighting, with the limits of the
// game's status screen

namespace
{
    constexpr uint32_t GameplayTask = 0x80;
    constexpr uint32_t Poisoned = 0x280000;

    uint32_t Read(uint32_t address)
    {
        return powerpc::swap32(*Dolphin::Pointer<volatile uint32_t>(address));
    }

    bool IsAddress(uint32_t address)
    {
        return address >= 0x80000000 && address < 0x81700000;
    }

    void ReadCondition(DolphinLightSync::Condition& condition)
    {
        using enum DolphinLightSync::Health;

        condition.ownGame = Game::Detect();
        if (!condition.ownGame || !Game::statePointer || !Game::playerPointer)
            return;
        const auto state = Read(Game::statePointer);
        const auto player = Read(Game::playerPointer);
        if (!IsAddress(state) || !IsAddress(player) || !(Read(state + 0x58) & GameplayTask))
            return;

        const auto health = int32_t(Read(player + 0x40C));
        condition.health = health < 0 ? Dead : health < 30 ? Danger : health < 60 ? LowCaution : health < 120 ? Caution : Fine;
        condition.poisoned = (Read(player + 0x88) & Poisoned) != 0;
    }
}

export namespace LightSync
{
    void Init()
    {
        if (FixSettings().Bool("MAIN.LightSyncRGB"))
            DolphinLightSync::Start(ReadCondition);
    }
}

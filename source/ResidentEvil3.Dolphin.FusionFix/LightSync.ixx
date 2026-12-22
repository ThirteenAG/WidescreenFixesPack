module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <dolphin/dolphin.h>
#include "Shared/Dolphin/lightsync.h"

export module LightSync;

import Game;

// Logitech LIGHTSYNC (MAIN.LightSyncRGB): the player's health for the keyboard's lighting

namespace
{
    void ReadCondition(DolphinLightSync::Condition& condition)
    {
        using enum DolphinLightSync::Health;

        condition.ownGame = Game::Detect();
        if (!condition.ownGame || !Dolphin::MemoryAddrValid(Game::sPlayerHealth))
            return;

        const auto health = int16_t(powerpc::swap16(*Game::sPlayerHealth));
        const auto player = reinterpret_cast<const int8_t*>(Game::sPlayerHealth);
        condition.health = health <= 1 ? Dead : health <= 20 ? Danger : health <= 40 ? LowCaution : health <= 100 ? Caution : Fine;
        condition.poisoned = player[0x6] % 4 != 0;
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

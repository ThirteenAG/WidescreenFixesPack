module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Menu;

import Engine;

// Skip menu: the main menu shown at start continues the last save as its Continue button does. Without a save the
// main menu stays.
namespace MainMenu
{
    // CUIMenuPageLogicControllerMainMenu
    constexpr ptrdiff_t pContinueTile = 0x188;  // the Continue button
    constexpr ptrdiff_t nState = 0x220;
    constexpr int32_t StateIdle = 26;           // shown and waiting for the player
    constexpr ptrdiff_t bCanContinue = 0x224;   // there is a save, the Continue button is shown

    // What a click on a button of the page does
    void (*OnTileActivated)(uint8_t* page, void* tile) = nullptr;

    int64_t (*Update)(uint8_t* page, float timeStep) = nullptr;
    int64_t OnUpdate(uint8_t* page, float timeStep)
    {
        auto result = Update(page, timeStep);

        // Only the main menu shown at start: the saves may still be listed when it first waits for the player, so it
        // is asked again until the player picks something
        static bool bDone = false;
        static bool bIdle = false;
        if (bDone)
            return result;

        if (*reinterpret_cast<int32_t*>(page + nState) != StateIdle)
        {
            bDone = bIdle;
            return result;
        }

        bIdle = true;
        auto tile = *reinterpret_cast<void**>(page + pContinueTile);
        if (tile && page[bCanContinue])
        {
            bDone = true;
            OnTileActivated(page, tile);
        }
        return result;
    }
}

class Menu
{
public:
    Menu()
    {
        WFP::onInitEventAsync() += []()
        {
            if (!FixSettings().Bool("MAIN.SkipMenu"))
                return;

            auto pattern = Engine::Pattern("48 89 5C 24 08 57 48 83 EC 20 83 B9 20 02 00 00 1A 48 89 D7 48 89 CB 0F 85");
            MainMenu::OnTileActivated = pattern.get_first<void(uint8_t*, void*)>();

            // CUIMenuPageLogicControllerMainMenu::Update
            pattern = Engine::Pattern("53 48 83 EC 30 48 89 CB 48 8B 0D ? ? ? ? B2 01 0F 29 74 24 20 0F 28 F1 E8 ? ? ? ? 48 89 D9 0F 28 CE E8 ? ? ? ? 48 89 D9 E8");
            MainMenu::Update = Engine::ReplaceVirtual(pattern.get_first(), MainMenu::OnUpdate);
        };
    }
} Menu;

module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Menu;

import Engine;

// Skip menu: the main menu shown at start opens the campaign as its Campaign button does, and the campaign menu
// continues the last save as its Continue button does. Without a save the campaign menu stays.

namespace MainMenu
{
    // CUIMenuPageLogicControllerMainMenu
    // The Campaign button: one of two, depending on which layout of the page is shown
    constexpr ptrdiff_t pCampaignTile = 0x688;
    constexpr ptrdiff_t pCampaignTileOther = 0x6F0;
    constexpr ptrdiff_t nState = 0x860;
    constexpr int32_t StateIdle = 37;           // shown and waiting for the player

    bool bCampaignOpened = false;

    // What a click on a button of the page does
    void (*OnTileActivated)(uint8_t* page, void* tile) = nullptr;

    int64_t (*Update)(uint8_t* page, int64_t arg) = nullptr;
    int64_t OnUpdate(uint8_t* page, int64_t arg)
    {
        auto result = Update(page, arg);

        // Only the main menu shown at start: once it waits for the player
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
        auto tile = *reinterpret_cast<void**>(page + pCampaignTile);
        if (!tile)
            tile = *reinterpret_cast<void**>(page + pCampaignTileOther);
        if (tile)
        {
            bDone = true;
            bCampaignOpened = true;
            OnTileActivated(page, tile);
        }
        return result;
    }
}

namespace CampaignMenu
{
    // CUIMenuPageLogicControllerCampaignMenu
    constexpr ptrdiff_t pContinueTile = 0x688;  // the Continue button
    constexpr ptrdiff_t nState = 0x6F8;
    constexpr int32_t StateIdle = 2;            // shown and waiting for the player

    // CUIMenuTile
    constexpr ptrdiff_t nTileFlags = 0x70;
    constexpr uint8_t TileEnabled = 0x40;       // the Continue button is disabled without a save

    void (*OnTileActivated)(uint8_t* page, void* tile) = nullptr;

    int64_t (*Update)(uint8_t* page, int64_t arg) = nullptr;
    int64_t OnUpdate(uint8_t* page, int64_t arg)
    {
        auto result = Update(page, arg);

        // Only the campaign menu the main menu opened: the saves may still be listed when it first waits for the player,
        // so it is asked again until the player picks something
        static bool bDone = false;
        static bool bIdle = false;
        if (bDone || !MainMenu::bCampaignOpened)
            return result;

        if (*reinterpret_cast<int32_t*>(page + nState) != StateIdle)
        {
            bDone = bIdle;
            return result;
        }

        bIdle = true;
        auto tile = *reinterpret_cast<uint8_t**>(page + pContinueTile);
        if (tile && (tile[nTileFlags] & TileEnabled))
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

            // The Update of each page is in its table six entries before OnTileActivated

            // CUIMenuPageLogicControllerMainMenu::OnTileActivated
            auto pattern = Engine::Pattern("56 57 53 48 81 EC 40 01 00 00 48 8B 05 ? ? ? ? 48 31 E0 48 89 84 24 38 01 00 00 48 85 D2 0F 84 ? ? ? ? 48 89 D7 48 89 CE 48 8B 81 88 06 00 00 48 39 D0");
            MainMenu::OnTileActivated = pattern.get_first<void(uint8_t*, void*)>();
            auto entry = Engine::VirtualEntry(reinterpret_cast<void*>(MainMenu::OnTileActivated));
            MainMenu::Update = Engine::ReplaceVirtual(entry - 6, MainMenu::OnUpdate);

            // CUIMenuPageLogicControllerCampaignMenu::OnTileActivated
            pattern = Engine::Pattern("56 57 48 83 EC 28 48 85 D2 74 ? 48 89 CF 83 B9 F8 06 00 00 02 75 ? 48 89 D6 48 39 97 98 06 00 00");
            CampaignMenu::OnTileActivated = pattern.get_first<void(uint8_t*, void*)>();
            entry = Engine::VirtualEntry(reinterpret_cast<void*>(CampaignMenu::OnTileActivated));
            CampaignMenu::Update = Engine::ReplaceVirtual(entry - 6, CampaignMenu::OnUpdate);
        };
    }
} Menu;

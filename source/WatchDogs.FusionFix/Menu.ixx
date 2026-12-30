module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module Menu;

import Engine;

// Skip menu: the title screen goes on by itself, and the main menu continues the last save as its Continue button does.
// Without a save the main menu stays.
namespace StartMenuPage
{
    // CDriverStartMenuPage
    constexpr ptrdiff_t bLoaded = 53;       // the page's menu movie is loaded
    constexpr ptrdiff_t bReady = 208;       // the title and its "Press any key" are shown
    constexpr ptrdiff_t bNextPage = 209;    // a key was pressed, the next page is on its way

    // CDriverStartMenuPage::GotoNextPage: what a key press on the title screen does, with the input device of the player
    void (*GotoNextPage)(void* page, int64_t device) = nullptr;

    void (*Update)(uint8_t* page) = nullptr;
    void OnUpdate(uint8_t* page)
    {
        Update(page);

        // Only the title screen shown at start
        static bool bDone = false;
        if (!bDone && page[bLoaded] && page[bReady] && !page[bNextPage])
        {
            bDone = true;
            page[bNextPage] = 1;
            GotoNextPage(page, 0);
        }
    }
}

namespace MainMenuPage
{
    // CDriverMainMenuPage
    constexpr ptrdiff_t pageState = 8;
    constexpr ptrdiff_t bLoaded = 53;
    constexpr ptrdiff_t pSaveInfo = 24;     // what the profile has
    constexpr ptrdiff_t bHasSave = 248;     // ... a campaign save to continue
    constexpr ptrdiff_t bMovieReady = 256;
    constexpr ptrdiff_t bListingSaves = 259;

    uint8_t** ppMenu = nullptr;

    // CDriverMainMenuPage::OnSelectButton, 0 = Continue
    void (*OnSelectButton)(void* page, int32_t button) = nullptr;

    void (*Update)(uint8_t* page) = nullptr;
    void OnUpdate(uint8_t* page)
    {
        Update(page);

        // Save listing can finish while the page is still switching states.
        // Wait for the movie to be ready and the main menu to be idle.
        static bool bDone = false;
        static bool bListing = false;
        if (bDone)
            return;
        if (page[bListingSaves])
        {
            bListing = true;
            return;
        }

        // The movie accepts input after its opening transition. Respect the same
        // pending dialog check as the game's button handler.
        static ULONGLONG readyAt = 0;
        if (!bListing || !page[bLoaded] || !page[bMovieReady] || *reinterpret_cast<int*>(page + pageState) != 0 ||
            !*ppMenu || *reinterpret_cast<void**>(*ppMenu + 32))
        {
            readyAt = 0;
            return;
        }

        if (!readyAt)
            readyAt = GetTickCount64() + 1000;
        if (GetTickCount64() >= readyAt)
        {
            bDone = true;
            if ((*reinterpret_cast<uint8_t**>(page + pSaveInfo))[bHasSave])
                OnSelectButton(page, 0);
        }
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

            auto pattern = Engine::Pattern("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 81 EC 90 00 00 00 48 8B 01 48 8B EA 48 8B F1 FF 50 50");
            StartMenuPage::GotoNextPage = pattern.get_first<void(void*, int64_t)>();

            // Another plugin can have hooked the start of the function
            pattern = Engine::Pattern("48 8B C4 55 57 48 8D 68 D8 48 81 EC 18 01 00 00 48 89 58 08 48 89 70 E8 4C 89 60 E0 4C 89 68 D8 48 63 C2 48 8B F9");
            MainMenuPage::OnSelectButton = pattern.get_first<void(void*, int32_t)>(-9);

            pattern = Engine::Pattern("40 53 48 83 EC 30 48 8B 05 ? ? ? ? 48 8B D9 48 83 78 20 00 75 ? 66 41 83 F8 03");
            MainMenuPage::ppMenu = reinterpret_cast<uint8_t**>(pattern.get_first<uint8_t>(13) + *pattern.get_first<int32_t>(9));

            // CDriverStartMenuPage::Update
            Engine::Virtual start[] =
            {
                { Engine::Pattern("57 48 83 EC ? 48 8B F9 E8 ? ? ? ? 4C 8B 1D ? ? ? ? F2 41 0F 5A 43 28 F3 0F 5C 87").get_first(-1), 2, reinterpret_cast<void*>(StartMenuPage::OnUpdate), reinterpret_cast<void**>(&StartMenuPage::Update) },
            };
            Engine::ReplaceVirtuals(start);

            // CDriverMainMenuPage::Update
            Engine::Virtual main[] =
            {
                { Engine::Pattern("40 53 48 83 EC 30 48 8B D9 E8 ? ? ? ? 80 BB 00 01 00 00 00 75 ? 48 8B 8B D0 00 00 00").get_first(), 2, reinterpret_cast<void*>(MainMenuPage::OnUpdate), reinterpret_cast<void**>(&MainMenuPage::Update) },
            };
            Engine::ReplaceVirtuals(main);
        };
    }
} Menu;

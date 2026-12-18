module;

#include "stdafx.h"
#include "FixSettings.hpp"

export module MainMenu;

namespace SaveGameManager
{
    struct SaveSlot
    {
        uint8_t pad[0x158];
        uint64_t m_DateTime;
        uint8_t pad2[0x178 - 0x160];
    };
    static_assert(sizeof(SaveSlot) == 0x178);

    struct Manager
    {
        uint8_t pad[0x11C];
        SaveSlot* m_SaveSlotsBegin;
        SaveSlot* m_SaveSlotsEnd;
    };

    GameRef<Manager*> m_Instance;
}

namespace UIMainMenu3D
{
    enum SubState : int32_t
    {
        MAIN = 18,
        LOADING_GAME = 39,
    };

    struct Menu
    {
        void** __vftable;
        uint8_t pad[0xFC - 4];
        SubState m_SubState;
        SaveGameManager::SaveSlot* m_SaveSlotToUse;
    };

    void (*FadeInLoadingScreen)() = nullptr;

    SafetyHookInline UpdateMainHook{};
    void __stdcall UpdateMain(Menu* menu, void* input, float delta)
    {
        // Only the menu shown at start; returning to it from the game shows it as usual
        static bool bDone = false;
        if (!std::exchange(bDone, true))
        {
            // Resume, as the menu does it when there is a single save, with the save written last. Without a save the
            // menu stays, so a new game starts from it.
            SaveGameManager::SaveSlot* latest = nullptr;
            for (auto slot = SaveGameManager::m_Instance->m_SaveSlotsBegin; slot != SaveGameManager::m_Instance->m_SaveSlotsEnd; ++slot)
            {
                if (!latest || slot->m_DateTime > latest->m_DateTime)
                    latest = slot;
            }

            if (latest)
            {
                menu->m_SaveSlotToUse = latest;
                FadeInLoadingScreen();
                reinterpret_cast<void(__thiscall*)(Menu*)>(menu->__vftable[16])(menu);
                menu->m_SubState = LOADING_GAME;
                return;
            }
        }

        UpdateMainHook.stdcall(menu, input, delta);
    }
}

class MainMenu
{
public:
    MainMenu()
    {
        WFP::onInitEvent() += []()
        {
            if (!FixSettings().Bool("MAIN.SkipMenu"))
                return;

            // UIMainMenu3D::UpdateMain, Resume: the number of saves decides between the save list and loading right away
            auto pattern = hook::pattern("A1 ? ? ? ? 8B 88 20 01 00 00 2B 88 1C 01 00 00 B8 5D 41 4C AE");
            SaveGameManager::m_Instance.SetAddress(*pattern.get_first<SaveGameManager::Manager**>(1));

            // ... loading right away: the click sound, the loading screen fading in and the menu hiding
            pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? 8B 55 00 8B 42 40 8B CD FF D0 C7 85 FC 00 00 00 27 00 00 00");
            UIMainMenu3D::FadeInLoadingScreen = reinterpret_cast<decltype(UIMainMenu3D::FadeInLoadingScreen)>(injector::GetBranchDestination(pattern.get_first(5)).get<void>());

            pattern = hook::pattern("53 8B 5C 24 0C 55 8B 6C 24 0C 56 57 85 DB 0F 84 ? ? ? ? E8 ? ? ? ? 84 C0 0F 84");
            UIMainMenu3D::UpdateMainHook = safetyhook::create_inline(pattern.get_first(0), UIMainMenu3D::UpdateMain);
        };
    }
} MainMenu;

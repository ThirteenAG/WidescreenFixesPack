#include "stdafx.h"
#include "FixSettings.hpp"

import Game;
import LightSync;
import Overlay;

// The settings' runtime interface for menu hosts and editors (AsiSettings_GetApi)
ASI_SETTINGS_EXPORT(FixSettings())

#ifdef ASI_OVERLAY
#include "Shared/Dolphin/overlay.h"
// The page in the developer overlay
WFP_DOLPHIN_OVERLAY(DolphinOverlay::mailbox)
#endif

void Init()
{
    // Settings described in settings.json and stored in the plugin's .cfg, read at start-up
    FixSettings();
    asi_settings::LiveLink::Start();
    LightSync::Init();
    Overlay::Init();
    Game::Init();
}

// Dolphin can have several of these plugins. They start right here instead of at the first call of a hooked system
// function: that hook would be taken out by one plugin while another one's hook still jumps to it.
CEXP void InitializeASI()
{
    static std::once_flag flag;
    std::call_once(flag, Init);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        if (!IsUALPresent()) { std::thread(InitializeASI).detach(); }
    }
    return TRUE;
}

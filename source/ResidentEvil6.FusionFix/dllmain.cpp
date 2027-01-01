#include "stdafx.h"
#include "FixSettings.hpp"

import ComVars;
import Display;
import HUD;
import InputDrain;
import NativeMenu;

// The settings' runtime interface for menu hosts and editors (AsiSettings_GetApi)
ASI_SETTINGS_EXPORT(FixSettings())

void Init()
{
    // The game objects the modules use
    // Every module needs these: without them the fix stays off.
    auto gameMode = hook::pattern("8B 0D ? ? ? ? E8 ? ? ? ? 84 C0 75 0E");
    auto render = hook::pattern("8B 0D ? ? ? ? 6A 00 E8 ? ? ? ? EB 5E");
    auto viewports = hook::pattern("8B 0D ? ? ? ? 56 E8 ? ? ? ? 3B C5");
    auto mainLoop = hook::pattern("A8 08 74 0E 8B 0D ? ? ? ? 5F 5E 5B E9");
    auto input = hook::pattern("8B 47 0C 8B 0D ? ? ? ? 50 E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? 8B CE E8 ? ? ? ? 80 B8 04 08 00 00 00");
    pInput.SetAddress(*input.get_first<uintptr_t*>(5));
    pMainLoop.SetAddress(*mainLoop.get_first<uintptr_t*>(6));
    pGameMode.SetAddress(*gameMode.get_first<uintptr_t*>(2));
    pRender.SetAddress(*render.get_first<uintptr_t*>(2));
    pViewports.SetAddress(*viewports.get_first<uintptr_t*>(2));

    WFP::onInitEvent().executeAll();
    RE6Input::Install();
    FixSettings().RefreshAll();
    RE6Menu::Install(RE6Menu::module);
    RE6CameraMenu::Install();

    // Serve the initialized settings to editors while the game runs.
    asi_settings::LiveLink::Start();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        InitializeSystemPolicy();
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, hook::pattern("85 C0 74 CB 8B 0D"));
    });
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        RE6Menu::module = hModule;
        if (!IsUALPresent()) { InitializeASI(); }
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        WFP::onShutdownEvent().executeAll();
    }
    return TRUE;
}

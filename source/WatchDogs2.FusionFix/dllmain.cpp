#include "stdafx.h"
#include "FixSettings.hpp"

ASI_SETTINGS_EXPORT(FixSettings())

import Engine;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif
import FramePacing;
import Intro;
import Launch;
import Menu;
import Movies;
import Services;
import Wheels;

// The searches and the patches are done on threads of their own: the start of the game checks the signatures of its
// modules within a few seconds, and nothing of this is needed before the first logo
void Init()
{
    // The engine creates the game window on its own thread.
    IATHook::Replace(Engine::Module(), "USER32.dll",
        std::forward_as_tuple("CreateWindowExW", WindowStyle::CreateGameWindow));
#ifdef ASI_OVERLAY
    DeveloperOverlay::Init();
#endif
    static auto futures = WFP::onInitEventAsync().executeAllAsync();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        if (Launch::RestartWithoutAntiCheat())
            return;
        FixSettings();
        asi_settings::LiveLink::Start();
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, Engine::Pattern(Intro::pPlayVideoIntroExecute));
    });
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH && !IsUALPresent())
        InitializeASI();
    else if (reason == DLL_PROCESS_DETACH && !reserved)
        WFP::onShutdownEvent().executeAll();
    return TRUE;
}

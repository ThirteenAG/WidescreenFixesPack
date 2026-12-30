#include "stdafx.h"
#include "FixSettings.hpp"

ASI_SETTINGS_EXPORT(FixSettings())

import Engine;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif
import Intro;
import Menu;

// The searches over the engine, which is over half a gigabyte, and the patches are done on threads of their own:
// nothing of this is needed before the first logo
void Init()
{
#ifdef ASI_OVERLAY
    DeveloperOverlay::Init();
#endif
    static auto futures = WFP::onInitEventAsync().executeAllAsync();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        WindowStyle::FollowClass(L"NomadWD2");
        FixSettings();
        asi_settings::LiveLink::Start();
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, Engine::Pattern(Intro::pExecute));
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

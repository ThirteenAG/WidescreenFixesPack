#include "stdafx.h"
#include "FixSettings.hpp"

ASI_SETTINGS_EXPORT(FixSettings())

import Audio;
import Display;
import Engine;
import Intro;
import Menu;
import Mouse;
import Movies;
import Simulation;

void Init()
{
    WFP::onInitEvent().executeAll();
    static auto futures = WFP::onInitEventAsync().executeAllAsync();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        WindowStyle::FollowClass(L"Watch_Dogs");
        FixSettings();
        asi_settings::LiveLink::Start();
        // The engine's code is unpacked when it loads: CPlayVideoIntro::Start
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, Engine::Pattern("40 53 48 81 EC D0 00 00 00 48 8B D9 48 8B 0D ? ? ? ? E8 ? ? ? ? 84 C0 0F 84 ? ? ? ? 48 8B 0D ? ? ? ? 45 33 D2 4C 8D 05"));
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

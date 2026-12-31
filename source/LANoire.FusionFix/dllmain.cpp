#include "stdafx.h"
#include "FixSettings.hpp"

ASI_SETTINGS_EXPORT(FixSettings())

import Intro;
import MainMenu;
import Mouse;
import Interrogation;

void Init()
{
    WFP::onInitEvent().executeAll();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        WindowStyle::FollowClass(L"L.A. Noire");
        FixSettings();
        asi_settings::LiveLink::Start();
        // The code is unpacked after start: UIMainMenu3D::UpdateMain
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, hook::pattern("53 8B 5C 24 0C 55 8B 6C 24 0C 56 57 85 DB 0F 84 ? ? ? ? E8 ? ? ? ? 84 C0 0F 84"));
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

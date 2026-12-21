#include "stdafx.h"
#include "FixSettings.hpp"

#ifdef ASI_OVERLAY
import DevOverlay;
#endif

ASI_SETTINGS_EXPORT(FixSettings())

import AudioSync;
import Cutscenes;
import Minimap;

void Init()
{
#ifdef ASI_OVERLAY
    InitDeveloperOverlay();
#endif
    if (FixSettings().Bool("MAIN.SkipIntro"))
    {
        // CLoadingScreens::InitUpdateIntroMovie: the Rockstar Games logo movie counts as not loaded, so the intro ends
        // on its next update and the legal screen follows, as when the game starts without the movie
        auto pattern = hook::pattern("E8 ? ? ? ? 84 C0 74 41 48 8B 05 ? ? ? ? F3 0F 10 0D ? ? ? ? C6 80 AB 00 00 00 01");
        injector::WriteMemory<uint8_t>(pattern.get_first(7), 0xEB, true);

        // CLoadingScreens::SetupLegalPage: the legal page is never put on the loading screen movie (Page < 0 instead of
        // Page < 1), so it cannot come back over the loading screens
        pattern = hook::pattern("83 F9 01 0F 8D ? ? ? ? 48 89 5C 24 08 57 48 81 EC A0 00 00 00 83 3D ? ? ? ? 01");
        injector::WriteMemory<uint8_t>(pattern.get_first(2), 0, true);

        // CLoadingScreens::ms_LegalPageWait: the legal context stays for 15 seconds; the loading screens now follow
        // right away
        pattern = hook::pattern("48 8D 0D ? ? ? ? F3 48 0F 2A C8 48 63 05 ? ? ? ? 66 0F 6E 04 81");
        injector::WriteMemory<int32_t>(injector::ReadRelativeOffset(pattern.get_first(3)).as_int(), 0, true);
    }

    WFP::onInitEvent().executeAll();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        FixSettings();
        asi_settings::LiveLink::Start();
        // The code is unpacked after start: CLoadingScreens::InitUpdateIntroMovie
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, hook::pattern("E8 ? ? ? ? 84 C0 74 41 48 8B 05 ? ? ? ? F3 0F 10 0D ? ? ? ? C6 80 AB 00 00 00 01"));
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

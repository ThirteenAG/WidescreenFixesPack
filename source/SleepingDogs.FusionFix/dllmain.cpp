#include "stdafx.h"
#include "FixSettings.hpp"
#include "windowed.hpp"

ASI_SETTINGS_EXPORT(FixSettings())

import Engine;
import Camera;
import Cutscenes;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif
import Display;
import Filtering;
import Gamepad;
import Hud;
import Intro;
import Menu;
import Mouse;

void Init()
{
    // The game's picture has the size of its window in pixels, on any screen
    WindowedModeWrapper::EnableDpiAwareness();

    Engine::Init();
    WFP::onInitEvent().executeAll();
#ifdef ASI_OVERLAY
    DeveloperOverlay::Init();
#endif
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        FixSettings();
        asi_settings::LiveLink::Start();
        CallbackHandler::RegisterCallback(Init, hook::pattern("48 89 5C 24 08 57 48 83 EC 50 8B F9"));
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

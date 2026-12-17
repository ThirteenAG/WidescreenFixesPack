#include "stdafx.h"
#include "FixSettings.hpp"

import Camera;
import System;
import Movies;
import Bosses;
import FrameRate;
import LightSync;
import Graphics;
import AimWalk;
import Controls;
import MenuKeys;
import Preparation;
import KnifeParry;
import Menu;
import ResponsiveMenus;
import SplitScreen;
import Hud;
import Cutscenes;
import Overlay;
import ButtonIcons;

// The settings' runtime interface for menu hosts and editors (AsiSettings_GetApi)
ASI_SETTINGS_EXPORT(FixSettings())

void Init()
{
    // Settings described in settings.json and stored in the plugin's .cfg; FusionFixHub changes them while the game
    // runs through the live link
    FixSettings();
    asi_settings::LiveLink::Start();

    Camera::Init();
    System::Init();
    Movies::Init();
    Bosses::Register();
    FrameRate::Register();
    WFP::onInitEvent().executeAll();
    LightSync::Init();
    Graphics::Init();
    AimWalk::Init();
    Controls::Init();
    MenuKeys::Init();
    Preparation::Init();
    KnifeParry::Init();
    Menu::Init();
    ResponsiveMenus::Init();
    SplitScreen::Init();
    Hud::Init();
    Cutscenes::Init();
    ButtonIcons::Init();
    Overlay::Init();
}

CEXP void InitializeASI()
{
    std::call_once(CallbackHandler::flag, []()
    {
        CallbackHandler::RegisterCallbackAtGetSystemTimeAsFileTime(Init, hook::pattern("E8 ? ? ? ? 83 BE ? ? ? ? ? 8B C7"));
    });
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        if (!IsUALPresent()) { InitializeASI(); }
    }
    return TRUE;
}

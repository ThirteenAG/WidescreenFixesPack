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
import GroundMoves;
import Controls;
import MenuKeys;
import Preparation;
import GameSetup;
import KnifeParry;
import Menu;
import ResponsiveMenus;
import SplitScreen;
import Hud;
import Cutscenes;
import Overlay;
import ButtonIcons;
import InputMessage;

// The settings' runtime interface for menu hosts and editors (AsiSettings_GetApi)
ASI_SETTINGS_EXPORT(FixSettings())

// The Games for Windows Live release (the game in Launcher.exe, with xlive.dll) is an older build than the one the fix
// is made for: much of the code it changes isn't there, so the game would stop at startup without a window. The
// player is told which version is needed and the game closes.
bool IsSupportedVersion()
{
    return !hook::pattern("83 EC 0C 55 56 8B F1 8B 46 10 33 ED 3B C5 0F 8C").empty();
}

void Init()
{
    if (!IsSupportedVersion())
    {
        MessageBoxW(nullptr,
            L"This version of Resident Evil 5 is not supported by Fusion Fix.\n\n"
            L"Fusion Fix requires the current Steam release of Resident Evil 5 Gold Edition (re5dx9.exe). "
            L"The older Games for Windows Live release is not supported.\n\n"
            L"The game will now close.",
            L"Resident Evil 5 Fusion Fix", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
        ExitProcess(0);
    }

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
    GroundMoves::Init();
    Controls::Init();
    MenuKeys::Init();
    Preparation::Init();
    GameSetup::Init();
    KnifeParry::Init();
    Menu::Init();
    ResponsiveMenus::Init();
    SplitScreen::Init();
    Hud::Init();
    Cutscenes::Init();
    ButtonIcons::Init();
    InputMessage::Init();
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

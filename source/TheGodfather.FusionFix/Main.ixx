module;

#include <stdafx.h>
#include "FloatingPoint.hpp"
#include <d3d9.h>
#include "FixSettings.hpp"


export module Main;

import VertexTransform;

import Window;
import HudAspect;
import HudPatches;

import ComVars;
import Timing;
import Cinematics;
import Camera;
import Intro;
import ControllerCamera;
import Focus;
import Vibration;
import HudModels;
import Updates;
import Movies;
import Input;
import Mouse;
import NativeMenu;
import Overlay;
import ControllerIcons;
import VideoModes;
import Paths;
import DebugMenu;

class Main
{
public:
    Main()
    {
        WFP::onInitEvent() += []()
        {
            GodfatherVideoModes::Init();
            GodfatherPaths::Init();
            GodfatherMenu::Init();
            GodfatherIntro::Init();
            GodfatherUpdates::Init();
            onResChange() += GodfatherHudPatches::UpdateScreen;
            GodfatherWindow::resized = [](int width, int height)
            {
                onResChange().executeAll(width, height);
            };
            GodfatherWindow::quit = GodfatherUpdates::Exit;
            GodfatherWindow::Init(Screen.nWidth, Screen.nHeight);
            GodfatherTiming::Init();
            GodfatherFocus::Init();
            GodfatherCinematics::Init();
            GodfatherMovies::Init();
            GodfatherOverlay::Install();
            GodfatherCamera::Init();
            if constexpr (WFP::DeveloperOverlay)
                GodfatherDebug::Init();
            GodfatherIcons::Init();
            GodfatherControllerCamera::Init();
            GodfatherMouse::Init();
            GodfatherVibration::Init();

            GodfatherHudPatches::Install();
            asi_settings::LiveLink::Start();
        };
    }
} Main;

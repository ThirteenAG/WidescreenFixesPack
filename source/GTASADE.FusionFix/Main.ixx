module;

#include "stdafx.h"

export module Main;

import Settings;
import Startup;
import Save;
import Hud;
import Window;
import Input;
import Camera;
import CameraProfiles;
import Weather;
import Timecycle;
import PostEffects;
import Renderer;
import World;
import Audio;
import FieldOfView;
import Updates;

namespace
{
    SafetyHookInline initialiseHook;
    bool Initialise()
    {
        const auto result = initialiseHook.ccall<bool>();
        if (result)
            WFP::onGameInitEvent().executeAll();
        return result;
    }
}

export void InitFusionFix()
{
    ReadSettings();
    WFP::onInitEvent().executeAll();
    initialiseHook = safetyhook::create_inline(hook::pattern("41 55 41 56 48 83 EC 38 48 89 5C 24 50 45 33 ED 48 89 74 24 60 48 89 7C").get_first(), Initialise);
    // CGame::Process, rather than CCamera::Process (which also runs in loads).
    static auto processHook = safetyhook::create_mid(hook::pattern("E8 ? ? ? ? E8 ? ? ? ? 48 63 05 ? ? ? ? 48 8D 3D").get_first(), [](SafetyHookContext&)
    {
        WFP::onGameProcessEvent().executeAll();
    });
}


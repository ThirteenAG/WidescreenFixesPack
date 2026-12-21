module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/CursorConfinement.hpp"
#include "RawMouse.hpp"

export module Main;

import ComVars;
import DisplayModes;
import Video;
import Focus;
import ButtonIcons;
import Hud;
import Menu;
import Updates;
import Cutscene;
import Camera;
import Overlay;
import Input;
import Window;
import ScreenPatches;
import Geography;
import Shadows;
import FrameRate;


class Main
{
public:
    Main()
    {
        WFP::onInitEvent() += []()
        {
            WindowedModeWrapper::EnableDpiAwareness();
            BindLiveValue("MAIN.FOVFactor", GameplayCamera::FOVFactor);
            BindLiveValue("MAIN.GamepadCameraSpeed", BullyInput::CameraSpeed);
            BindLiveValue("MAIN.GamepadDeadzone", BullyInput::Deadzone);
            BindLiveValue("MAIN.GamepadIcons", BullyIcons::Selected);
            BindLiveValue("MAIN.PauseOnFocusLoss", BullyFocus::PauseOnFocusLoss);
            asi_settings::LiveLink::Start();
            BullyMenu::Init();
            BullyUpdates::Install();
            auto updateRawMouse = []() { BullyRawMouse::Enabled = FixSettings().Get("MAIN.RawInputMouse") == "1"; };
            updateRawMouse();
            FixSettings().OnChange("MAIN.RawInputMouse", updateRawMouse);
            BullyRawMouse::Install();
            MessagePumpGuard::Install(GetModuleHandleW(nullptr));
            DisplayModes::Init();
            CursorConfinement::SetEnabled(FixSettings().Bool("MAIN.ConfineCursor"));
            FixSettings().OnChange("MAIN.ConfineCursor", []()
            {
                CursorConfinement::SetEnabled(FixSettings().Bool("MAIN.ConfineCursor"));
            });
            BullyWindow::Install(FixSettings().Int("MAIN.WindowMode"));
            BullyFocus::Install();
            BullyVideo::Install();
            BullyIcons::Install();
            BullyInput::Install();
            BullyMenu::UsingPad = BullyInput::UsingPad;
            BullyMenu::PadHelp = BullyInput::HelpPressed;
            BullyMenu::BlocksInput = []()
            {
                return BullyOverlay::BlocksInput() || (BullyWindow::Window && GetForegroundWindow() != BullyWindow::Window);
            };
            if (FixSettings().Bool("MAIN.SkipIntro"))
            {
                // Jump over the logo movie call and its two arguments (push 2; push ecx; mov ecx, eax; call edx)
                auto logos = hook::pattern("8B 0D ? ? ? ? 8B 10 8B 52 04 6A 02 51 8B C8 FF D2 C6 05 ? ? ? ? 00");
                injector::WriteMemory<uint16_t>(logos.get_first<uint16_t>(11), 0x05EB, true);
            }


            ScreenPatches::Install();
            BullyGeography::Install();
            BullyShadows::Install(FixSettings().Int("GRAPHICS.ShadowResolution"));
            GameplayCamera::Install();
            BullyFrameRate::Init();
            BullyOverlay::Debug::Init();
        };
    }
} Main;

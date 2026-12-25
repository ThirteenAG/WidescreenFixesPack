module;

#include "stdafx.h"
#include "Shared/NFS/PortRumble.hpp"

export module Vibration;

import ComVars;
import Input;

class Vibration
{
public:
    Vibration()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("BF ? ? ? ? BE 02 00 00 00 55 E8 ? ? ? ? 83 C7 30 4E 75 F4");
            NFSPortRumble::Ports.SetAddress(*pattern.get_first<std::array<NFSPortRumble::Port, 2>*>(1));

            NFSPortRumble::KeepWheelForcesOffPads(Input::IsXidiPad);

            WFP::onGameProcessEvent() += []()
            {
                bool driving = nGameState == GameStateRacing && !GameFlowManager::IsPaused() && hWnd == GetForegroundWindow() && Input::UsingGamepad();
                NFSPortRumble::Frame(driving, driving ? Input::PadSlot() : -1, false);
            };
            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                NFSPortRumble::Message(msg, wParam);
            };
        };
    }
} VibrationModule;

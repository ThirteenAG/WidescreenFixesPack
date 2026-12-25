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
            auto pattern = hook::pattern("BD ? ? ? ? 32 DB 8D 75 D8 BF 02 00 00 00");
            NFSPortRumble::Ports.SetAddress(reinterpret_cast<std::array<NFSPortRumble::Port, 2>*>(*pattern.get_first<uintptr_t>(1) - offsetof(NFSPortRumble::Rumbler, strength)));

            NFSPortRumble::KeepWheelForcesOffPads(Input::IsXidiPad);

            WFP::onGameProcessEvent() += []()
            {
                bool driving = nGameState == GameStateRacing && !GameFlowManager::IsPaused() && hWnd == GetForegroundWindow() && Input::UsingGamepad();
                NFSPortRumble::Frame(driving, driving ? Input::PadSlot() : -1, true);
            };
            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                NFSPortRumble::Message(msg, wParam);
            };
        };
    }
} VibrationModule;

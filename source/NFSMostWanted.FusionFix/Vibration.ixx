module;

#include "stdafx.h"
#include "Shared/NFS/Feedback.hpp"

export module Vibration;

import ComVars;
import Input;

namespace
{
    constexpr int FeedbackCollision = 14;

    GameRef<uintptr_t> FrontendDatabase;

    // The game's own Rumble option of the first player
    bool RumbleOption()
    {
        return *reinterpret_cast<uint8_t*>(*reinterpret_cast<uintptr_t*>(FrontendDatabase + 16) + 132) != 0;
    }

    void Frame()
    {
        bool driving = nGameState == GameStateRacing && !GameFlowManager::IsPaused() && hWnd == GetForegroundWindow() &&
            Input::UsingGamepad() && RumbleOption();
        NFSFeedback::Frame(driving, driving ? Input::PadSlot() : -1);
    }
}

class Vibration
{
public:
    Vibration()
    {
        WFP::onInitEvent() += []()
        {
            auto& game = NFSFeedback::Game;
            auto pattern = hook::pattern("8B 49 04 85 C9 74 05 E9 ? ? ? ? 33 C0 C2 08 00");
            game.GetSurfaceAttribute = reinterpret_cast<decltype(game.GetSurfaceAttribute)>(pattern.get_first());

            // The player's collision handler looks the bodies up
            pattern = hook::pattern("8B 43 3C 85 C0 56 8B F1 0F 84 ? ? ? ? 8B 0D ? ? ? ? 50 A1 ? ? ? ? 8D 14 C8 52 50 E8");
            game.BodyCount.SetAddress(*pattern.get_first<uint32_t*>(16));
            game.Bodies.SetAddress(*pattern.get_first<NFSFeedback::BodyNode**>(22));
            game.FindNode = reinterpret_cast<decltype(game.FindNode)>(injector::GetBranchDestination(pattern.get_first(31)).as_int());

            pattern = hook::pattern("8D 44 24 04 50 8B CE E8 ? ? ? ? 84 C0 74 ? 8B 4C 24 04 8B 11 FF 92 BC 00 00 00");
            game.FindVehicle = reinterpret_cast<decltype(game.FindVehicle)>(injector::GetBranchDestination(pattern.get_first(7)).as_int());
            game.IsPad = Input::IsXidiPad;

            pattern = hook::pattern("8B 41 1C 85 C0 7C ? 8B 0D");
            FrontendDatabase.SetAddress(*pattern.get_first<uintptr_t*>(9));

            pattern = hook::pattern("C7 07 ? ? ? ? 8D 7E 34 C6 44 24 20 01 C7 06");
            auto wheelPattern = hook::pattern("C7 06 ? ? ? ? C6 46 1C 00 C6 46 1D 01");
            NFSFeedback::Install(*pattern.get_first<uintptr_t*>(2), FeedbackCollision, *wheelPattern.get_first<uintptr_t*>(2));

            WFP::onGameProcessEvent() += Frame;
            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                NFSFeedback::Message(msg, wParam);
            };
        };
    }
} VibrationModule;

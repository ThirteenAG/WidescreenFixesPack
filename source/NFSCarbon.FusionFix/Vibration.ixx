module;

#include "stdafx.h"
#include "Shared/NFS/Feedback.hpp"

export module Vibration;

import ComVars;
import Input;

namespace
{
    constexpr int FeedbackCollision = 17;

    GameRef<uintptr_t> FrontendManager;

    // The game's own Rumble option of the first player
    bool RumbleOption()
    {
        auto profiles = *reinterpret_cast<uintptr_t**>(FrontendManager + 0xD4);
        return *reinterpret_cast<uint8_t*>(profiles[0] + 0x2427C) != 0;
    }

    // The controller settings show the Rumble option only for the controller names the game knows
    SafetyHookInline shHasRumble{};
    bool __fastcall HasRumble(uint8_t* device, void* edx)
    {
        return Input::IsXidiPad(*reinterpret_cast<int*>(device + 0x24)) || shHasRumble.unsafe_fastcall<bool>(device, edx);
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
            auto pattern = hook::pattern("8B 09 85 C9 74 05 E9 ? ? ? ? 33 C0 C2 08 00");
            game.GetSurfaceAttribute = reinterpret_cast<decltype(game.GetSurfaceAttribute)>(pattern.get_first());

            // The player's collision handler looks the bodies up
            pattern = hook::pattern("8B 43 3C 85 C0 56 8B F1 0F 84 ? ? ? ? 8B 0D ? ? ? ? 50 A1 ? ? ? ? 8D 14 C8 52 50 E8");
            game.BodyCount.SetAddress(*pattern.get_first<uint32_t*>(16));
            game.Bodies.SetAddress(*pattern.get_first<NFSFeedback::BodyNode**>(22));
            game.FindNode = reinterpret_cast<decltype(game.FindNode)>(injector::GetBranchDestination(pattern.get_first(31)).as_int());

            pattern = hook::pattern("8D 44 24 04 50 8B CE E8 ? ? ? ? 84 C0 74 ? 8B 4C 24 04 8B 11 FF 92 D0 00 00 00");
            game.FindVehicle = reinterpret_cast<decltype(game.FindVehicle)>(injector::GetBranchDestination(pattern.get_first(7)).as_int());
            game.IsPad = [](IDirectInputDevice8A* device) { return Input::IsXidiPad(device); };

            pattern = hook::pattern("8B 0D ? ? ? ? 6A 00 0F 95 C3 E8 ? ? ? ? 8B 4C 24 0C 6B C9 2C 88 9C 08 7C 42 02 00");
            FrontendManager.SetAddress(*pattern.get_first<uintptr_t*>(2));

            pattern = hook::pattern("8B 41 24 8B 04 85 ? ? ? ? 85 C0 74 ? 8D 48 04 85 C9 74 ? 05 14 01 00 00 85 C0 74 ? 50 E8");
            shHasRumble = safetyhook::create_inline(pattern.get_first(), HasRumble);

            // Changing the option asks for a force feedback device instead: the same question as for showing it
            pattern = hook::pattern("83 BF DC 00 00 00 03 0F 85 ? ? ? ? 85 C9 0F 84 ? ? ? ? 8B 11 FF 52 08 84 C0");
            injector::WriteMemory<uint8_t>(pattern.get_first(25), 0x18, true);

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

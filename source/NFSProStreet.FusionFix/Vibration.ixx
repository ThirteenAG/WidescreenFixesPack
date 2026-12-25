module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include "Shared/NFS/Feedback.hpp"

export module Vibration;

import ComVars;
import Input;

namespace
{
    enum FeedbackFunction
    {
        FeedbackTireSkid = 7,
        FeedbackTireSlip = 8,
        FeedbackDriftSkid = 16,
        FeedbackShockAbsorber = 18,
        FeedbackCollision = 19,
    };

    constexpr uint32_t SurfaceDriftSkid = 0x35A8EADA;
    constexpr uint32_t SurfaceShockThreshold = 0xE289A6B0;
    constexpr uint32_t SurfaceShockScale = 0x2D1022A0;

    // Where a value is between two others, 0..1
    float Ramp(float value, float from, float to)
    {
        return to - from <= 0.000001f ? 0.0f : std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    }

    template<uint32_t attribute>
    void UpdateSurface(NFSFeedback::Surface surface, const void* road, float value)
    {
        NFSFeedback::PlayerEffects.UpdateSurface(surface, value, [road](int index)
        {
            return NFSFeedback::Game.GetSurfaceAttribute(road, attribute, index);
        });
    }

    // Strongest at the slip angle with the most grip, and weaker with less load on the tire
    void __fastcall UpdateTireSkid(void*, void*, const void* road, float angle, float range, float optimum, float load)
    {
        float skid = angle < optimum ? Ramp(angle, range, optimum) : 1.0f - Ramp(angle, optimum, range + optimum);
        UpdateSurface<NFSFeedback::SurfaceTireSkid>(NFSFeedback::Surface::TireSkid, road, std::pow(skid, (1.0f - load) * 2.0f) * load);
    }

    // Negative for locked wheels
    void __fastcall UpdateTireSlip(void*, void*, const void* road, float slip, float optimum)
    {
        float value = slip < -0.75f ? 1.0f : slip > optimum ? Ramp(slip, optimum, 2.0f) * 0.5f : 0.0f;
        UpdateSurface<NFSFeedback::SurfaceTireSlip>(NFSFeedback::Surface::TireSlip, road, value);
    }

    void __fastcall UpdateDriftSkid(void*, void*, const void* road, float angle, float range, float optimum)
    {
        constexpr float WideAngle = 0.785385f;      // 45 degrees
        constexpr float WidestAngle = 0.959915f;    // 55 degrees
        float slide = angle > std::numbers::pi_v<float> / 2.0f ? std::numbers::pi_v<float> - angle : std::fabs(angle);
        float value = Ramp(slide, WideAngle, WidestAngle);
        if (slide < optimum)
            value = Ramp(slide, range, optimum) * 0.7f;
        else if (slide < WideAngle)
            value = (1.0f - Ramp(slide, optimum, range + optimum)) * 0.7f + 0.1f;
        UpdateSurface<SurfaceDriftSkid>(NFSFeedback::Surface::TireSkid, road, value);
    }

    // The left motor for the wheels on the left, the right one for the others
    void __fastcall UpdateShockAbsorber(void*, void*, int wheel, float speed, const void* road)
    {
        auto attribute = [road](uint32_t name)
        {
            auto value = reinterpret_cast<const float*>(NFSFeedback::Game.GetSurfaceAttribute(road, name, 0));
            return value ? *value : 0.0f;
        };
        if (speed > attribute(SurfaceShockThreshold))
            NFSFeedback::PlayerEffects.UpdateShockAbsorber((wheel & 1) != 0, attribute(SurfaceShockScale) * speed);
    }

    // The game reports collisions with the world and the ground only
    void __fastcall ReportCollision(void*, void*, const NFSFeedback::CollisionInfo* info, bool isFirst, NFSFeedback::Vector)
    {
        NFSFeedback::ReportCollision(nullptr, nullptr, info, isFirst);
    }

    void Frame()
    {
        static const int& vibration = FixSettings().Int("MAIN.Vibration");
        bool driving = vibration && IsRacing() && !GameFlowManager::IsPaused() && hWnd == GetForegroundWindow() && Input::UsingGamepad();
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
            game.IsPad = Input::IsXidiPad;

            // The player's collision handler looks the bodies up. It leaves out the collisions without the console's
            // option for vibration, unless the game's test variable is set.
            pattern = hook::pattern("8B 43 3C 85 C0 55 56 57 8B F1 0F 84 ? ? ? ? 8B 0D ? ? ? ? 50 A1 ? ? ? ? 8D 14 C8 52 50 E8");
            game.BodyCount.SetAddress(*pattern.get_first<uint32_t*>(18));
            game.Bodies.SetAddress(*pattern.get_first<NFSFeedback::BodyNode**>(24));
            game.FindNode = reinterpret_cast<decltype(game.FindNode)>(injector::GetBranchDestination(pattern.get_first(33)).as_int());
            auto handler = reinterpret_cast<uintptr_t>(pattern.get_first());
            auto forced = hook::range_pattern(handler, handler + 0x80, "83 3D ? ? ? ? 00 75 0A 80 78 1D 00");
            injector::WriteMemory<int>(*forced.get_first<int*>(2), 1, true);

            pattern = hook::pattern("C7 07 ? ? ? ? 8D 7E 34 C6 44 24 ? 01 C7 06");
            auto wheelPattern = hook::pattern("C7 06 ? ? ? ? C6 46 1C 00 C6 46 1D 01");
            auto functions = *pattern.get_first<uintptr_t*>(2);
            NFSFeedback::InstallCommon(functions, *wheelPattern.get_first<uintptr_t*>(2));
            NFSFeedback::Replace(functions, FeedbackTireSkid, UpdateTireSkid);
            NFSFeedback::Replace(functions, FeedbackTireSlip, UpdateTireSlip);
            NFSFeedback::Replace(functions, FeedbackDriftSkid, UpdateDriftSkid);
            NFSFeedback::Replace(functions, FeedbackShockAbsorber, UpdateShockAbsorber);
            NFSFeedback::Replace(functions, FeedbackCollision, ReportCollision);

            WFP::onGameProcessEvent() += Frame;
            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                NFSFeedback::Message(msg, wParam);
            };
        };
    }
} VibrationModule;

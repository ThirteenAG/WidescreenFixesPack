module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/NFS/Feedback.hpp"

export module Vibration;

import ComVars;
import Input;

namespace
{
    constexpr int FeedbackCollision = 19;

    // Functions of the game's controllers
    constexpr int DeviceHasVibration = 6;
    constexpr int DeviceStartVibration = 7;
    constexpr int DeviceStopVibration = 8;

    void (__thiscall* ReportWheelCollision)(int* self, const NFSFeedback::CollisionInfo* info, bool isFirst, NFSFeedback::Vector acceleration) = nullptr;

    // The impact speed decides the strength
    float CollisionStrength(const NFSFeedback::CollisionInfo* info, bool isFirst)
    {
        auto body = NFSFeedback::FindBody(isFirst ? info->firstBody : info->secondBody);
        if (!body)
            return 0.0f;

        auto velocity = NFSFeedback::GetVelocity(body);
        auto& contact = isFirst ? info->firstContact : info->secondContact;
        auto& otherContact = isFirst ? info->secondContact : info->firstContact;
        float impact = (velocity - contact).Length();
        switch (NFSVibration::CollisionWith(info->with))
        {
            case NFSVibration::CollisionWith::Object:
            {
                auto otherBody = NFSFeedback::FindBody(isFirst ? info->secondBody : info->firstBody);
                void* vehicle = nullptr;
                if (impact < 5.0f)
                {
                    // Side by side with another car
                    bool sameWay = otherBody && NFSFeedback::Game.FindVehicle(otherBody, &vehicle) &&
                        contact.Dot(otherContact) > 0.1f * contact.Length() * otherContact.Length();
                    impact = sameWay ? std::max(contact.Length(), otherContact.Length()) * 0.25f : 0.0f;
                    if (impact <= 5.0f)
                    {
                        float speed = velocity.Length();
                        bool moving = speed > 2.0f && otherBody && (NFSFeedback::GetVelocity(otherBody) - contact).Length() > 2.0f;
                        return moving ? std::clamp((speed - 20.0f) / 30.0f, 0.0f, 1.0f) * 0.75f : 0.0f;
                    }
                }
                return (impact - 5.0f) * 0.05f;
            }
            case NFSVibration::CollisionWith::World:
                return impact / 30.0f;
            case NFSVibration::CollisionWith::Ground:
                return (impact - 1.0f) / 3.0f;
        }
        return 0.0f;
    }

    // Wheels get the game's own effect
    void __fastcall ReportCollision(int* self, void*, const NFSFeedback::CollisionInfo* info, bool isFirst, NFSFeedback::Vector acceleration)
    {
        if (NFSFeedback::IsWheel(self[-2]))
            ReportWheelCollision(self, info, isFirst, acceleration);
        else if (NFSFeedback::PlayerEffects.Enabled())
            NFSFeedback::PlayerEffects.Collide(CollisionStrength(info, isFirst));
    }

    // The game has a Vibration option, but shows it only for the controllers it can vibrate
    bool (__thiscall* HasVibration)(int* self) = nullptr;
    bool __fastcall HasVibrationHook(int* self, void*)
    {
        return HasVibration(self) || Input::IsXidiPad(self[9]);
    }

    // The option's sample when it's switched on
    float SampleTime = 0.0f;

    void __fastcall StartSample(void*, void*)
    {
        SampleTime = 0.5f;
    }

    void __fastcall StopSample(void*, void*)
    {
        SampleTime = 0.0f;
    }

    // The game itself stops the effects with its Vibration option
    void Frame()
    {
        static auto lastFrame = NFSFeedback::Clock::now();
        auto now = NFSFeedback::Clock::now();
        SampleTime -= std::chrono::duration<float>(now - lastFrame).count();
        lastFrame = now;
        if (SampleTime > 0.0f && hWnd == GetForegroundWindow() && Input::UsingGamepad())
        {
            NFSFeedback::PlayerMotors.Set(Input::PadSlot(), 1.0f, 1.0f);
            return;
        }

        bool driving = !GameFlowManager::IsPaused() && hWnd == GetForegroundWindow() && Input::UsingGamepad();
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
            auto pattern = GetPattern("8B 09 85 C9 74 05 E9 ? ? ? ? 33 C0 C2 08 00");
            game.GetSurfaceAttribute = reinterpret_cast<decltype(game.GetSurfaceAttribute)>(pattern.get_first());
            game.IsPad = Input::IsXidiPad;
            game.VelocityFunction = 24;
            game.GetWheelDevice = [](uintptr_t manager, int index) -> IDirectInputDevice8A*
            {
                auto devices = index >= 0 && index < 4 ? *reinterpret_cast<uintptr_t*>(manager + 0x70) : 0;
                auto device = devices ? reinterpret_cast<uintptr_t*>(devices + 0x0C)[index] : 0;
                return device ? *reinterpret_cast<IDirectInputDevice8A**>(device + 4) : nullptr;
            };

            // The player's collision handler looks the bodies up
            pattern = GetPattern("24 07 3C 01 75 29 8B 56 4C 85 D2 74 22 A1 ? ? ? ? 8B 0D ? ? ? ? 52 8D 0C C8 51 50 E8");
            game.Bodies.SetAddress(*pattern.get_first<NFSFeedback::BodyNode**>(14));
            game.BodyCount.SetAddress(*pattern.get_first<uint32_t*>(20));
            game.FindNode = reinterpret_cast<decltype(game.FindNode)>(injector::GetBranchDestination(pattern.get_first(30)).as_int());
            pattern = GetPattern("E8 ? ? ? ? 84 C0 74 ? 8B 74 24 ? 8B 16 8B 82 EC 00 00 00 8B CE FF D0 84 C0 75");
            game.FindVehicle = reinterpret_cast<decltype(game.FindVehicle)>(injector::GetBranchDestination(pattern.get_first()).as_int());

            pattern = GetPattern("C7 07 ? ? ? ? 8D 7E 34 C6 44 24 ? 01 C7 06");
            auto wheelPattern = GetPattern("C7 06 ? ? ? ? 88 5E 1C C6 46 1D 01");
            auto functions = *pattern.get_first<uintptr_t*>(2);
            NFSFeedback::InstallCommon(functions, *wheelPattern.get_first<uintptr_t*>(2));
            NFSFeedback::Replace(functions, NFSFeedback::FeedbackRoadNoise,
                NFSFeedback::UpdateSurface<NFSFeedback::Surface::RoadNoise, NFSFeedback::SurfaceRoadNoise>);
            ReportWheelCollision = reinterpret_cast<decltype(ReportWheelCollision)>(functions[FeedbackCollision]);
            NFSFeedback::Replace(functions, FeedbackCollision, ReportCollision);

            auto deviceFunctions = *pattern.get_first<uintptr_t*>(16);
            HasVibration = reinterpret_cast<decltype(HasVibration)>(deviceFunctions[DeviceHasVibration]);
            NFSFeedback::Replace(deviceFunctions, DeviceHasVibration, HasVibrationHook);
            NFSFeedback::Replace(deviceFunctions, DeviceStartVibration, StartSample);
            NFSFeedback::Replace(deviceFunctions, DeviceStopVibration, StopSample);

            WFP::onGameProcessEvent() += Frame;
            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                NFSFeedback::Message(msg, wParam);
            };
        };
    }
} VibrationModule;

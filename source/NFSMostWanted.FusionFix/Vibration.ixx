module;

#include "stdafx.h"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <chrono>
#include "Shared/NFS/Vibration.hpp"

export module Vibration;

import ComVars;
import Input;

// The game reports its vibration effects to the controller through an interface with empty functions on PC. They are
// filled in here. Force feedback wheels have an interface of their own, and the game takes every device with force
// feedback for a wheel: pads are taken out of it, or they get the forces of a steering wheel instead.
namespace
{
    using namespace NFSVibration;

    enum FeedbackFunction
    {
        FeedbackPause = 1,
        FeedbackResume = 2,
        FeedbackReset = 3,
        FeedbackBeginUpdate = 4,
        FeedbackRoadNoise = 6,
        FeedbackTireSkid = 7,
        FeedbackTireSlip = 8,
        FeedbackShiftPotential = 10,
        FeedbackNitrous = 11,
        FeedbackEngineBlown = 12,
        FeedbackShifting = 13,
        FeedbackCollision = 14,
    };

    constexpr int WheelIsConnected = 3;

    // Attributes of a road surface: arrays of effects
    constexpr uint32_t SurfaceRoadNoise = 0xBA1297DA;
    constexpr uint32_t SurfaceTireSkid = 0x0C149044;
    constexpr uint32_t SurfaceTireSlip = 0x8FD11D27;

    struct CollisionInfo
    {
        uint8_t field_0[28];
        int32_t with : 3;
        uint8_t field_20[28];
        uint32_t firstBody;     // handles
        uint8_t field_40[12];
        uint32_t secondBody;
        Vector firstContact;
        float field_5C;
        Vector secondContact;
    };
    static_assert(offsetof(CollisionInfo, firstBody) == 60);
    static_assert(offsetof(CollisionInfo, secondBody) == 76);
    static_assert(offsetof(CollisionInfo, firstContact) == 80);
    static_assert(offsetof(CollisionInfo, secondContact) == 96);

    struct BodyNode
    {
        uint32_t handle;
        void* body;
    };

    using Clock = std::chrono::steady_clock;

    Effects PlayerEffects;
    Motors PlayerMotors;
    bool Allowed = false;
    Clock::time_point LastUpdate = {};

    GameRef<BodyNode*> Bodies;
    GameRef<uint32_t> BodyCount;
    GameRef<uintptr_t> FrontendDatabase;
    BodyNode* (__cdecl* FindNode)(BodyNode* begin, BodyNode* end, uint32_t handle) = nullptr;
    bool (__thiscall* FindVehicle)(void* body, void** vehicle) = nullptr;
    const SurfaceEffect* (__thiscall* GetSurfaceAttribute)(const void* surface, uint32_t attribute, uint32_t index) = nullptr;
    void (__thiscall* StopWheelEffects)(void* self) = nullptr;
    GameRef<uintptr_t> WheelManager;

    void* FindBody(uint32_t handle)
    {
        auto node = handle ? FindNode(Bodies, Bodies + BodyCount, handle) : nullptr;
        return node ? node->body : nullptr;
    }

    Vector GetVelocity(void* body)
    {
        Vector velocity = {};
        (*reinterpret_cast<void(__thiscall***)(void*, Vector*)>(body))[26](body, &velocity);
        return velocity;
    }

    // The game's own Rumble option of the first player
    bool RumbleOption()
    {
        return *reinterpret_cast<uint8_t*>(*reinterpret_cast<uintptr_t*>(FrontendDatabase + 16) + 132) != 0;
    }

    // A device with force feedback that isn't a pad
    bool IsWheel(int index)
    {
        auto device = WheelManager ? *reinterpret_cast<IDirectInputDevice8A**>(WheelManager + 0x4470 + index * 4) : nullptr;
        return device && !Input::IsXidiPad(device);
    }

    bool __fastcall IsWheelConnected(int* self, void*)
    {
        return IsWheel(self[6]);
    }

    void StopWheel(int* self)
    {
        if (IsWheel(self[-2]))
            StopWheelEffects(self);
    }

    void __fastcall Pause(int* self, void*)
    {
        StopWheel(self);
        PlayerEffects.Pause();
    }

    void __fastcall Resume(void*, void*)
    {
        if (Allowed)
            PlayerEffects.Resume();
    }

    void __fastcall Reset(int* self, void*)
    {
        StopWheel(self);
        PlayerEffects.Reset();
    }

    void __fastcall BeginUpdate(void*, void*)
    {
        LastUpdate = Clock::now();
        PlayerEffects.BeginUpdate();
    }

    template<Surface surface, uint32_t attribute>
    void __fastcall UpdateSurface(void*, void*, bool frontWheel, const void* road, float value)
    {
        if (surface == Surface::TireSkid && frontWheel)
            value *= 0.25f;
        PlayerEffects.UpdateSurface(surface, value, [road](int index) { return GetSurfaceAttribute(road, attribute, index); });
    }

    void __fastcall UpdateShiftPotential(void*, void*, int potential)
    {
        PlayerEffects.UpdateShiftPotential(potential);
    }

    void __fastcall UpdateNitrous(void*, void*, bool active, float)
    {
        PlayerEffects.UpdateNitrous(active);
    }

    void __fastcall UpdateEngineBlown(void*, void*, bool blown)
    {
        PlayerEffects.UpdateEngineBlown(blown);
    }

    void __fastcall UpdateShifting(void*, void*, bool active)
    {
        PlayerEffects.UpdateShifting(active);
    }

    void __fastcall ReportCollision(void*, void*, const CollisionInfo* info, bool isFirst)
    {
        if (!PlayerEffects.Enabled())
            return;

        auto body = FindBody(isFirst ? info->firstBody : info->secondBody);
        auto otherBody = FindBody(isFirst ? info->secondBody : info->firstBody);
        if (!body)
            return;

        void* vehicle = nullptr;
        CollisionSide own{ GetVelocity(body), isFirst ? info->firstContact : info->secondContact };
        CollisionSide other{ otherBody ? GetVelocity(otherBody) : Vector{}, isFirst ? info->secondContact : info->firstContact };
        PlayerEffects.ReportCollision(CollisionWith(info->with), own, other, otherBody != nullptr,
            otherBody && FindVehicle(otherBody, &vehicle), info->firstContact);
    }

    void Stop()
    {
        Allowed = false;
        PlayerEffects.Pause();
        PlayerMotors.Stop();
    }

    // Once per frame. The motors stop with everything that stops the driving, even if the game doesn't say so.
    void Frame()
    {
        static Clock::time_point lastFrame = Clock::now();
        auto now = Clock::now();
        float seconds = std::chrono::duration<float>(now - lastFrame).count();
        lastFrame = now;

        Allowed = nGameState == GameStateRacing && !GameFlowManager::IsPaused() && hWnd == GetForegroundWindow() &&
            Input::UsingGamepad() && Input::PadSlot() >= 0 && RumbleOption();
        if (!Allowed || now - LastUpdate > std::chrono::milliseconds(250))
            PlayerEffects.Pause();

        PlayerEffects.Run(seconds);
        if (PlayerEffects.Enabled())
            PlayerMotors.Set(Input::PadSlot(), PlayerEffects.Left(), PlayerEffects.Right());
        else
            PlayerMotors.Stop();
    }
}

class Vibration
{
public:
    Vibration()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("C7 07 ? ? ? ? 8D 7E 34 C6 44 24 20 01 C7 06");
            auto functions = *pattern.get_first<uintptr_t*>(2);
            StopWheelEffects = reinterpret_cast<decltype(StopWheelEffects)>(functions[FeedbackPause]);

            pattern = hook::pattern("8B 49 04 85 C9 74 05 E9 ? ? ? ? 33 C0 C2 08 00");
            GetSurfaceAttribute = reinterpret_cast<decltype(GetSurfaceAttribute)>(pattern.get_first());

            // The player's collision handler looks the bodies up
            pattern = hook::pattern("8B 43 3C 85 C0 56 8B F1 0F 84 ? ? ? ? 8B 0D ? ? ? ? 50 A1 ? ? ? ? 8D 14 C8 52 50 E8");
            BodyCount.SetAddress(*pattern.get_first<uint32_t*>(16));
            Bodies.SetAddress(*pattern.get_first<BodyNode**>(22));
            FindNode = reinterpret_cast<decltype(FindNode)>(injector::GetBranchDestination(pattern.get_first(31)).as_int());

            pattern = hook::pattern("8D 44 24 04 50 8B CE E8 ? ? ? ? 84 C0 74 ? 8B 4C 24 04 8B 11 FF 92 BC 00 00 00");
            FindVehicle = reinterpret_cast<decltype(FindVehicle)>(injector::GetBranchDestination(pattern.get_first(7)).as_int());

            pattern = hook::pattern("8B 41 1C 85 C0 7C ? 8B 0D");
            FrontendDatabase.SetAddress(*pattern.get_first<uintptr_t*>(9));

            pattern = hook::pattern("C7 06 ? ? ? ? C6 46 1C 00 C6 46 1D 01");
            auto wheelFunctions = *pattern.get_first<uintptr_t*>(2);
            WheelManager.SetAddress(*reinterpret_cast<uintptr_t**>(wheelFunctions[WheelIsConnected] + 4));
            injector::WriteMemory(&wheelFunctions[WheelIsConnected], IsWheelConnected, true);

            auto replace = [functions](FeedbackFunction index, auto function)
            {
                injector::WriteMemory(&functions[index], function, true);
            };
            replace(FeedbackPause, Pause);
            replace(FeedbackResume, Resume);
            replace(FeedbackReset, Reset);
            replace(FeedbackBeginUpdate, BeginUpdate);
            replace(FeedbackRoadNoise, UpdateSurface<Surface::RoadNoise, SurfaceRoadNoise>);
            replace(FeedbackTireSkid, UpdateSurface<Surface::TireSkid, SurfaceTireSkid>);
            replace(FeedbackTireSlip, UpdateSurface<Surface::TireSlip, SurfaceTireSlip>);
            replace(FeedbackShiftPotential, UpdateShiftPotential);
            replace(FeedbackNitrous, UpdateNitrous);
            replace(FeedbackEngineBlown, UpdateEngineBlown);
            replace(FeedbackShifting, UpdateShifting);
            replace(FeedbackCollision, ReportCollision);

            WFP::onGameProcessEvent() += Frame;
            onWindowMessage() += [](HWND, UINT msg, WPARAM wParam, LPARAM)
            {
                if (msg == WM_CLOSE || msg == WM_DESTROY || (msg == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE))
                    Stop();
            };
        };
    }
} VibrationModule;

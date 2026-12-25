#pragma once
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <chrono>
#include "Shared/NFS/Vibration.hpp"

// The game reports its vibration effects to the controller through an interface with empty functions on PC. They are
// filled in here. Force feedback wheels have an interface of their own, and the game takes every device with force
// feedback for a wheel: pads are taken out of it, or they get the forces of a steering wheel instead.
namespace NFSFeedback
{
    using namespace NFSVibration;
    using Clock = std::chrono::steady_clock;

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

    // What the effects need from the game
    struct GameFunctions
    {
        GameRef<BodyNode*> Bodies;
        GameRef<uint32_t> BodyCount;
        BodyNode* (__cdecl* FindNode)(BodyNode* begin, BodyNode* end, uint32_t handle) = nullptr;
        bool (__thiscall* FindVehicle)(void* body, void** vehicle) = nullptr;
        const SurfaceEffect* (__thiscall* GetSurfaceAttribute)(const void* surface, uint32_t attribute, uint32_t index) = nullptr;
        bool (*IsPad)(IDirectInputDevice8A* device) = nullptr;
        void (__thiscall* StopWheelEffects)(void* self) = nullptr;
        GameRef<uintptr_t> WheelManager;
        IDirectInputDevice8A* (*GetWheelDevice)(uintptr_t manager, int index) = [](uintptr_t manager, int index)
        {
            return *reinterpret_cast<IDirectInputDevice8A**>(manager + 0x4470 + index * 4);
        };
        int VelocityFunction = 26;
    };

    inline GameFunctions Game;
    inline Effects PlayerEffects;
    inline Motors PlayerMotors;
    inline bool Allowed = false;
    inline Clock::time_point LastUpdate = {};

    inline void* FindBody(uint32_t handle)
    {
        auto node = handle ? Game.FindNode(Game.Bodies, Game.Bodies + Game.BodyCount, handle) : nullptr;
        return node ? node->body : nullptr;
    }

    inline Vector GetVelocity(void* body)
    {
        Vector velocity = {};
        (*reinterpret_cast<void(__thiscall***)(void*, Vector*)>(body))[Game.VelocityFunction](body, &velocity);
        return velocity;
    }

    // A device with force feedback that isn't a pad
    inline bool IsWheel(int index)
    {
        auto device = Game.WheelManager ? Game.GetWheelDevice(Game.WheelManager, index) : nullptr;
        return device && !Game.IsPad(device);
    }

    inline bool __fastcall IsWheelConnected(int* self, void*)
    {
        return IsWheel(self[6]);
    }

    inline void StopWheel(int* self)
    {
        if (IsWheel(self[-2]))
            Game.StopWheelEffects(self);
    }

    inline void __fastcall Pause(int* self, void*)
    {
        StopWheel(self);
        PlayerEffects.Pause();
    }

    inline void __fastcall Resume(void*, void*)
    {
        if (Allowed)
            PlayerEffects.Resume();
    }

    inline void __fastcall Reset(int* self, void*)
    {
        StopWheel(self);
        PlayerEffects.Reset();
    }

    inline void __fastcall BeginUpdate(void*, void*)
    {
        LastUpdate = Clock::now();
        PlayerEffects.BeginUpdate();
    }

    template<Surface surface, uint32_t attribute>
    void __fastcall UpdateSurface(void*, void*, bool frontWheel, const void* road, float value)
    {
        if (surface == Surface::TireSkid && frontWheel)
            value *= 0.25f;
        PlayerEffects.UpdateSurface(surface, value, [road](int index) { return Game.GetSurfaceAttribute(road, attribute, index); });
    }

    inline void __fastcall UpdateShiftPotential(void*, void*, int potential)
    {
        PlayerEffects.UpdateShiftPotential(potential);
    }

    inline void __fastcall UpdateNitrous(void*, void*, bool active, float)
    {
        PlayerEffects.UpdateNitrous(active);
    }

    inline void __fastcall UpdateEngineBlown(void*, void*, bool blown)
    {
        PlayerEffects.UpdateEngineBlown(blown);
    }

    inline void __fastcall UpdateShifting(void*, void*, bool active)
    {
        PlayerEffects.UpdateShifting(active);
    }

    inline void __fastcall ReportCollision(void*, void*, const CollisionInfo* info, bool isFirst)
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
        auto with = CollisionWith(info->with);
        PlayerEffects.ReportCollision(with, own, other, otherBody != nullptr,
            with == CollisionWith::Object && otherBody && Game.FindVehicle(otherBody, &vehicle), info->firstContact);
    }

    inline void Stop()
    {
        Allowed = false;
        PlayerEffects.Pause();
        PlayerMotors.Stop();
    }

    // Once per frame, with whether the player is driving with a pad now and the XInput slot of the pad. The motors stop
    // with everything that stops the driving, even if the game doesn't say so.
    inline void Frame(bool driving, int pad)
    {
        static Clock::time_point lastFrame = Clock::now();
        auto now = Clock::now();
        float seconds = std::chrono::duration<float>(now - lastFrame).count();
        lastFrame = now;

        Allowed = driving && pad >= 0;
        if (!Allowed || now - LastUpdate > std::chrono::milliseconds(250))
            PlayerEffects.Pause();

        PlayerEffects.Run(seconds);
        if (PlayerEffects.Enabled())
            PlayerMotors.Set(pad, PlayerEffects.Left(), PlayerEffects.Right());
        else
            PlayerMotors.Stop();
    }

    // The window messages that stop the motors
    inline void Message(UINT msg, WPARAM wParam)
    {
        if (msg == WM_CLOSE || msg == WM_DESTROY || (msg == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE))
            Stop();
    }

    template<typename Function>
    void Replace(uintptr_t* functions, int index, Function function)
    {
        injector::WriteMemory(&functions[index], function, true);
    }

    // Fills in what all of the games have in the feedback interface
    inline void InstallCommon(uintptr_t* functions, uintptr_t* wheelFunctions)
    {
        Game.StopWheelEffects = reinterpret_cast<decltype(Game.StopWheelEffects)>(functions[FeedbackPause]);
        Game.WheelManager.SetAddress(*reinterpret_cast<uintptr_t**>(wheelFunctions[WheelIsConnected] + 4));
        Replace(wheelFunctions, WheelIsConnected, IsWheelConnected);

        Replace(functions, FeedbackPause, Pause);
        Replace(functions, FeedbackResume, Resume);
        Replace(functions, FeedbackReset, Reset);
        Replace(functions, FeedbackBeginUpdate, BeginUpdate);
        Replace(functions, FeedbackNitrous, UpdateNitrous);
    }

    // The interface of Most Wanted and Carbon. The position of the collision function differs between them.
    inline void Install(uintptr_t* functions, int collisionFunction, uintptr_t* wheelFunctions)
    {
        InstallCommon(functions, wheelFunctions);
        Replace(functions, FeedbackRoadNoise, UpdateSurface<Surface::RoadNoise, SurfaceRoadNoise>);
        Replace(functions, FeedbackTireSkid, UpdateSurface<Surface::TireSkid, SurfaceTireSkid>);
        Replace(functions, FeedbackTireSlip, UpdateSurface<Surface::TireSlip, SurfaceTireSlip>);
        Replace(functions, FeedbackShiftPotential, UpdateShiftPotential);
        Replace(functions, FeedbackEngineBlown, UpdateEngineBlown);
        Replace(functions, FeedbackShifting, UpdateShifting);
        Replace(functions, collisionFunction, ReportCollision);
    }
}

module;

#include "stdafx.h"
#include "overlay/Debug.hpp"
#include <cmath>
#include <intrin.h>
#include <mutex>
#include <optional>

export module DebugMenu;

import ComVars;

// Debug builds: the free camera (Ctrl+B) and the debug menu's world controls.
//
// The camera manager copies the running camera into its game camera each frame, adds collision and shake, and the
// renderer draws with that game camera. The free camera replaces the game camera's matrix after that update; the
// running cameras keep going untouched, so Ctrl+B back returns to them without a jump. The matrix rows are right, up
// and forward, then the position; y is up.
//
// The time of day is a clock in milliseconds on the renderer's time-of-day object, set through the call the mission
// scripts use; stopping the clock turns its update off as the scripts do. Rain is switched on the same object, as
// the time-of-day script does. The flow manager keeps a stack of time scales; the bottom one is the game's normal
// speed and the game's own slow motion is pushed on top of it. The player is moved with the game's own teleport,
// which fades out, streams the world in and fades back in.
export namespace ScarfaceDebug
{
    struct Row
    {
        float x, y, z, w;
    };

    struct Matrix
    {
        Row x, y, z, p;
    };

    struct Vector3
    {
        float x, y, z;
    };

    uint8_t** Renderer = nullptr;
    uint8_t** Flow = nullptr;
    void** Teleporter = nullptr;
    void (__cdecl* SetTime)(int hour, int minute, int second) = nullptr;
    void (__cdecl* EnableClock)(bool enable) = nullptr;
    char (__fastcall* SetRain)(void* timeOfDay, void* edx, bool rain) = nullptr;
    int (__fastcall* Teleport)(void* manager, void* edx, const Vector3* position, const Vector3* direction,
        const Vector3* velocity, bool flag, bool withoutFadeIn) = nullptr;
    SafetyHookInline UpdateHook;

    // Changes from the menu (overlay thread), made after the camera update on the game's thread
    std::mutex PendingMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    std::optional<float> PendingHours;
    std::optional<bool> PendingClockStop;
    std::optional<bool> PendingRain;
    std::atomic<float> Speed{ 1.0f };
    std::atomic<float> Hours{ 0.0f };
    std::atomic_bool Raining{ false };
    std::atomic_bool ClockStopped{ false };
    bool ClockWasOn = true;

    asi_debug::Vector ToDebug(const Row& row) { return { row.x, row.y, row.z }; }
    Row FromDebug(const asi_debug::Vector& v, float w) { return { v.x, v.y, v.z, w }; }

    uint8_t* TimeOfDay()
    {
        return *Renderer ? *reinterpret_cast<uint8_t**>(*Renderer + 28) : nullptr;
    }

    asi_debug::Vector PlayerPosition()
    {
        const auto position = reinterpret_cast<const float*>(static_cast<uint8_t*>(MainCharacter.get()) + 100);
        return { position[0], position[1], position[2] };
    }

    void ApplyPending(const asi_debug::Vector& forward)
    {
        std::lock_guard lock(PendingMutex);
        if (PendingTeleport && MainCharacter.get() && *Teleporter)
        {
            // Facing along the view, level
            asi_debug::Vector facing{ forward.x, 0.0f, forward.z };
            facing = facing.Length() > 0.001f ? facing.Normalized() : asi_debug::Vector{ 0.0f, 0.0f, 1.0f };
            const Vector3 position{ PendingTeleport->x, PendingTeleport->y, PendingTeleport->z };
            const Vector3 direction{ facing.x, facing.y, facing.z };
            const Vector3 velocity{};
            Teleport(*Teleporter, nullptr, &position, &direction, &velocity, false, false);
        }
        PendingTeleport.reset();

        if (auto clock = TimeOfDay())
        {
            if (PendingHours)
            {
                const int seconds = std::clamp(int(std::lround(*PendingHours * 3600.0f)), 0, 24 * 3600 - 1);
                SetTime(seconds / 3600, seconds / 60 % 60, seconds % 60);
            }
            if (PendingClockStop && *PendingClockStop != ClockStopped)
            {
                // The scripts turn the clock off too; give back what it was
                if (*PendingClockStop)
                    ClockWasOn = clock[64] != 0;
                EnableClock(*PendingClockStop ? false : ClockWasOn);
                ClockStopped = *PendingClockStop;
            }
            if (PendingRain)
                SetRain(clock, nullptr, *PendingRain);
            Hours = float(*reinterpret_cast<uint32_t*>(clock + 48)) / 3600000.0f;
            Raining = clock[68] != 0;
        }
        PendingHours.reset();
        PendingClockStop.reset();
        PendingRain.reset();

        // The bottom of the time scale stack: held while not 1, back to 1 once
        static float applied = 1.0f;
        const float speed = Speed.load();
        if (*Flow && (speed != 1.0f || applied != 1.0f))
            *reinterpret_cast<float*>(*Flow + 84) = speed;
        applied = speed;
    }

    void Fly(uint8_t* manager)
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        auto camera = *reinterpret_cast<uint8_t**>(manager + 176);
        if (!camera)
            return;
        auto methods = *reinterpret_cast<void***>(camera);
        auto view = reinterpret_cast<const Matrix*(__thiscall*)(void*)>(methods[16])(camera);
        ApplyPending(ToDebug(view->z));

        // A new player (a loaded game) ends the flight: the camera would be where the last one was
        static void* lastPlayer = nullptr;
        if (MainCharacter.get() != lastPlayer)
        {
            lastPlayer = MainCharacter.get();
            asi_debug::FreeCamera::Set(false);
        }

        // How the game's rows relate to the world's up and to each other, kept from the game's own view
        static float upSign = 1.0f, handedness = 1.0f;
        const asi_debug::Vector worldUp{ 0.0f, 1.0f, 0.0f };
        auto position = ToDebug(view->p);
        auto forward = ToDebug(view->z).Normalized();
        auto up = worldUp;
        if (!asi_debug::FreeCamera::Active())
        {
            const auto rowUp = ToDebug(view->y);
            if (std::fabs(rowUp.Dot(worldUp)) > 0.2f)
                upSign = rowUp.Dot(worldUp) > 0.0f ? 1.0f : -1.0f;
            const auto x = ToDebug(view->x);
            handedness = x.Dot(rowUp.Cross(forward)) < 0.0f ? -1.0f : 1.0f;
            if (std::fabs(forward.Dot(worldUp)) < 0.9f)
                asi_debug::FreeCamera::rightHanded = forward.Cross(worldUp).Dot(x) > 0.0f;
        }
        constexpr float degrees = 57.29578f;
        const float gameFov = *reinterpret_cast<float*>(camera + 16);
        float fov = gameFov * degrees;
        if (!asi_debug::FreeCamera::Update(dt, position, forward, up, &fov))
            return;
        const auto y = up.Normalized() * upSign;
        const auto x = y.Cross(forward) * handedness;
        Matrix matrix = *view;
        matrix.x = FromDebug(x, view->x.w);
        matrix.y = FromDebug(y, view->y.w);
        matrix.z = FromDebug(forward, view->z.w);
        matrix.p = FromDebug(position, view->p.w);
        reinterpret_cast<void(__thiscall*)(void*, const Matrix*)>(methods[25])(camera, &matrix);
        if (fov / degrees != gameFov)
            reinterpret_cast<void(__thiscall*)(void*, float, float)>(methods[7])(camera, fov / degrees, 1.0f);
    }

    void __fastcall Update(uint8_t* manager, void*, void* time)
    {
        UpdateHook.unsafe_thiscall<void>(manager, time);
        alignas(16) uint8_t state[512];
        _fxsave(state);
        Fly(manager);
        _fxrstor(state);
    }

    void Init()
    {
        // The camera manager's update after the simulation: the running camera into the game camera, collision, shake
        UpdateHook = safetyhook::create_inline(hook::pattern("83 EC 18 56 8B F1 80 BE FE 00 00 00 00 57 74 05 8B 7E 30").get_first(), Update);

        MainCharacter.SetAddress(*hook::pattern("A1 ? ? ? ? 85 C0 74 50").get_first<void**>(1));
        // The renderer's time of day: the scripts' setters for the clock and for its update
        SetTime = hook::pattern("53 8B 5C 24 08 85 DB 56 57 7C 09 83 FB 18 7F 09 8B F3").get_first<void(__cdecl)(int, int, int)>();
        auto enable = hook::pattern("A1 ? ? ? ? 8B 48 1C 8A 54 24 04 88 51 40 C3");
        EnableClock = enable.get_first<void(__cdecl)(bool)>();
        Renderer = *enable.get_first<uint8_t**>(1);
        // The time of day's rain switch (starts the change to or from the rainy look)
        SetRain = hook::pattern("8A 44 24 04 3A 41 44 74 2B 33 D2 3A C2 89 51 5C").get_first<char(__fastcall)(void*, void*, bool)>();
        // The scripts' time scale push, for the flow manager
        Flow = *hook::pattern("8B 44 24 0C 8B 48 04 56 8B 35 ? ? ? ? 51 E8 ? ? ? ? D9 1C 24 8B CE E8").get_first<uint8_t**>(10);
        // The scripts' teleport of the player, for the teleport manager and its call
        Teleporter = *hook::pattern("6A 00 50 8D 4C 24 10 51 8B 0D ? ? ? ? 8D 54 24 20 52 8D 44 24 30 50 E8").get_first<void**>(10);
        Teleport = hook::pattern("53 56 8B F1 80 BE 90 00 00 00 00 BB 01 00 00 00 74 5E")
            .get_first<int(__fastcall)(void*, void*, const Vector3*, const Vector3*, const Vector3*, bool, bool)>();

        asi_debug::FreeCamera::speed = 10.0f;
        asi_debug::FreeCamera::maxSpeed = 200.0f;
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                if (!MainCharacter.get())
                    return false;
                position = PlayerPosition();
                return true;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
        asi_debug::Menu::SetTime({
            []() { return Hours.load(); },
            [](float hours)
            {
                std::lock_guard lock(PendingMutex);
                PendingHours = hours;
            },
            []() { return ClockStopped.load(); },
            [](bool stopped)
            {
                std::lock_guard lock(PendingMutex);
                PendingClockStop = stopped;
            } });
        asi_debug::Menu::SetWeather({
            { "Clear", "Rain" },
            []() { return Raining.load() ? 1 : 0; },
            [](int index)
            {
                std::lock_guard lock(PendingMutex);
                PendingRain = index == 1;
            } });
        asi_debug::Menu::SetSpeed({
            []() { return Speed.load(); },
            [](float speed) { Speed = speed; } });
    }
}

module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "overlay/Debug.hpp"
#include <cmath>
#include <mutex>
#include <optional>

export module DebugMenu;

import ComVars;
import FreeCamera;

// Debug builds: the free camera (Ctrl+B) and the debug menu's world controls.
//
// The free camera replaces the camera's world matrix the frame is drawn with, after the game's camera (and the fix's
// mouse view) made it; the game's camera itself keeps running untouched, so Ctrl+B back returns to it without a jump.
// The matrix rows are right, up and forward, then the position; the world's y axis points down.
//
// The clock counts 1/60 s from midnight (a day is 5184000); scripts set it, the world update advances it. The rain
// amount (0..1) blends the lighting towards its rainy sets; scripts set it through the game's own setter.
export namespace TrueCrimeDebug
{
    using TrueCrimeFreeCamera::Transform;
    using TrueCrimeFreeCamera::Vector;

    inline constexpr int DayLength = 5184000;
    inline GameRef<int> Clock;
    inline GameRef<float> RainAmount;
    inline float (__stdcall* SetRain)(float) = nullptr;
    inline SafetyHookMid ViewHook;

    // Changes from the menu (overlay thread), made at the view hook on the game's thread
    inline std::mutex PendingMutex;
    inline std::optional<asi_debug::Vector> PendingTeleport;
    inline std::optional<int> PendingClock;
    inline std::optional<float> PendingRain;
    inline std::atomic_bool ClockFrozen{ false };
    inline int FrozenClock = 0;

    inline asi_debug::Vector ToDebug(const Vector& v) { return { v.x, v.y, v.z }; }
    inline Vector FromDebug(const asi_debug::Vector& v) { return { v.x, v.y, v.z }; }

    // The player on foot: its own transform is its place in the world (in a car it hangs off the car)
    inline uint8_t* PlayerOnFoot()
    {
        auto player = PlayerObject.get();
        if (!player || GameMode.get() >= 2 || *reinterpret_cast<void**>(player + 88))
            return nullptr;
        return player;
    }

    inline void ApplyPending()
    {
        std::lock_guard lock(PendingMutex);
        if (PendingTeleport)
        {
            if (auto player = PlayerOnFoot())
                reinterpret_cast<Transform*>(player + 16)->p = FromDebug(*PendingTeleport);
            PendingTeleport.reset();
        }
        if (PendingClock)
        {
            Clock = *PendingClock;
            FrozenClock = *PendingClock;
            PendingClock.reset();
        }
        if (PendingRain)
        {
            SetRain(*PendingRain);
            PendingRain.reset();
        }
        if (ClockFrozen)
            Clock = FrozenClock;
        else
            FrozenClock = Clock;
    }

    inline void View(Transform& view)
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        ApplyPending();

        // A new level (a new player) ends the flight: the camera would be where the last level was
        static uint8_t* lastPlayer = nullptr;
        if (PlayerObject.get() != lastPlayer)
        {
            lastPlayer = PlayerObject.get();
            asi_debug::FreeCamera::Set(false);
        }

        // How the game's rows relate to the world's up and to each other, kept from the game's own view
        static float upSign = 1.0f, handedness = 1.0f;
        const asi_debug::Vector worldUp{ 0.0f, -1.0f, 0.0f };
        auto position = ToDebug(view.p);
        auto forward = ToDebug(view.z).Normalized();
        auto up = worldUp;
        if (!asi_debug::FreeCamera::Active())
        {
            const auto rowUp = ToDebug(view.y);
            if (std::fabs(rowUp.Dot(worldUp)) > 0.2f)
                upSign = rowUp.Dot(worldUp) > 0.0f ? 1.0f : -1.0f;
            const auto x = ToDebug(view.x);
            handedness = x.Dot(rowUp.Cross(forward)) < 0.0f ? -1.0f : 1.0f;
            if (std::fabs(forward.Dot(worldUp)) < 0.9f)
                asi_debug::FreeCamera::rightHanded = forward.Cross(worldUp).Dot(x) > 0.0f;
        }
        if (!asi_debug::FreeCamera::Update(dt, position, forward, up))
            return;
        const auto y = up.Normalized() * upSign;
        const auto x = y.Cross(forward) * handedness;
        view.x = FromDebug(x);
        view.y = FromDebug(y);
        view.z = FromDebug(forward);
        view.p = FromDebug(position);
    }

    inline void Init()
    {
        // The frame's view: the current camera's world matrix, then handed to the renderer
        ViewHook = safetyhook::create_mid(TrueCrimeFreeCamera::ViewSite, [](SafetyHookContext& context)
        {
            View(*reinterpret_cast<Transform*>(context.eax));
        });

        // The world update advancing the clock: clock = (clock + rate) % day
        Clock.SetAddress(*hook::pattern("33 D2 B9 00 1A 4F 00 F7 F1 89 15").get_first<int*>(11));
        // A new game's reset: rain amount and the other weather amount to 0 through their setters
        auto reset = hook::pattern("C6 05 ? ? ? ? 01 E8 ? ? ? ? DD D8 57 E8");
        const auto rain = injector::GetBranchDestination(reset.get_first(7)).as_int();
        SetRain = reinterpret_cast<decltype(SetRain)>(rain);
        // The setter ends storing the clamped amount: ..., [amount] / ret 4
        RainAmount.SetAddress(*hook::range_pattern(rain, rain + 0x40, "C2 04 00").get_first<float*>(-4));

        asi_debug::FreeCamera::speed = 10.0f;
        asi_debug::FreeCamera::maxSpeed = 200.0f;
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                auto player = PlayerOnFoot();
                if (player)
                {
                    Transform world{};
                    TrueCrimeFreeCamera::WorldMatrix(player, nullptr, &world);
                    position = ToDebug(world.p);
                }
                return player != nullptr;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
        asi_debug::Menu::SetTime({
            []() { return float(Clock.get()) * 24.0f / float(DayLength); },
            [](float hours)
            {
                std::lock_guard lock(PendingMutex);
                PendingClock = std::clamp(int(std::lround(hours / 24.0f * float(DayLength))) % DayLength, 0, DayLength - 1);
            },
            []() { return ClockFrozen.load(); },
            [](bool frozen) { ClockFrozen = frozen; } });
        asi_debug::Menu::SetWeather({
            { "Dry", "Rain" },
            []() { return RainAmount.get() > 0.5f ? 1 : 0; },
            [](int index)
            {
                std::lock_guard lock(PendingMutex);
                PendingRain = index == 1 ? 1.0f : 0.0f;
            } });
    }
}

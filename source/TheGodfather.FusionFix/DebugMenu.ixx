module;

#include <stdafx.h>
#include "overlay/Debug.hpp"
#include "FloatingPoint.hpp"
#include <cmath>
#include <mutex>
#include <optional>

export module DebugMenu;

import ComVars;

// Debug builds: the free camera (Ctrl+B) and the debug menu's world controls.
//
// The camera manager builds each view's world matrix from the camera's position and angles, then hands it to the
// view; the free camera replaces that matrix for the first view. The game's cameras keep running untouched, so Ctrl+B
// back returns to them without a jump. The matrix rows are right, up and forward, then the position; y is up.
//
// The time of day is a start time (year, day, hour, minute, second) plus the time passed since it, in 1/1200 s; the
// menu sets it through the same call as the mission scripts. The game timer's scale multiplies the world's step; the
// game sets it for its own slow motion. The player is moved through the game's teleport, as a respawn does.
export namespace GodfatherDebug
{
    struct Row
    {
        float x, y, z, w;
    };

    struct Matrix
    {
        Row x, y, z, p;
    };

    struct Time
    {
        int year, day, hour, minute, second;
    };

    void** Players = nullptr;
    void** TimeOfDay = nullptr;
    void (__fastcall* GetTime)(void* manager, void* edx, Time* time) = nullptr;
    void (__fastcall* SetTime)(void* manager, void* edx, int year, int day, int hour, int minute, int second) = nullptr;
    void (__fastcall* TeleportPlayer)(void* player, void* edx, const Matrix* matrix, bool flag) = nullptr;
    SafetyHookMid ViewHook;

    // Changes from the menu (overlay thread), made at the view hook on the game's thread
    std::mutex PendingMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    std::optional<float> PendingHours;
    std::atomic_bool ClockFrozen{ false };
    std::atomic<float> Speed{ 1.0f };
    std::atomic<float> Hours{ -1.0f };
    uint32_t FrozenElapsed = 0;

    asi_debug::Vector ToDebug(const Row& row) { return { row.x, row.y, row.z }; }
    Row FromDebug(const asi_debug::Vector& v, float w) { return { v.x, v.y, v.z, w }; }

    // The first player in the game's list (the list holds a member inside the player)
    uint8_t* Player()
    {
        if (!*Players)
            return nullptr;
        auto entry = *static_cast<uint8_t**>(static_cast<void**>(*Players)[1]);
        return entry ? entry - 0x13F0 : nullptr;
    }

    Matrix& PlayerMatrix(uint8_t* player)
    {
        return *reinterpret_cast<Matrix*>(*reinterpret_cast<uint8_t**>(player + 100) + 16);
    }

    uint32_t& Elapsed(void* manager)
    {
        return *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(manager) + 0x68);
    }

    void ApplyPending()
    {
        std::lock_guard lock(PendingMutex);
        auto player = Player();
        if (PendingTeleport && player)
        {
            // Keep the player's orientation, only the position changes
            auto matrix = PlayerMatrix(player);
            matrix.p = FromDebug(*PendingTeleport, 1.0f);
            TeleportPlayer(player, nullptr, &matrix, true);
        }
        PendingTeleport.reset();

        auto manager = *TimeOfDay;
        if (!manager)
        {
            Hours = -1.0f;
            PendingHours.reset();
            return;
        }
        if (PendingHours)
        {
            Time time{};
            GetTime(manager, nullptr, &time);
            const int seconds = std::clamp(int(std::lround(*PendingHours * 3600.0f)), 0, 24 * 3600 - 1);
            SetTime(manager, nullptr, time.year, time.day, seconds / 3600, seconds / 60 % 60, seconds % 60);
            FrozenElapsed = Elapsed(manager);
            PendingHours.reset();
        }
        if (ClockFrozen)
            Elapsed(manager) = FrozenElapsed;
        else
            FrozenElapsed = Elapsed(manager);
        Time time{};
        GetTime(manager, nullptr, &time);
        Hours = float(time.hour) + float(time.minute) / 60.0f + float(time.second) / 3600.0f;

        // Held while not 1; back to 1 once when the menu returns to normal speed
        static float applied = 1.0f;
        const float speed = Speed.load();
        if (speed != 1.0f || applied != 1.0f)
            Timer_scale = speed;
        applied = speed;
    }

    void View(Matrix& view, float& fov)
    {
        Godfather::FloatingPointScope floatingPoint;
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        ApplyPending();

        // A new player (a loaded game) ends the flight: the camera would be where the last one was
        static void* lastPlayer = nullptr;
        if (Player() != lastPlayer)
        {
            lastPlayer = Player();
            asi_debug::FreeCamera::Set(false);
        }

        // How the game's rows relate to the world's up and to each other, kept from the game's own view
        static float upSign = 1.0f, handedness = 1.0f;
        const asi_debug::Vector worldUp{ 0.0f, 1.0f, 0.0f };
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
        constexpr float degrees = 57.29578f;
        float fovDegrees = fov * degrees;
        if (!asi_debug::FreeCamera::Update(dt, position, forward, up, &fovDegrees))
            return;
        const auto y = up.Normalized() * upSign;
        const auto x = y.Cross(forward) * handedness;
        view.x = FromDebug(x, view.x.w);
        view.y = FromDebug(y, view.y.w);
        view.z = FromDebug(forward, view.z.w);
        view.p = FromDebug(position, view.p.w);
        fov = fovDegrees / degrees;
    }

    void Init()
    {
        // The camera manager's view setup: the matrix from position and angles is ready, the view gets it next. The
        // first view (index 0) is the one on screen.
        auto view = hook::pattern("E8 ? ? ? ? 8B F8 8B 77 04 6A 00 8D 44 24 0C 50 56 E8");
        ViewHook = safetyhook::create_mid(view.get_first(7), [](SafetyHookContext& context)
        {
            const auto index = *reinterpret_cast<int*>(context.esp + 0x4C);
            if (index != 0)
                return;
            View(*reinterpret_cast<Matrix*>(context.esp + 0x08), *reinterpret_cast<float*>(context.esp + 0x58));
        });

        // The player list, as the checkpoint code reads it
        Players = *hook::pattern("0D 00 00 00 80 89 86 9C 00 00 00 A1 ? ? ? ? 8B 48 04 8B 01 85 C0").get_first<void**>(12);
        // The time of day manager's getter, its time and the scripts' setter
        TimeOfDay = *hook::pattern("8B 0D ? ? ? ? 33 C0 85 C9 74 08 83 C1 04 8B 01 FF 60 04").get_first<void**>(2);
        GetTime = hook::pattern("56 8B F1 8B 46 68 39 46 74 0F 84 00 01 00 00 8B 46 54 69 C0 00 EB 41 00").get_first<void(__fastcall)(void*, void*, Time*)>();
        SetTime = hook::pattern("8B 44 24 14 8B 54 24 10 83 EC 08 50 8B 44 24 18 52 8B 54 24 18 50 8B 44 24 18 52 50 E8 ? ? ? ? A1 ? ? ? ? 81 88 AC 00 00 00 00 00 80 00")
            .get_first<void(__fastcall)(void*, void*, int, int, int, int, int)>();
        // The player's teleport (the respawn uses it with a spawn point's matrix)
        TeleportPlayer = hook::pattern("8B 44 24 08 56 8B F1 8B 96 F4 15 00 00 8B 4C 24 08 57 50 51 81 CA 00 02 00 00")
            .get_first<void(__fastcall)(void*, void*, const Matrix*, bool)>();

        asi_debug::FreeCamera::speed = 10.0f;
        asi_debug::FreeCamera::maxSpeed = 200.0f;
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                auto player = Player();
                if (player)
                    position = ToDebug(PlayerMatrix(player).p);
                return player != nullptr;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
        asi_debug::Menu::SetTime({
            []() { return std::max(Hours.load(), 0.0f); },
            [](float hours)
            {
                std::lock_guard lock(PendingMutex);
                PendingHours = hours;
            },
            []() { return ClockFrozen.load(); },
            [](bool frozen) { ClockFrozen = frozen; } });
        asi_debug::Menu::SetSpeed({
            []() { return Speed.load(); },
            [](float speed) { Speed = speed; } });
    }
}

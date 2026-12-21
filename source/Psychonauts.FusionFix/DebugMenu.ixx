module;

#include "stdafx.h"
#include "overlay/Debug.hpp"
#include <cmath>
#include <mutex>
#include <optional>

export module DebugMenu;

import ComVars;

// Debug builds: the free camera (Ctrl+B) and the debug menu's world controls.
//
// The engine keeps its cameras in a list; the first one is the view on screen. Each update the camera works out its
// position and orientation (a quaternion), then builds its matrices from them: camera to world, the view, the view
// and projection, and hands them to the device. The free camera puts its own position and orientation in just before
// the matrices are built, so the whole frame (and the reflections that read the camera) use it. The game's own values
// go back before the next update, so its camera keeps running untouched and Ctrl+B back returns without a jump.
// Matrices are D3DX style (row vectors); the camera looks down -z, y is up.
//
// The player is moved as the scripts' SetPosition does. The engine's relative game speed scales the world's step (the
// "relativegamespeed" console value).
export namespace PsychonautsDebug
{
    struct Quaternion
    {
        float x, y, z, w;
    };

    struct Row
    {
        float x, y, z, w;
    };

    struct Matrix
    {
        Row x, y, z, p;
    };

    constexpr ptrdiff_t CamerasOffset = 0x8C98;     // engine: the camera list, 64 bytes per entry, camera first
    constexpr ptrdiff_t PlayerOffset = 33164;       // engine: the player's entity
    constexpr ptrdiff_t SpeedOffset = 256;          // engine: relative game speed
    constexpr ptrdiff_t PositionOffset = 8;         // camera
    constexpr ptrdiff_t OrientationOffset = 32;     // camera: quaternion
    constexpr ptrdiff_t CameraToWorldOffset = 144;  // camera: matrix built from position and orientation
    constexpr ptrdiff_t FlagsOffset = 0x530;        // camera: bit 2 = the view matrix was given directly

    void (__fastcall* SetPosition)(void* body, void* edx, const float* position, bool settle) = nullptr;
    void (__cdecl* Settle)(void* body, const char* reason, bool keepRotation) = nullptr;
    SafetyHookMid MatrixHook;

    // Changes from the menu (overlay thread), made at the camera update on the game's thread
    std::mutex PendingMutex;
    std::optional<asi_debug::Vector> PendingTeleport;
    std::atomic<float> Speed{ 1.0f };

    // The game's values the free camera replaced, put back before the camera's next update
    struct Saved
    {
        uint8_t* camera = nullptr;
        float position[3]{};
        Quaternion orientation{};
        uint8_t flags = 0;
    } Replaced;

    asi_debug::Vector ToDebug(const Row& row) { return { row.x, row.y, row.z }; }

    uint8_t* Engine()
    {
        return static_cast<uint8_t*>(engine.get());
    }

    uint8_t* MainCamera()
    {
        auto e = Engine();
        return e ? *reinterpret_cast<uint8_t**>(e + CamerasOffset) : nullptr;
    }

    uint8_t* PlayerBody()
    {
        auto e = Engine();
        auto player = e ? *reinterpret_cast<uint8_t**>(e + PlayerOffset) : nullptr;
        return player ? *reinterpret_cast<uint8_t**>(player + 16) : nullptr;
    }

    // The body's world matrix; its position row is at +64
    asi_debug::Vector BodyPosition(uint8_t* body)
    {
        auto p = reinterpret_cast<const float*>(body + 64);
        return { p[0], p[1], p[2] };
    }

    // Rows of a rotation matrix to a quaternion, as D3DXQuaternionRotationMatrix
    Quaternion FromRows(const asi_debug::Vector& x, const asi_debug::Vector& y, const asi_debug::Vector& z)
    {
        Quaternion q{};
        const float trace = x.x + y.y + z.z;
        if (trace > 0.0f)
        {
            const float s = std::sqrt(trace + 1.0f) * 2.0f;
            q.w = 0.25f * s;
            q.x = (y.z - z.y) / s;
            q.y = (z.x - x.z) / s;
            q.z = (x.y - y.x) / s;
        }
        else if (x.x > y.y && x.x > z.z)
        {
            const float s = std::sqrt(1.0f + x.x - y.y - z.z) * 2.0f;
            q.w = (y.z - z.y) / s;
            q.x = 0.25f * s;
            q.y = (y.x + x.y) / s;
            q.z = (z.x + x.z) / s;
        }
        else if (y.y > z.z)
        {
            const float s = std::sqrt(1.0f + y.y - x.x - z.z) * 2.0f;
            q.w = (z.x - x.z) / s;
            q.x = (y.x + x.y) / s;
            q.y = 0.25f * s;
            q.z = (z.y + y.z) / s;
        }
        else
        {
            const float s = std::sqrt(1.0f + z.z - x.x - y.y) * 2.0f;
            q.w = (x.y - y.x) / s;
            q.x = (z.x + x.z) / s;
            q.y = (z.y + y.z) / s;
            q.z = 0.25f * s;
        }
        return q;
    }

    void ApplyPending()
    {
        std::lock_guard lock(PendingMutex);
        if (PendingTeleport)
        {
            if (auto body = PlayerBody())
            {
                const float position[3]{ PendingTeleport->x, PendingTeleport->y, PendingTeleport->z };
                SetPosition(body, nullptr, position, true);
                *reinterpret_cast<uint32_t*>(body + 160) = 0;
                Settle(body, "", false);
            }
            PendingTeleport.reset();
        }

        // Held while not 1; back to 1 once when the menu returns to normal speed
        static float applied = 1.0f;
        const float speed = Speed.load();
        if (auto e = Engine(); e && (speed != 1.0f || applied != 1.0f))
            *reinterpret_cast<float*>(e + SpeedOffset) = speed;
        applied = speed;
    }

    // Before the game's camera update: the game's own values back, and the menu's changes
    void BeforeUpdate(void* object)
    {
        auto camera = static_cast<uint8_t*>(object);
        if (camera != MainCamera())
            return;
        if (Replaced.camera == camera)
        {
            std::memcpy(camera + PositionOffset, Replaced.position, sizeof(Replaced.position));
            *reinterpret_cast<Quaternion*>(camera + OrientationOffset) = Replaced.orientation;
            camera[FlagsOffset] = Replaced.flags;
        }
        Replaced.camera = nullptr;
        ApplyPending();
    }

    // Just before the matrices are built: the free camera's position and orientation in place of the game's
    void BeforeMatrices(uint8_t* camera, float* position)
    {
        if (camera != MainCamera())
            return;

        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        // A new player (a level change or a loaded game) ends the flight
        static void* lastPlayer = nullptr;
        if (PlayerBody() != lastPlayer)
        {
            lastPlayer = PlayerBody();
            asi_debug::FreeCamera::Set(false);
        }

        // The game's view as it was last built; it starts the flight
        const auto& world = *reinterpret_cast<const Matrix*>(camera + CameraToWorldOffset);
        const asi_debug::Vector worldUp{ 0.0f, 1.0f, 0.0f };
        auto eye = ToDebug(world.p);
        auto forward = (ToDebug(world.z) * -1.0f).Normalized();
        auto up = worldUp;
        asi_debug::FreeCamera::rightHanded = true;
        if (!asi_debug::FreeCamera::Update(dt, eye, forward, up))
            return;

        Replaced.camera = camera;
        std::memcpy(Replaced.position, camera + PositionOffset, sizeof(Replaced.position));
        Replaced.orientation = *reinterpret_cast<Quaternion*>(camera + OrientationOffset);
        Replaced.flags = camera[FlagsOffset];

        const auto y = up.Normalized();
        const auto z = forward.Normalized() * -1.0f;
        const auto x = y.Cross(z).Normalized();
        *reinterpret_cast<Quaternion*>(camera + OrientationOffset) = FromRows(x, y, z);
        camera[FlagsOffset] &= ~4;
        const float p[3]{ eye.x, eye.y, eye.z };
        std::memcpy(camera + PositionOffset, p, sizeof(p));
        std::memcpy(position, p, sizeof(p));
    }

    void Init()
    {
        // The camera update, after the position (with the camera's shake) is copied and before the matrices are
        // built from it and the orientation
        auto matrices = hook::pattern("8B 8C 24 5C 0B 00 00 81 C1 28 04 00 00 51 8D 94 24 ? ? ? ? 52 8B 8C 24 ? ? ? ? 81 C1 10 04 00 00 E8 ? ? ? ? 50 8D 8C 24 ? ? ? ? E8 ? ? ? ? B9 10 00 00 00");
        MatrixHook = safetyhook::create_mid(matrices.get_first(53), [](SafetyHookContext& context)
        {
            BeforeMatrices(*reinterpret_cast<uint8_t**>(context.esp + 0xB5C), reinterpret_cast<float*>(context.esp + 0x84C));
        });

        // The scripts' SetPosition: the body's position, then the settle step
        SetPosition = hook::pattern("55 8B EC 83 E4 F0 83 EC 58 56 57 89 4C 24 5C 8B 44 24 5C 83 B8 B8 00 00 00 00 74 10 8B 4C 24 5C 8B 91 B8 00 00 00 89 54 24 58 EB 0B 8B 44 24 5C 83 C0 10 89 44 24 58 8B 4C 24 58 89 4C 24 54 8B 74 24 54 B9 10 00 00 00 8D 7C 24 10 F3 A5 8B 55 08 D9 02")
            .get_first<void(__fastcall)(void*, void*, const float*, bool)>();
        Settle = hook::pattern("55 8B EC 83 EC 54 8B 45 08 B9 00 02 00 00 23 48 54 F7 D9 1B C9 F7 D9 0F B6 D1 85 D2 74 18")
            .get_first<void(__cdecl)(void*, const char*, bool)>();

        asi_debug::FreeCamera::speed = 300.0f;
        asi_debug::FreeCamera::maxSpeed = 5000.0f;
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                auto body = PlayerBody();
                if (body)
                    position = BodyPosition(body);
                return body != nullptr;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(PendingMutex);
                PendingTeleport = position;
            } });
        asi_debug::Menu::SetSpeed({
            []() { return Speed.load(); },
            [](float speed) { Speed = speed; } });
    }
}

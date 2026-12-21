module;

#include <stdafx.h>
#ifdef ASI_OVERLAY
#include "overlay/Overlay.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import Camera;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: a camera node keeps its local transform at +0x2C (3x3 rotation, then the position at +0x50) and its parent at
// +0x18; the world transform (+0x60 rotation, +0x84 position) is built from them. The rotation's columns are the view
// direction, up and right. While flying, the main camera is drawn without its parent and with the free camera as its
// local transform, then the game's transform is put back, so game code never sees it.
//
// Game speed: the game clock and the application timer both read the same performance-counter function.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    constexpr int Parent = 0x18;
    constexpr int LocalRotation = 0x2C;
    constexpr int LocalPosition = 0x50;
    constexpr int WorldRotation = 0x60;
    constexpr int WorldPosition = 0x84;
    constexpr int SavedFrom = 0x18;
    constexpr int SavedTo = 0xB0;

    float* At(uint8_t* camera, int offset) { return reinterpret_cast<float*>(camera + offset); }
    Vector Column(const float* r, int c) { return { r[c], r[3 + c], r[6 + c] }; }

    std::array<uint8_t, SavedTo - SavedFrom> Saved{};
    bool Replaced = false;
    Vector WorldUp{ 0.0f, 0.0f, 1.0f };

    float FrameTime()
    {
        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;
        return dt;
    }

    // The world axis closest to the camera's up
    Vector NearestAxis(const Vector& v)
    {
        const float x = std::fabs(v.x), y = std::fabs(v.y), z = std::fabs(v.z);
        if (x >= y && x >= z)
            return { v.x < 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f };
        if (y >= z)
            return { 0.0f, v.y < 0.0f ? -1.0f : 1.0f, 0.0f };
        return { 0.0f, 0.0f, v.z < 0.0f ? -1.0f : 1.0f };
    }

    void Begin(uint8_t* camera)
    {
        const float dt = FrameTime();
        const float* world = At(camera, WorldRotation);
        const Vector direction = Column(world, 0), up = Column(world, 1), right = Column(world, 2);
        const float* eye = At(camera, WorldPosition);
        const float hand = right.Dot(direction.Cross(up)) < 0.0f ? -1.0f : 1.0f;
        if (!asi_debug::FreeCamera::Active())
            WorldUp = NearestAxis(up);
        asi_debug::FreeCamera::rightHanded = hand > 0.0f;

        Vector position{ eye[0], eye[1], eye[2] };
        Vector forward = direction;
        Vector cameraUp = WorldUp;
        if (!asi_debug::FreeCamera::Update(dt, position, forward, cameraUp))
            return;

        const auto newDirection = forward.Normalized();
        const auto newUp = cameraUp.Normalized();
        const auto newRight = newDirection.Cross(newUp).Normalized() * hand;
        std::memcpy(Saved.data(), camera + SavedFrom, Saved.size());
        Replaced = true;
        *reinterpret_cast<void**>(camera + Parent) = nullptr;
        float* local = At(camera, LocalRotation);
        const Vector axes[3]{ newDirection, newUp, newRight };
        for (int c = 0; c < 3; ++c)
        {
            local[c] = axes[c].x;
            local[3 + c] = axes[c].y;
            local[6 + c] = axes[c].z;
        }
        float* translation = At(camera, LocalPosition);
        translation[0] = position.x;
        translation[1] = position.y;
        translation[2] = position.z;
    }

    // Game speed: every game clock reads one timer function; it runs at this rate. Physics keeps a minimum step per
    // frame, so the world never stops completely; the slowest rate is 0.1.
    SafetyHookInline ClockHook;
    std::mutex ClockMutex;
    std::atomic<float> Speed{ 1.0f };
    double LastReal = 0.0, Scaled = 0.0;
    bool ClockStarted = false;

    double __cdecl Clock()
    {
        const double real = ClockHook.ccall<double>();
        std::lock_guard lock(ClockMutex);
        if (!ClockStarted)
        {
            ClockStarted = true;
            Scaled = real;
        }
        else
            Scaled += (real - LastReal) * Speed.load(std::memory_order_relaxed);
        LastReal = real;
        return Scaled;
    }

    void End(uint8_t* camera)
    {
        if (!Replaced)
            return;
        Replaced = false;
        std::memcpy(camera + SavedFrom, Saved.data(), Saved.size());
        KnightRiderCamera::UpdateWorld(camera);
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []()
        {
            KnightRiderCamera::MainDrawBegin = Begin;
            KnightRiderCamera::MainDrawEnd = End;
            asi_debug::FreeCamera::speed = 20.0f;
            asi_debug::FreeCamera::maxSpeed = 1000.0f;
            auto clock = hook::pattern("A0 ? ? ? ? 83 EC 10 84 C0 56 8B 35 ? ? ? ? 74 0E 68");
            ClockHook = safetyhook::create_inline(clock.get_first(), Clock);
            asi_debug::Menu::SetSpeed({
                []() { return Speed.load(); },
                [](float speed) { Speed.store(std::clamp(speed, 0.1f, 4.0f)); }, 0.1f });
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

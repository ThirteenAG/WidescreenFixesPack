module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import Camera;
import DeveloperOverlay;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: a camera keeps a rotation at +0x10 (three rows of four floats) whose rows are the camera's axes in the world:
// the first points left (the view negates it), the second up, the third forward. Its position is +0x40 plus
// an offset at +0x124. Setting up the view copies both to the renderer. The first camera of a frame is the player's;
// while flying each of its view setups in that frame gets the free camera, and its own values back right after.
//
// Game speed: the main loop runs fixed 1/60 s simulation steps for the time a frame took; the speed scales that time.
// The game runs at least one step per frame, so below 1x a frame without a full step's time runs none.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    constexpr size_t Rotation = 0x10, Position = 0x40, Offset = 0x124;
    uint32_t UpdatedFrame = ~0u;
    uint8_t* MainCamera = nullptr;
    uint8_t SavedRotation[48], SavedPosition[12], SavedOffset[12];
    bool Flying = false, Applied = false;
    Vector FlyAxes[3], FlyEye;
    Vector WorldUp{ 0.0f, 1.0f, 0.0f };

    SafetyHookInline StepsHook;
    std::atomic<float> Speed{ 1.0f };
    const float* StepTime = nullptr;
    const float* Leftover = nullptr;
    const int* FixedSteps = nullptr;

    // The number of simulation steps for a frame's time
    int __cdecl Steps(float frameTime)
    {
        const float speed = Speed.load();
        if (speed == 1.0f)
            return StepsHook.ccall<int>(frameTime);
        frameTime *= speed;
        const bool none = *FixedSteps && *Leftover + frameTime < *StepTime;
        const int steps = StepsHook.ccall<int>(frameTime);
        return none ? 0 : steps;
    }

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

    // Once per frame, from the first camera: the free camera's update
    void Update(uint8_t* camera)
    {
        MainCamera = camera;
        auto rotation = reinterpret_cast<float*>(camera + Rotation);
        auto position = reinterpret_cast<float*>(camera + Position);
        auto offset = reinterpret_cast<float*>(camera + Offset);
        const Vector left{ rotation[0], rotation[1], rotation[2] };
        const Vector up{ rotation[4], rotation[5], rotation[6] };
        const Vector forward{ rotation[8], rotation[9], rotation[10] };
        const Vector right = left * -1.0f;
        const float hand = right.Dot(forward.Cross(up)) < 0.0f ? -1.0f : 1.0f;
        if (!asi_debug::FreeCamera::Active())
            WorldUp = NearestAxis(up);
        asi_debug::FreeCamera::rightHanded = hand > 0.0f;

        Vector eye{ position[0] + offset[0], position[1] + offset[1], position[2] + offset[2] };
        Vector direction = forward;
        Vector cameraUp = WorldUp;
        Flying = asi_debug::FreeCamera::Update(FrameTime(), eye, direction, cameraUp);
        if (!Flying)
            return;
        const Vector f = direction.Normalized();
        const Vector u = cameraUp.Normalized();
        FlyAxes[0] = f.Cross(u).Normalized() * -hand;
        FlyAxes[1] = u;
        FlyAxes[2] = f;
        FlyEye = eye;
    }

    // Every view of the main camera in a frame (the scene is drawn more than once) gets the free camera
    void Begin(uint8_t* camera)
    {
        const uint32_t frame = SRSOverlay::Presents.load(std::memory_order_relaxed);
        if (frame != UpdatedFrame)
        {
            UpdatedFrame = frame;
            Update(camera);
        }
        if (!Flying || camera != MainCamera)
            return;
        auto rotation = reinterpret_cast<float*>(camera + Rotation);
        auto position = reinterpret_cast<float*>(camera + Position);
        auto offset = reinterpret_cast<float*>(camera + Offset);
        std::memcpy(SavedRotation, rotation, sizeof(SavedRotation));
        std::memcpy(SavedPosition, position, sizeof(SavedPosition));
        std::memcpy(SavedOffset, offset, sizeof(SavedOffset));
        for (int r = 0; r < 3; ++r)
        {
            rotation[r * 4 + 0] = FlyAxes[r].x;
            rotation[r * 4 + 1] = FlyAxes[r].y;
            rotation[r * 4 + 2] = FlyAxes[r].z;
        }
        position[0] = FlyEye.x;
        position[1] = FlyEye.y;
        position[2] = FlyEye.z;
        offset[0] = offset[1] = offset[2] = 0.0f;
        Applied = true;
    }

    void End(uint8_t* camera)
    {
        if (!Applied || camera != MainCamera)
            return;
        Applied = false;
        std::memcpy(camera + Rotation, SavedRotation, sizeof(SavedRotation));
        std::memcpy(camera + Position, SavedPosition, sizeof(SavedPosition));
        std::memcpy(camera + Offset, SavedOffset, sizeof(SavedOffset));
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []()
        {
            SRSCamera::ViewBegin = Begin;
            SRSCamera::ViewEnd = End;
            asi_debug::FreeCamera::speed = 10.0f;
            asi_debug::FreeCamera::maxSpeed = 500.0f;

            auto steps = hook::pattern("A1 ? ? ? ? A3 ? ? ? ? A1 ? ? ? ? 83 EC 08 85 C0 74 5A D9 05").get_first<uint8_t>();
            StepTime = *reinterpret_cast<float**>(steps + 1);
            FixedSteps = *reinterpret_cast<int**>(steps + 11);
            Leftover = *reinterpret_cast<float**>(steps + 24);
            StepsHook = safetyhook::create_inline(steps, Steps);
            asi_debug::Menu::SetSpeed({ []() { return Speed.load(); }, [](float value) { Speed = std::clamp(value, 0.1f, 4.0f); }, 0.1f });
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

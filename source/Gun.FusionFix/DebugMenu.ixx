module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import Device;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: one function turns a camera's orientation (rows right, up and back; the view looks down -z) and position
// into a pass's view and projection. The first call of a frame is the player's view. While flying every pass gets the
// free camera instead of the game's, so game code keeps its own camera.
//
// Game speed: the main loop runs one game tick per thirtieth of a second of real time; the speed stretches that period.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    SafetyHookInline ViewHook;
    SafetyHookMid TickHook;
    std::atomic<float> Speed{ 1.0f };
    uint32_t UpdatedFrame = ~0u;
    bool Flying = false;
    Vector Right, Up, Forward, Eye;
    float GamePosition[3]{};
    Vector WorldUp{ 0.0f, 1.0f, 0.0f };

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

    void Update(const float* matrix, const float* position)
    {
        const Vector right{ matrix[0], matrix[1], matrix[2] };
        const Vector up{ matrix[4], matrix[5], matrix[6] };
        const Vector forward{ -matrix[8], -matrix[9], -matrix[10] };
        const float hand = right.Dot(forward.Cross(up)) < 0.0f ? -1.0f : 1.0f;
        if (!asi_debug::FreeCamera::Active())
            WorldUp = NearestAxis(up);
        asi_debug::FreeCamera::rightHanded = hand > 0.0f;

        std::memcpy(GamePosition, position, sizeof(GamePosition));
        Vector eye{ position[0], position[1], position[2] };
        Vector direction = forward;
        Vector cameraUp = WorldUp;
        Flying = asi_debug::FreeCamera::Update(FrameTime(), eye, direction, cameraUp);
        if (!Flying)
            return;
        Forward = direction.Normalized();
        Up = cameraUp.Normalized();
        Right = Forward.Cross(Up).Normalized() * hand;
        Eye = eye;
    }

    int __cdecl BuildView(float* matrix, float* position, float fov, float aspect, float zoom, int flags, int tiles, float tile)
    {
        const uint32_t frame = GunDevice::Presents.load(std::memory_order_relaxed);
        if (frame != UpdatedFrame)
        {
            UpdatedFrame = frame;
            Update(matrix, position);
        }
        if (!Flying)
            return ViewHook.ccall<int>(matrix, position, fov, aspect, zoom, flags, tiles, tile);
        float flyMatrix[16];
        std::memcpy(flyMatrix, matrix, sizeof(flyMatrix));
        const Vector axes[3]{ Right, Up, Forward * -1.0f };
        for (int r = 0; r < 3; ++r)
        {
            flyMatrix[r * 4 + 0] = axes[r].x;
            flyMatrix[r * 4 + 1] = axes[r].y;
            flyMatrix[r * 4 + 2] = axes[r].z;
        }
        // The sky pass draws around the origin and keeps its position
        float flyPosition[4]{ position[0], position[1], position[2], position[3] };
        if (!std::memcmp(position, GamePosition, sizeof(GamePosition)))
        {
            flyPosition[0] = Eye.x;
            flyPosition[1] = Eye.y;
            flyPosition[2] = Eye.z;
        }
        return ViewHook.ccall<int>(flyMatrix, flyPosition, fov, aspect, zoom, flags, tiles, tile);
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []()
        {
            auto view = hook::pattern("83 EC 50 56 6A 00 68 F3 D1 DD 9E E8");
            ViewHook = safetyhook::create_inline(view.get_first(), BuildView);
            // The tick period as the main loop computes it, in performance counter units
            auto tick = hook::pattern("8B 54 24 ? 8B 44 24 ? 53 6A 1E 52 50 E8");
            TickHook = safetyhook::create_mid(tick.get_first(18), [](SafetyHookContext& ctx)
            {
                const float speed = Speed.load(std::memory_order_relaxed);
                if (speed == 1.0f)
                    return;
                const auto period = uint64_t(double((uint64_t(ctx.edx) << 32) | ctx.eax) / speed);
                ctx.eax = uint32_t(period);
                ctx.edx = uint32_t(period >> 32);
            });
            asi_debug::FreeCamera::speed = 600.0f;
            asi_debug::FreeCamera::maxSpeed = 20000.0f;
            // Frames come once per tick, so a slow clock slows the frame rate too; 0.25 keeps it usable
            asi_debug::Menu::SetSpeed({ []() { return Speed.load(std::memory_order_relaxed); },
                [](float speed) { Speed.store(std::clamp(speed, 0.25f, 4.0f), std::memory_order_relaxed); }, 0.25f });
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

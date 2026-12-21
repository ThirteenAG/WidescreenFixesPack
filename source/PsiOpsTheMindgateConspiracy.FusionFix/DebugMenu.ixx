module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import Camera;
import FloatingPoint;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: the world camera keeps a pointer to its world matrix at +0x24 (rows right, up and back, then the position;
// the projection is right-handed, so it looks down -z). Building the camera stores the view (the inverse of the world
// matrix) at +0x84 and view * projection * viewport at +0x144. While flying both are rebuilt from the free camera right
// after the game builds them. The camera is rebuilt every frame (it otherwise builds only when it moves), so the hotkey
// and flying work with a still camera; the game's own camera and world matrix stay as they are.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;
    using Matrix = std::array<float, 16>;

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

    Matrix Multiply(const float* a, const float* b)
    {
        Matrix result{};
        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 4; ++c)
            {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k)
                    sum += a[r * 4 + k] * b[k * 4 + c];
                result[r * 4 + c] = sum;
            }
        }
        return result;
    }

    void AfterBuild(void* camera)
    {
        PsiOps::FloatingPointScope floatingPoint;
        const auto base = static_cast<uint8_t*>(camera);
        const auto world = *reinterpret_cast<const float**>(base + 0x24);
        const Vector right{ world[0], world[1], world[2] };
        const Vector up{ world[4], world[5], world[6] };
        const Vector back{ world[8], world[9], world[10] };
        const float hand = right.Dot((back * -1.0f).Cross(up)) < 0.0f ? -1.0f : 1.0f;
        if (!asi_debug::FreeCamera::Active())
            WorldUp = NearestAxis(up);
        asi_debug::FreeCamera::rightHanded = hand > 0.0f;

        Vector eye{ world[12], world[13], world[14] };
        Vector forward = back * -1.0f;
        Vector cameraUp = WorldUp;
        if (!asi_debug::FreeCamera::Update(FrameTime(), eye, forward, cameraUp))
            return;
        const Vector f = forward.Normalized();
        const Vector u = cameraUp.Normalized();
        const Vector r = f.Cross(u).Normalized() * hand;
        const Vector b = f * -1.0f;

        // The inverse of the rigid world matrix built from the free camera
        const Matrix view
        {
            r.x, u.x, b.x, 0.0f,
            r.y, u.y, b.y, 0.0f,
            r.z, u.z, b.z, 0.0f,
            -eye.Dot(r), -eye.Dot(u), -eye.Dot(b), 1.0f,
        };
        // The game's world matrix undoes its own view, leaving projection * viewport
        const auto combined = reinterpret_cast<float*>(base + 0x144);
        const auto rest = Multiply(world, combined);
        const auto flown = Multiply(view.data(), rest.data());
        std::memcpy(base + 0x84, view.data(), sizeof(view));
        std::memcpy(combined, flown.data(), sizeof(flown));
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []()
        {
            PsiOpsCamera::AfterWorldBuild = AfterBuild;
            PsiOpsCamera::RebuildWorld = []() { return true; };
            asi_debug::FreeCamera::speed = 5.0f;
            asi_debug::FreeCamera::maxSpeed = 200.0f;
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

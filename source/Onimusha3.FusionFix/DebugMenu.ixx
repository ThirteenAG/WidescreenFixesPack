module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import Camera;
import Timing;
import DeveloperOverlay;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: the game builds its view from a camera object: the eye at +0x00, the point looked at at +0x10, the roll at
// +0x24 and the way the view is made at +0x26 (0 and 1: eye and target; 3 to 6: angles around the eye). The world's
// Y axis points down. While flying the object gets the free camera's eye and target and is built as eye and target;
// its own values come back right after, so the game keeps its camera.
//
// Game speed: the fix runs the game's 60 Hz ticks from its own clock; the debug menu scales that clock.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    constexpr size_t Saved = 0x80;
    uint8_t SavedCamera[Saved];
    const Vector WorldUp{ 0.0f, -1.0f, 0.0f };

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

    bool ViewBegin(float* camera, int& mode)
    {
        Vector eye{ camera[0], camera[1], camera[2] };
        Vector target{ camera[4], camera[5], camera[6] };
        Vector forward = target - eye;
        if (forward.Length() < 1.0e-4f)
            forward = { 0.0f, 0.0f, -1.0f };
        Vector up = WorldUp;
        if (!asi_debug::FreeCamera::Update(FrameTime(), eye, forward, up))
            return false;
        std::memcpy(SavedCamera, camera, Saved);
        const Vector look = eye + forward.Normalized() * 100.0f;
        camera[0] = eye.x;
        camera[1] = eye.y;
        camera[2] = eye.z;
        camera[4] = look.x;
        camera[5] = look.y;
        camera[6] = look.z;
        reinterpret_cast<int16_t*>(camera)[18] = 0;
        mode = 0;
        return true;
    }

    void ViewEnd(float* camera)
    {
        std::memcpy(camera, SavedCamera, Saved);
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []()
        {
            OnimushaCamera::ViewBegin = ViewBegin;
            OnimushaCamera::ViewEnd = ViewEnd;
            asi_debug::FreeCamera::rightHanded = false;
            asi_debug::FreeCamera::speed = 300.0f;
            asi_debug::FreeCamera::maxSpeed = 10000.0f;
            asi_debug::Menu::SetSpeed({ []() { return OnimushaTiming::Speed.load(); },
                [](float value) { OnimushaTiming::Speed = std::clamp(value, 0.1f, 4.0f); }, 0.1f });
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

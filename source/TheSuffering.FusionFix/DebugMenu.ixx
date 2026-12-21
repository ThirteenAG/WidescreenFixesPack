module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import ComVars;
import DeveloperOverlay;

// Free camera (Ctrl+B) and the debug menu, Debug builds only (The Suffering; Ties That Bind lays its cameras out
// differently).
//
// Camera: the renderer draws its cameras in turn each frame, the first is the player's view. Before drawing a camera
// it takes the world matrix of the game's camera object (rows right, up, back, then the position; Y up, the view looks
// down -z) and turns it into the camera's view. While flying the first camera gets the free camera's matrix there,
// and its own values back after the frame is drawn.
//
// Input: the keyboard (256 bytes) and the mouse state (DIMOUSESTATE) are read into the device objects at +0x10.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    constexpr size_t Frame = 0x04, Saved = 0x98, World = 0x4C, Position = 0x8C, Dirty = 0x2B0;
    SafetyHookInline RenderHook, SetWorldHook;
    SafetyHookMid KeyboardHook, MouseHook;
    uint8_t SavedFrame[Saved];
    uint8_t* FlownFrame = nullptr;
    bool Flying = false;
    Vector FlyAxes[3], FlyEye;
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

    Vector Row(const float* m, int row)
    {
        return { m[row * 4], m[row * 4 + 1], m[row * 4 + 2] };
    }

    uint8_t* FirstFrame()
    {
        const auto renderer = reinterpret_cast<uint32_t*>(Memory.get());
        if (!renderer || !renderer[0x10] || static_cast<int32_t>(renderer[0x12]) <= 0)
            return nullptr;
        return reinterpret_cast<uint8_t*>(uintptr_t(renderer[0x10])) + Frame;
    }

    // Once per frame, from the first camera's last game values
    void Update(uint8_t* frame)
    {
        const auto world = reinterpret_cast<float*>(frame + World);
        const Vector right = Row(world, 0), up = Row(world, 1), back = Row(world, 2);
        const Vector forward = back * -1.0f;
        const float hand = right.Dot(forward.Cross(up)) < 0.0f ? -1.0f : 1.0f;
        if (!asi_debug::FreeCamera::Active())
            WorldUp = NearestAxis(up);
        asi_debug::FreeCamera::rightHanded = hand > 0.0f;

        const auto position = reinterpret_cast<float*>(frame + Position);
        Vector eye{ position[0], position[1], position[2] };
        Vector direction = forward;
        Vector cameraUp = WorldUp;
        Flying = asi_debug::FreeCamera::Update(FrameTime(), eye, direction, cameraUp);
        if (!Flying)
            return;
        const Vector f = direction.Normalized();
        const Vector u = cameraUp.Normalized();
        FlyAxes[0] = f.Cross(u).Normalized() * hand;
        FlyAxes[1] = u;
        FlyAxes[2] = f * -1.0f;
        FlyEye = eye;
    }

    // A camera takes its game camera object's world matrix
    int __fastcall SetWorld(uint8_t* frame, void*, const float* matrix)
    {
        if (!Flying || frame != FirstFrame())
            return SetWorldHook.thiscall<int>(frame, matrix);
        SetWorldHook.thiscall<int>(frame, matrix);
        std::memcpy(SavedFrame, frame, sizeof(SavedFrame));
        FlownFrame = frame;
        float flown[16];
        std::memcpy(flown, matrix, sizeof(flown));
        for (int i = 0; i < 3; ++i)
        {
            flown[i * 4 + 0] = FlyAxes[i].x;
            flown[i * 4 + 1] = FlyAxes[i].y;
            flown[i * 4 + 2] = FlyAxes[i].z;
        }
        flown[12] = FlyEye.x;
        flown[13] = FlyEye.y;
        flown[14] = FlyEye.z;
        return SetWorldHook.thiscall<int>(frame, flown);
    }

    int __cdecl Render()
    {
        if (const auto frame = FirstFrame())
            Update(frame);
        else
            Flying = false;
        const int result = RenderHook.ccall<int>();
        if (FlownFrame)
        {
            std::memcpy(FlownFrame, SavedFrame, sizeof(SavedFrame));
            *reinterpret_cast<int32_t*>(FlownFrame - Frame + Dirty) = 1;
            FlownFrame = nullptr;
        }
        return result;
    }
}

class DebugMenu
{
public:
    DebugMenu()
    {
        WFP::onInitEvent() += []()
        {
            if (IsTiesThatBind())
                return;
            auto render = hook::pattern("8B 0D ? ? ? ? 83 EC 5C 53 55 56 57 E8");
            RenderHook = safetyhook::create_inline(render.get_first(), Render);
            auto setWorld = hook::pattern("53 55 8B D9 56 8B 74 24 10 57 8D 6B 4C B9 10 00 00 00 8B FD F3 A5 6A 01");
            SetWorldHook = safetyhook::create_inline(setWorld.get_first(), SetWorld);
            auto keyboard = hook::pattern("8D 56 10 52 68 00 01 00 00 50 FF 51 24 3D 0A 00 00 80");
            KeyboardHook = safetyhook::create_mid(keyboard.get_first(13), [](SafetyHookContext& regs)
            {
                if (SufferingOverlay::BlocksGameInput())
                    std::memset(reinterpret_cast<uint8_t*>(regs.esi) + 0x10, 0, 256);
            });
            auto mouse = hook::pattern("8D 7E 10 57 6A 14 50 FF 51 24 3D 0A 00 00 80");
            MouseHook = safetyhook::create_mid(mouse.get_first(10), [](SafetyHookContext& regs)
            {
                const auto state = reinterpret_cast<LONG*>(regs.esi + 0x10);
                if (asi_debug::FreeCamera::Active() && !SufferingOverlay::BlocksInput())
                    asi_debug::FreeCamera::AddMouse(state[0], state[1]);
                if (SufferingOverlay::BlocksGameInput())
                    std::memset(state, 0, 20);
            });
            asi_debug::FreeCamera::speed = 1000.0f;
            asi_debug::FreeCamera::maxSpeed = 50000.0f;
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

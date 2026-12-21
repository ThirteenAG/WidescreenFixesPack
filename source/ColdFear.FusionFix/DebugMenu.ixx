module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

import ComVars;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: the main camera (dword_820B90) is a RenderWare camera. Its frame holds the modelling matrix at +0x10 and
// the world matrix at +0x50 (right, up, at, position; right points to the left of the view). While flying, the
// camera's begin update gets the free camera in both matrices and its frustum is rebuilt from them; the end update
// gives the frame its own matrices and frustum back, so the game's logic never sees the free camera.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    constexpr size_t Modelling = 0x10, World = 0x50, MatrixSize = 0x40;
    SafetyHookInline BeginHook, EndHook;
    uint8_t SavedMatrices[2][MatrixSize];
    uint8_t* FlownCamera = nullptr;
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

    Vector Read(const float* v)
    {
        return { v[0], v[1], v[2] };
    }

    void Write(float* v, const Vector& value)
    {
        v[0] = value.x;
        v[1] = value.y;
        v[2] = value.z;
    }

    // The camera's frustum from its frame (the frame's sync callback, +0x10)
    void SyncCamera(uint8_t* camera)
    {
        reinterpret_cast<void*(__cdecl*)(uint8_t*)>(*reinterpret_cast<void**>(camera + 0x10))(camera);
    }

    uint8_t* __cdecl BeginUpdate(uint8_t* camera)
    {
        if (!camera || !dword_820B90.is_initialized() || camera != dword_820B90.get() || !*reinterpret_cast<uint8_t**>(camera + 4))
            return BeginHook.unsafe_ccall<uint8_t*>(camera);
        const auto frame = *reinterpret_cast<uint8_t**>(camera + 4);
        const auto world = reinterpret_cast<float*>(frame + World);
        const Vector right = Read(world) * -1.0f, up = Read(world + 4), forward = Read(world + 8);
        const float hand = right.Dot(forward.Cross(up)) < 0.0f ? -1.0f : 1.0f;
        if (!asi_debug::FreeCamera::Active())
            WorldUp = NearestAxis(up);
        asi_debug::FreeCamera::rightHanded = hand > 0.0f;

        Vector eye = Read(world + 12), direction = forward, cameraUp = WorldUp;
        if (!asi_debug::FreeCamera::Update(FrameTime(), eye, direction, cameraUp))
            return BeginHook.unsafe_ccall<uint8_t*>(camera);
        const Vector f = direction.Normalized(), u = cameraUp.Normalized();
        const Vector flownRight = f.Cross(u).Normalized() * -hand;
        std::memcpy(SavedMatrices[0], frame + Modelling, MatrixSize);
        std::memcpy(SavedMatrices[1], frame + World, MatrixSize);
        for (const auto offset : { Modelling, World })
        {
            const auto m = reinterpret_cast<float*>(frame + offset);
            Write(m, flownRight);
            Write(m + 4, u);
            Write(m + 8, f);
            Write(m + 12, eye);
            reinterpret_cast<uint32_t*>(m)[3] &= ~0x20000u; // not the identity
        }
        FlownCamera = camera;
        SyncCamera(camera);
        return BeginHook.unsafe_ccall<uint8_t*>(camera);
    }

    uint8_t* __cdecl EndUpdate(uint8_t* camera)
    {
        const auto result = EndHook.unsafe_ccall<uint8_t*>(camera);
        if (camera && camera == FlownCamera)
        {
            const auto frame = *reinterpret_cast<uint8_t**>(camera + 4);
            std::memcpy(frame + Modelling, SavedMatrices[0], MatrixSize);
            std::memcpy(frame + World, SavedMatrices[1], MatrixSize);
            SyncCamera(camera);
            FlownCamera = nullptr;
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
            auto begin = hook::pattern("A1 ? ? ? ? 56 8B 74 24 08 89 30 E8 ? ? ? ? 8B 0D ? ? ? ? 6A 00 56 6A 00 8B 41 4C FF D0");
            BeginHook = safetyhook::create_inline(begin.get_first(), BeginUpdate);
            auto end = hook::pattern("A1 ? ? ? ? 56 8B 74 24 08 6A 00 8B 40 70 56 6A 00 FF D0");
            EndHook = safetyhook::create_inline(end.get_first(), EndUpdate);
            // The mouse comes from the DirectInput hook (the game moves the cursor itself)
            asi_debug::FreeCamera::AddMouse(0, 0);
            asi_debug::FreeCamera::speed = 50.0f;
            asi_debug::FreeCamera::maxSpeed = 2000.0f;
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

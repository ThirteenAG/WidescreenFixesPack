module;

#include <stdafx.h>
#include "FixSettings.hpp"
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#endif

export module DebugMenu;

// Free camera (Ctrl+B) and the debug menu, Debug builds only.
//
// Camera: the camera manager's current camera (+8) keeps its world matrix at +20 (rows right, up, back, position; Y
// up, right-handed) and builds the view (+148), the view-projection (+212) and its frustum from it. While flying,
// that build gets the free camera's world matrix and the game's comes back right after, so rendering and culling
// use the free camera and the game's logic keeps its own.

#ifdef ASI_OVERLAY
namespace
{
    using asi_debug::Vector;

    constexpr size_t World = 20, MatrixSize = 64;
    SafetyHookInline UpdateHook;
    GameRef<uint8_t*> CameraManager;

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

    // The camera's view, view-projection and frustum from its world matrix
    int __fastcall UpdateMatrices(uint8_t* camera, void*)
    {
        const auto manager = CameraManager.get();
        if (!manager || camera != *reinterpret_cast<uint8_t**>(manager + 8))
            return UpdateHook.unsafe_thiscall<int>(camera);
        const auto world = reinterpret_cast<float*>(camera + World);
        const Vector right = Read(world), up = Read(world + 4), forward = Read(world + 8) * -1.0f;
        const float hand = right.Dot(forward.Cross(up)) < 0.0f ? -1.0f : 1.0f;
        asi_debug::FreeCamera::rightHanded = hand > 0.0f;
        Vector eye = Read(world + 12), direction = forward, cameraUp{ 0.0f, 1.0f, 0.0f };
        if (!asi_debug::FreeCamera::Update(FrameTime(), eye, direction, cameraUp))
            return UpdateHook.unsafe_thiscall<int>(camera);
        const Vector f = direction.Normalized();
        const Vector flownRight = f.Cross(cameraUp).Normalized() * hand;
        const Vector flownUp = flownRight.Cross(f).Normalized() * hand;
        uint8_t saved[MatrixSize];
        std::memcpy(saved, world, MatrixSize);
        Write(world, flownRight);
        Write(world + 4, flownUp);
        Write(world + 8, f * -1.0f);
        Write(world + 12, eye);
        const int result = UpdateHook.unsafe_thiscall<int>(camera);
        std::memcpy(world, saved, MatrixSize);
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
            auto manager = hook::pattern("8B 85 F0 02 00 00 85 C0 56 57 75 11 8B 0D ? ? ? ? E8");
            CameraManager.SetAddress(*manager.get_first<uint8_t**>(14));
            auto update = hook::pattern("83 EC 4C 53 8B D9 D9 43 44 8D 43 14 D9 40 34 55 D8 15 ? ? ? ? 56 8B F0 8B 40 38");
            UpdateHook = safetyhook::create_inline(update.get_first(), UpdateMatrices);
            // Mouse movement comes from the DirectInput hooks; the game places the cursor itself
            asi_debug::FreeCamera::AddMouse(0, 0);
            asi_debug::FreeCamera::speed = 50.0f;
            asi_debug::FreeCamera::maxSpeed = 5000.0f;
            asi_debug::AddMenuPage();
        };
    }
} DebugMenu;
#endif

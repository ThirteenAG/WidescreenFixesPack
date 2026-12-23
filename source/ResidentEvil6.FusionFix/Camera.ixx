module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

export module Camera;

import ComVars;

// The game's projection setup (near, far, vertical FOV, aspect) is used by every camera: gameplay, cutscenes,
// shadows and light shafts. The game is Hor+ by itself.
// - Near clip: at wider aspects the near plane of the screen's cameras is moved closer, so the wider view doesn't cut
//   into walls next to the camera. Square projections (shadow maps of spot lights) are left alone.
// - MAIN.FOVFactor scales the normal and vehicle gameplay cameras; scripted and weapon cameras keep their own FOV.
//   The factor is applied to the FOV of the camera's state, before the game blends it: the states of the player's
//   camera (uCameraQFPS) and the cameras of the controller (uCameraCtrl) change over the time the game's camera data
//   gives, and the scaled FOV changes with them.
// - Dashing has its own, wider view. The factor widens the normal view, and the dash adds the game's own difference of
//   the tangents to it, so a wide view doesn't grow further than the original does. Below 1.0 the difference is scaled
//   too, which keeps the original's proportion.

namespace
{
    const float* pFOVFactor = nullptr;

    // The camera data of the player's camera state: 0 and 1 are the normal states, the others belong to weapons
    struct CameraPlayData
    {
        int32_t cameraNo;
        int32_t cameraNoOld;
        int32_t nullType;
        int32_t padType;
        float padLimitAngle;
        int32_t priority;
        int32_t playState;
        int32_t cameraState;
        int32_t motionBlendNo;
        bool agentReady;
    };

    // uCameraQFPS: the rigs of its states, each with three poses (looking up, ahead and down), and the vertical look
    constexpr uint32_t QFPSLookBlend = 0x290; // -1 down, 1 up
    constexpr uint32_t QFPSNormalRig = 0x3B0;
    constexpr uint32_t RigFOV[] = { 0x44, 0x84, 0xC4 };
    constexpr int32_t StateDash = 1;

    constexpr float Radians = 3.14159265358979323846f / 180.0f;

    float GetViewAspect()
    {
        return IsSplitScreenActive() ? (float)SplitScreen::GetCurrentResX() / (float)SplitScreen::GetCurrentResY() : GetAspectRatio();
    }

    float HalfTangent(float fov)
    {
        return std::tan(fov * Radians * 0.5f);
    }

    // A vertical FOV in degrees from the wanted tangent, up to 150 degrees across; the game's own FOV may be wider
    float LimitFOV(float tangent, float fov)
    {
        const float limit = std::tan(150.0f * Radians * 0.5f) / GetViewAspect();
        return 2.0f * std::atan(std::min(tangent, std::max(HalfTangent(fov), limit))) / Radians;
    }

    float ScaleFOV(float fov)
    {
        return LimitFOV(HalfTangent(fov) * *pFOVFactor, fov);
    }

    // The FOV the camera's normal state has at the current look up or down
    float GetNormalFOV(uintptr_t camera)
    {
        auto pose = [&](int index) { return *(float*)(camera + QFPSNormalRig + RigFOV[index]); };
        const float look = *(float*)(camera + QFPSLookBlend);
        return std::lerp(pose(1), look > 0.0f ? pose(0) : pose(2), std::min(std::abs(look), 1.0f));
    }

    float ScaleDashFOV(uintptr_t camera, float fov)
    {
        const float normal = HalfTangent(GetNormalFOV(camera));
        return LimitFOV(normal * *pFOVFactor + (HalfTangent(fov) - normal) * std::min(*pFOVFactor, 1.0f), fov);
    }

    SafetyHookInline shSetPerspective = {};
    void __fastcall SetPerspective(float* matrix, void* edx, float zNear, float zFar, float fov, float aspect)
    {
        if (std::abs(aspect - 1.0f) > 0.01f)
        {
            const float diff = IsSplitScreenActive() ? SplitScreen::GetDiff() : GetDiff();
            if (std::isfinite(diff) && diff > 1.0f)
                zNear /= diff;
        }
        shSetPerspective.unsafe_fastcall(matrix, edx, zNear, zFar, fov, aspect);
    }

    // The class name of an MT Framework object: vtable slot 4 returns its type info, which holds the name at +4
    const char* GetClassName(void* object)
    {
        auto vtable = *(uintptr_t**)object;
        auto getDTI = (void* (__fastcall*)(void*))vtable[4];
        return *(const char**)((uintptr_t)getDTI(object) + 4);
    }
}

class Camera
{
public:
    Camera()
    {
        WFP::onInitEvent() += []()
        {
            pFOVFactor = &FixSettings().Float("MAIN.FOVFactor");

            auto pattern = hook::pattern("E8 ? ? ? ? 80 7D 10 00 74 23");
            shSetPerspective = safetyhook::create_inline(injector::GetBranchDestination(pattern.get_first()).as_int(), SetPerspective);

            // uCameraQFPS (esi): the view of the current state (edi, FOV +0x34) before it is blended with the previous one
            pattern = hook::pattern("8B 44 24 48 F3 0F 10 45 14 8B 53 0C 83 C4 10");
            static auto PlayerCameraHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (*pFOVFactor == 1.0f)
                    return;
                auto data = (const CameraPlayData*)regs.ebx;
                if (data->cameraState > 1 || data->agentReady)
                    return;
                float& fov = *(float*)(regs.edi + 0x34);
                fov = data->cameraState == StateDash ? ScaleDashFOV(regs.esi, fov) : ScaleFOV(fov);
            });

            // uCameraCtrl (esi): the active camera (eax) was copied, its FOV to +0xC0, before the controller blends it
            pattern = hook::pattern("8A 88 3D 01 00 00 88 8E 3D 01 00 00 83 FF 03");
            static auto VehicleCameraHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (*pFOVFactor == 1.0f || std::strcmp(GetClassName((void*)regs.eax), "uCameraVeh") != 0)
                    return;
                float& fov = *(float*)(regs.esi + 0xC0);
                fov = ScaleFOV(fov);
            });
        };
    }
} Camera;

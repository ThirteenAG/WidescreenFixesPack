module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <atomic>

export module Camera;

import Cutscenes;

// The projection. The game builds every projection with one function (matrix, near, far, vertical FOV in radians,
// aspect), so the 3D view is already Hor+ at any aspect.
// - Near clip: the near plane is moved closer (divided by 1.6) at every caller, so the camera doesn't see through walls
//   when it gets close to them, in co-op too.
// - MAIN.FOVFactor and MAIN.AimFOVFactor (live) scale the view's tangent, up to 150 degrees across. Each player's
//   camera controller (uCameraCtrl) takes its view from one of its cameras: the look camera behind the character, an
//   area, vehicle or scripted camera, or the weapon's scope. The factor is applied to the FOV it takes, before its
//   blends, so a change between walking and aiming follows the game's own transition. The look camera's aim rig (gun or
//   knife ready) uses the aiming factor, the scope keeps its zoom, everything else uses the gameplay factor. Cutscenes
//   keep their framing: most have their own camera (uMotionCamera), the others take the controller's view while the
//   game shows its cinema layout. Melee, grab and finisher cameras stay in the gameplay layout.
// - The dying screen (uEfCamDying) is an effect around the camera, sized for the game's own view: the game doubles its
//   scale for the split screen's wider views. With a changed field of view its scale follows the same tangent ratio,
//   so it keeps its look and covers the screen.

namespace
{
    injector::memory_pointer_raw pSetPerspective;
    void __fastcall SetPerspective(float* _this, void* edx, float zNear, float zFar, float fovY, float aspect)
    {
        zNear /= 1280.0f / 800.0f;
        return injector::fastcall<void(float*, void*, float, float, float, float)>::call(pSetPerspective, _this, edx, zNear, zFar, fovY, aspect);
    }

    // sBioCamera
    constexpr uint32_t ViewportCamera = 0x34;
    constexpr uint32_t ViewportSize = 0x5E0;
    constexpr uint32_t ViewportCount = 8;

    // uCameraBase
    constexpr uint32_t CamAspect = 0x20;
    constexpr uint32_t CamFOV = 0x24;       // degrees
    constexpr uint32_t CamTargetFOV = 0x1A0;

    // uCameraCtrl: the camera it takes its view from, the cameras of its blend and spring, and its own cameras
    constexpr uint32_t CtrlSource = 0x1B0;
    constexpr uint32_t CtrlBlend = 0x1C0;
    constexpr uint32_t CtrlSpring = 0x380;
    constexpr uint32_t CtrlLook = 0xE00;
    constexpr uint32_t CtrlWeapon = 0x2650;
    constexpr uint32_t CtrlCallback = 0x2DE0;

    constexpr uint32_t LookAimRig = 0x1B1;

    // uCameraCallback: the list of requested views, highest priority first
    constexpr uint32_t CallbackList = 0x250;
    constexpr uint32_t CallbackOwner = 0x08;
    constexpr uint32_t CallbackNext = 0x10;

    // uEfCam: the flag that picks the first view's camera instead of the second
    constexpr uint32_t EffectFlags = 0x07;

    GameRef<uintptr_t> BioCamera;

    std::atomic<bool> Changed{ false };

    template<class T>
    T& Field(uintptr_t object, uint32_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // The camera's class from its DTI (vtable slot 4 returns it; the name is at +4)
    bool IsController(uintptr_t camera)
    {
        const auto getDTI = Field<uintptr_t(__fastcall*)(uintptr_t, void*)>(Field<uintptr_t>(camera, 0), 4 * 4);
        return std::string_view(Field<const char*>(getDTI(camera, nullptr), 4)) == "uCameraCtrl";
    }

    bool IsScope(uintptr_t controller)
    {
        const auto callback = controller + CtrlCallback;
        if (Field<uintptr_t>(controller, CtrlSource) != callback)
            return false;
        const auto view = Field<uintptr_t>(Field<uintptr_t>(callback, CallbackList), CallbackNext);
        return view && Field<uintptr_t>(view, CallbackOwner) == controller + CtrlWeapon;
    }

    bool IsAiming(uintptr_t controller)
    {
        const auto look = controller + CtrlLook;
        return Field<uintptr_t>(controller, CtrlSource) == look && Field<uint8_t>(look, LookAimRig);
    }

    float ScaleFOV(float fov, float aspect, float factor)
    {
        constexpr float degrees = 3.14159265358979323846f / 180.0f;
        if (factor == 1.0f || fov <= 0.0f || fov >= 180.0f || aspect <= 0.0f)
            return fov;
        const auto tangent = std::tan(fov * 0.5f * degrees) * std::clamp(factor, 0.5f, 2.0f);
        const auto maximum = std::tan(75.0f * degrees) / aspect;
        return 2.0f * std::atan(std::min(tangent, maximum)) / degrees;
    }

    // The FOV the controller takes from its current camera
    float TargetFOV(uintptr_t controller)
    {
        static auto& fFOVFactor = FixSettings().Float("MAIN.FOVFactor");
        static auto& fAimFOVFactor = FixSettings().Float("MAIN.AimFOVFactor");
        const auto fov = Field<float>(Field<uintptr_t>(controller, CtrlSource), CamTargetFOV);
        if (IsScope(controller) || Cutscenes::IsActive())
            return fov;
        return ScaleFOV(fov, Field<float>(controller, CamAspect), IsAiming(controller) ? fAimFOVFactor : fFOVFactor);
    }

    // The tangent ratio between the field of view the effect's camera shows and the game's own
    float EffectRatio(uintptr_t effect)
    {
        static auto& fFOVFactor = FixSettings().Float("MAIN.FOVFactor");
        static auto& fAimFOVFactor = FixSettings().Float("MAIN.AimFOVFactor");
        if (fFOVFactor == 1.0f && fAimFOVFactor == 1.0f)
            return 1.0f;

        const auto index = (Field<uint8_t>(effect, EffectFlags) & 1) ? 0 : 1;
        const auto camera = Field<uintptr_t>(BioCamera, ViewportCamera + index * ViewportSize);
        if (!camera || !IsController(camera))
            return 1.0f;

        constexpr float degrees = 3.14159265358979323846f / 180.0f;
        const auto fov = Field<float>(Field<uintptr_t>(camera, CtrlSource), CamTargetFOV);
        const auto scaled = TargetFOV(camera);
        if (scaled == fov || fov <= 0.0f || fov >= 180.0f)
            return 1.0f;
        return std::tan(scaled * 0.5f * degrees) / std::tan(fov * 0.5f * degrees);
    }
}

export namespace Camera
{
    void Init()
    {
        [&]()
        {
            auto pattern = hook::pattern("E8 ? ? ? ? 83 BE ? ? ? ? ? 8B C7");

            pSetPerspective = injector::GetBranchDestination(pattern.get_first());
            injector::MakeCALL(pattern.get_first(), SetPerspective, true);
            injector::MakeCALL(hook::get_pattern("E8 ? ? ? ? 8B C6 5E 8B E5 5D C2 04 00 CC CC CC CC CC CC CC CC CC 55"), SetPerspective, true);
            injector::MakeCALL(hook::get_pattern("E8 ? ? ? ? 80 BF ? ? ? ? ? 74 0E"), SetPerspective, true);
            injector::MakeCALL(hook::get_pattern("E8 ? ? ? ? F3 0F 10 AC 24 ? ? ? ? F3 0F 10 84 24 ? ? ? ? F3 0F 10 A4 24"), SetPerspective, true);
            injector::MakeCALL(hook::get_pattern("E8 ? ? ? ? 8D 97 ? ? ? ? 52 8D 87"), SetPerspective, true);
            injector::MakeCALL(hook::get_pattern("E8 ? ? ? ? 8B C6 5E 8B E5 5D C2 04 00 CC CC CC CC CC CC CC CC CC 83 EC 28"), SetPerspective, true);
            injector::MakeCALL(hook::get_pattern("E8 ? ? ? ? F3 0F 10 44 24 ? F3 0F 10 4C 24 ? F3 0F 10 7C 24 ? 0F 28 D1"), SetPerspective, true);
        }();

        // The controller copied its camera's FOV (esi = controller)
        auto pattern = hook::pattern("D9 80 A0 01 00 00 D9 9E A0 01 00 00 8A 88 62 01 00 00");
        static auto TargetFOVHook = safetyhook::create_mid(pattern.get_first(12), [](SafetyHookContext& regs)
        {
            Field<float>(regs.esi, CamTargetFOV) = TargetFOV(regs.esi);
        });

        // The controllers stand still while the game is paused, so a changed setting goes straight to their views
        // (the camera manager's update, every frame; esi = manager)
        pattern = hook::pattern("8B 86 08 30 00 00 85 C0 74 1A 8B 40 04 83 E0 07 83 F8 02");
        static auto ManagerHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
        {
            if (!Changed.exchange(false))
                return;
            for (uint32_t i = 0; i < ViewportCount; ++i)
            {
                const auto camera = Field<uintptr_t>(regs.esi, ViewportCamera + i * ViewportSize);
                if (!camera || !IsController(camera))
                    continue;
                const auto fov = TargetFOV(camera);
                for (auto offset : { CamTargetFOV, CamFOV, CtrlBlend + CamFOV, CtrlSpring + CamFOV })
                    Field<float>(camera, offset) = fov;
            }
        });
        FixSettings().OnChange("MAIN.FOVFactor", [] { Changed = true; });
        FixSettings().OnChange("MAIN.AimFOVFactor", [] { Changed = true; });

        // The dying screen's scale, every frame, after the game's split screen doubling (esi = effect, xmm0 = scale)
        BioCamera.SetAddress(*hook::get_pattern<uintptr_t*>("8B 0D ? ? ? ? F3 0F 59 F1 F3 0F 11 7C 24", 2));
        pattern = hook::pattern("F3 0F 59 05 ? ? ? ? 8B AE 10 02 00 00 F3 0F 11 86 08 01 00 00");
        static auto DyingScaleHook = safetyhook::create_mid(pattern.get_first(8), [](SafetyHookContext& regs)
        {
            regs.xmm0.f32[0] *= EffectRatio(regs.esi);
        });
    }
}

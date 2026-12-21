module;

#include <stdafx.h>
#include "overlay/DebugPage.hpp"

export module Camera;

import ComVars;

export namespace THPS4Camera
{
    inline float Limit(float corrected, float factor)
    {
        if (!std::isfinite(corrected) || !std::isfinite(factor) || factor == 1.0f)
            return corrected;
        return std::clamp(corrected * std::clamp(factor, 0.5f, 2.0f), 1.0f, std::max(150.0f, corrected));
    }
}

export namespace THPS4Camera
{
    uintptr_t SkaterType = 0;

    float Correct(uintptr_t camera, float fov, float value)
    {
        float factor = 1.0f;
        if (SkaterType && *reinterpret_cast<uintptr_t*>(camera) == SkaterType && CameraLayout.is_initialized() && NativeZoomScale.is_initialized() &&
            std::abs(NativeZoomScale.get() - 1.0f) < 0.001f)
        {
            const int mode = *reinterpret_cast<int*>(camera + 0xBC);
            const auto skater = *reinterpret_cast<uintptr_t*>(camera + 0xC4);
            if (mode >= 1 && mode <= 4 && skater && *reinterpret_cast<uint8_t*>(skater + 13624))
            {
                const float baseline = *reinterpret_cast<float*>(camera + 0xE8) * (CameraLayout.get() == 1 ? 0.5f : 1.0f);
                const float nativeFov = *reinterpret_cast<float*>(camera + 0xA0);
                const auto animations = *reinterpret_cast<uintptr_t*>(skater + 14300);
                const auto first = animations ? *reinterpret_cast<uintptr_t*>(animations + 0x4C) : 0;
                const bool animated = first && *reinterpret_cast<int*>(first + 4) != -1;
                if (!animated && std::abs(nativeFov - baseline) < 0.001f && std::isfinite(value))
                    factor = std::clamp(value, 0.5f, 2.0f);
            }
        }
        return Limit(AdjustFOV(fov, Screen.fAspectRatio), factor);
    }

    void Init()
    {
        auto type = hook::pattern("C7 06 ? ? ? ? 89 9E BC 00 00 00 39 1D");
        auto layout = hook::pattern("8B F9 E8 ? ? ? ? 48 6A 00 74 ? 48 74 ? 68 ? ? ? ? EB ? 68 ? ? ? ? EB ? 68 ? ? ? ? E8");
        auto scale = hook::pattern("E8 ? ? ? ? D9 44 24 04 D9 F2 DD D8 D9 54 24 04 DE C9 D9 E8 D9 F3");
        auto animation = hook::pattern("51 53 8B D9 55 56 8B 43 4C 57 83 CF FF 33 C9 39 78 04 74 ? 85 C0 74 ? 8B 40 0C 41");
        (void)animation.get_first();
        auto layoutGetter = injector::GetBranchDestination(layout.get_first(2)).as_int();
        auto scaleGetter = injector::GetBranchDestination(scale.get_first()).as_int();
        CameraLayout.SetAddress(*reinterpret_cast<int**>(layoutGetter + 1));
        NativeZoomScale.SetAddress(*reinterpret_cast<float**>(scaleGetter + 2));
        SkaterType = *type.get_first<uintptr_t>(2);
    }
}

// Debug builds: a free camera on the skater camera (Ctrl+B) and moving the skater from the debug menu
namespace THPS4FreeCamera
{
    SafetyHookInline UpdateHook;
    uintptr_t Flown = 0;
    ULONGLONG FlownSeen = 0;
    std::atomic<uintptr_t> Skater{ 0 };
    std::mutex TeleportMutex;
    std::optional<asi_debug::Vector> PendingTeleport;

    // The skater camera's update writes the camera position (+0x50) and rotation rows (right +0x60, up +0x70,
    // back +0x80); it keeps its own copy of the rotation, so the next update starts from the game's view
    constexpr size_t CameraPosition = 0x50;
    constexpr size_t CameraRight = 0x60;
    constexpr size_t CameraUp = 0x70;
    constexpr size_t CameraBack = 0x80;
    constexpr size_t CameraSkater = 0xC4;
    // The skater's position, its physics state (position, old position, previous position) and its restart copy
    constexpr size_t SkaterPosition = 0x40;
    constexpr size_t SkaterState = 0x634;
    constexpr size_t SkaterRestartPosition = 0x3354;

    asi_debug::Vector& Field(uintptr_t base, size_t offset)
    {
        return *reinterpret_cast<asi_debug::Vector*>(base + offset);
    }

    void Teleport(uintptr_t skater, const asi_debug::Vector& position)
    {
        const auto state = *reinterpret_cast<uintptr_t*>(skater + SkaterState);
        for (size_t offset : { 0x00, 0x10, 0x20 })
            Field(state, offset) = position;
        Field(skater, SkaterRestartPosition) = position;
        Field(skater, SkaterPosition) = position;
    }

    void Fly(uintptr_t camera)
    {
        if (THPS4Camera::SkaterType == 0 || *reinterpret_cast<uintptr_t*>(camera) != THPS4Camera::SkaterType)
            return;
        // Split screen: only one view flies; another takes over once it stops updating (level change)
        const auto tick = GetTickCount64();
        if (Flown && Flown != camera && tick - FlownSeen < 250)
            return;
        Flown = camera;
        FlownSeen = tick;

        const auto skater = *reinterpret_cast<uintptr_t*>(camera + CameraSkater);
        Skater = skater;
        {
            std::lock_guard lock(TeleportMutex);
            if (PendingTeleport && skater)
                Teleport(skater, *PendingTeleport);
            PendingTeleport.reset();
        }

        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        asi_debug::FreeCamera::window = WindowedModeWrapper::GameHWND;
        auto position = Field(camera, CameraPosition);
        auto forward = Field(camera, CameraBack) * -1.0f;
        asi_debug::Vector up{ 0.0f, 1.0f, 0.0f };
        if (asi_debug::FreeCamera::Update(dt, position, forward, up))
        {
            Field(camera, CameraPosition) = position;
            Field(camera, CameraRight) = forward.Cross(up).Normalized();
            Field(camera, CameraUp) = up;
            Field(camera, CameraBack) = forward * -1.0f;
            FreeCameraFlight = GetTickCount64();
        }
    }

    double __fastcall Update(uintptr_t camera, void*, int instant)
    {
        const auto result = UpdateHook.thiscall<double>(camera, instant);
        Fly(camera);
        return result;
    }

    void Install()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        // The skater camera's update
        auto update = hook::pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 8A 44 24 10 64 89 25 00 00 00 00 81 EC 2C 03 00 00 84 C0 56 8B F1");
        UpdateHook = safetyhook::create_inline(update.get_first(), Update);
        if (!UpdateHook)
            std::terminate();
        asi_debug::Menu::SetTeleport({
            [](asi_debug::Vector& position)
            {
                const auto skater = Skater.load();
                if (skater)
                    position = Field(skater, SkaterPosition);
                return skater != 0;
            },
            [](const asi_debug::Vector& position)
            {
                std::lock_guard lock(TeleportMutex);
                PendingTeleport = position;
            } });
        asi_debug::FreeCamera::speed = 300.0f;
        asi_debug::FreeCamera::maxSpeed = 3000.0f;
        asi_debug::AddMenuPage();
    }
}

export void InstallFreeCamera()
{
    THPS4FreeCamera::Install();
}

export void InstallAspectRatio()
{
    hook::pattern pattern("");
    //Aspect Ratio
    pattern = hook::pattern("68 ? ? ? ? E8 ? ? ? ? 33 FF 57 68"); //4616E2
    injector::WriteMemory<float>(pattern.get_first<float>(1), Screen.fAspectRatio, true);
}

export void InstallCameraFix(const float* factor)
{
    static const float* cameraFactor = factor;
    hook::pattern pattern("");
    THPS4Camera::Init();
    //FOV
    pattern = hook::pattern("D9 96 A4 00 00 00 5E 59 C3");
    struct FovHook
    {
        void operator()(injector::reg_pack& regs)
        {
            float fov = 0.0f;
            _asm { fstp dword ptr[fov] }
            fov = THPS4Camera::Correct(regs.esi, fov, *cameraFactor);
            *reinterpret_cast<float*>(regs.esi + 0xA4) = fov;
            _asm { fld dword ptr[fov] }
        }
    };
    injector::MakeInline<FovHook>(pattern.get_first(0), pattern.get_first(6));
}

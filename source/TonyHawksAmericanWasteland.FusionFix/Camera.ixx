module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "Shared/TonyHawk/Camera.hpp"
#include "overlay/DebugPage.hpp"

export module Camera;

import ComVars;
import Cinema;
import Controller;

// Debug builds: a free camera on the skater's camera (Ctrl+B) and moving the skater from the debug menu
namespace THAWFreeCamera
{
    SafetyHookInline UpdateHook;
    uintptr_t Flown = 0;
    ULONGLONG FlownSeen = 0;
    std::atomic<uintptr_t> Skater{ 0 };
    std::mutex TeleportMutex;
    std::optional<asi_debug::Vector> PendingTeleport;

    // A camera component copies its view (position +0x68, rotation rows right +0x88, up +0x98, back +0xA8) into the
    // camera that renders; the skater camera writes that view earlier in the frame
    constexpr size_t ComponentView = 0x0C;
    constexpr size_t ComponentCamera = 0x18;
    constexpr size_t ViewPosition = 0x68;
    constexpr size_t ViewRight = 0x88;
    constexpr size_t ViewUp = 0x98;
    constexpr size_t ViewBack = 0xA8;
    constexpr size_t SkaterPosition = 0x68;
    constexpr size_t SkaterOldPosition = 0x78;

    // Tells the object's components it moved without travelling (physics resyncs to the new position)
    void(__fastcall* SetTeleported)(uintptr_t, void*, bool) = nullptr;

    asi_debug::Vector& Field(uintptr_t base, size_t offset)
    {
        return *reinterpret_cast<asi_debug::Vector*>(base + offset);
    }

    void Fly(uintptr_t component)
    {
        // The rendering camera of a skater camera in gameplay (TonyCamera's map)
        const auto camera = *reinterpret_cast<uintptr_t*>(component + ComponentCamera);
        auto entry = TonyCamera::Cameras.find(camera);
        if (entry == TonyCamera::Cameras.end() || !entry->second.gameplay || !entry->second.component)
            return;
        // Split screen: only one view flies; another takes over once it stops updating (level change)
        const auto tick = GetTickCount64();
        if (Flown && Flown != camera && tick - FlownSeen < 250)
            return;
        Flown = camera;
        FlownSeen = tick;

        const auto skater = *reinterpret_cast<uintptr_t*>(entry->second.component + TonyCamera::Native.skaterOffset);
        Skater = skater;
        {
            std::lock_guard lock(TeleportMutex);
            if (PendingTeleport && skater)
            {
                Field(skater, SkaterPosition) = *PendingTeleport;
                Field(skater, SkaterOldPosition) = *PendingTeleport;
                SetTeleported(skater, nullptr, true);
            }
            PendingTeleport.reset();
        }

        static LARGE_INTEGER frequency{}, last{};
        LARGE_INTEGER now{};
        if (!frequency.QuadPart)
            QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&now);
        const float dt = last.QuadPart ? float(double(now.QuadPart - last.QuadPart) / double(frequency.QuadPart)) : 0.0f;
        last = now;

        const auto view = *reinterpret_cast<uintptr_t*>(component + ComponentView);
        auto position = Field(view, ViewPosition);
        auto forward = Field(view, ViewBack) * -1.0f;
        asi_debug::Vector up{ 0.0f, 1.0f, 0.0f };
        if (asi_debug::FreeCamera::Update(dt, position, forward, up))
        {
            Field(view, ViewPosition) = position;
            Field(view, ViewRight) = forward.Cross(up).Normalized();
            Field(view, ViewUp) = up;
            Field(view, ViewBack) = forward * -1.0f;
            THAWController::FreeCameraFlight = GetTickCount64();
        }
    }

    void __fastcall Update(uintptr_t component, void*)
    {
        Fly(component);
        UpdateHook.thiscall<void>(component);
    }

    void Install()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        // The camera component's update: copies its view into the rendering camera
        auto update = hook::pattern("83 EC 50 56 8B F1 8B 46 0C F3 0F 10 40 68");
        UpdateHook = safetyhook::create_inline(update.get_first(), Update);
        SetTeleported = hook::pattern("FF 25 ? ? ? ? 8A 44 24 04 83 CA 08 84 C0 89 91 20 01 00 00 74").get_first<void(__fastcall)(uintptr_t, void*, bool)>();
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

export void InstallCameraFix()
{
    hook::pattern pattern("");
    TonyCamera::Install(
        {
            "THAW",
            "F3 0F 11 24 24 8B 44 24 14 8B 48 18 E8 ? ? ? ? 8B 44 24 2C 83 C0 FB 83 F8 07 77 ? FF 24 85",
            12, 0x0,
            "C7 06 ? ? ? ? F3 0F 11 86 D4 00 00 00 E8 ? ? ? ? D9 96 C0 00 00 00",
            "8B F1 8B 86 84 01 00 00 85 C0 0F 84 ? ? ? ? 8B 86 8C 01 00 00 85 C0 74 ? 8B 40 2C",
            "E8 ? ? ? ? D9 44 24 04 8B CE D9 F2 DD D8 D9 54 24 04 D8 B6 D4 00 00 00 DE C9",
            0xc0, 0xd4, 0x184, 0xd8, 0x18c, 0x130
        }, FixSettings());
    pattern = hook::pattern("D9 9E C4 00 00 00 E8 ? ? ? ? D9 86 C4 00 00 00 5E 59 C3");
    struct FovHook
    {
        void operator()(injector::reg_pack& regs)
        {
            float fov = 0.0f;
            _asm { fstp dword ptr[fov] }
            *reinterpret_cast<float*>(regs.esi + 0xC4) = TonyCamera::Correct(regs.esi, fov, THAWCinema::FovAspect(Screen.fAspectRatio));
        }
    };
    injector::MakeInline<FovHook>(pattern.get_first(), pattern.get_first(6));
}

export void InstallFreeCamera()
{
    THAWFreeCamera::Install();
}

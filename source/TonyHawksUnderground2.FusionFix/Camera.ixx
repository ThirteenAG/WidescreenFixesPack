module;

#include <stdafx.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include "FixSettings.hpp"
#include "Shared/TonyHawk/Camera.hpp"
#include "Shared/TonyHawk/RawMouse.hpp"
#include "Shared/TonyHawk/PadPrompts.hpp"
#include "overlay/DebugPage.hpp"

export module Camera;

import ComVars;
import Frame;
import Frontend;
import Window;

namespace THUG2RawMouse
{
    SafetyHookInline LookUpdate, LookLock;
    SafetyHookMid MouseState;
    float (__cdecl* NativeMouseAxis)(const int32_t*, int, int) = nullptr;
    size_t LookOffset = 0;
    uintptr_t LookOwner = 0;
    ULONGLONG LastLook = 0;

    void Frame(HWND window, bool blocked)
    {
        TonyRawMouse::Frame(window, blocked, L"THUG2RawMouse", []()
        {
            if (!std::any_of(TonyCamera::Cameras.begin(), TonyCamera::Cameras.end(), [](const auto& entry) { return entry.second.gameplay; }))
                return false;
            THUG2Menu::Weak menu;
            menu.Find(THUG2Menu::Checksum("current_menu_anchor"));
            return !menu.Get();
        });
    }

    float __cdecl MouseAxis(const int32_t* state, int negative, int positive)
    {
        if (TonyRawMouse::Gameplay.load(std::memory_order_relaxed) && TonyRawMouse::Enabled.load(std::memory_order_relaxed) &&
            TonyRawMouse::Seen.load(std::memory_order_acquire))
        {
            std::array<int32_t, 5> copy{};
            std::copy_n(state, copy.size(), copy.begin());
            copy[0] = copy[1] = 0;
            return NativeMouseAxis(copy.data(), negative, positive);
        }
        return NativeMouseAxis(state, negative, positive);
    }

    void __fastcall SetLookLock(uintptr_t look, void*, uint8_t locked)
    {
        if (LookOwner == look)
            LookOwner = 0;
        LookLock.thiscall<void>(look, locked);
    }

    void __fastcall UpdateLook(uintptr_t look, void*)
    {
        bool active = false, ownerAlive = false;
        for (const auto& [camera, owner] : TonyCamera::Cameras)
        {
            if (!owner.component)
                continue;
            const auto componentLook = *reinterpret_cast<uintptr_t*>(owner.component + LookOffset);
            ownerAlive |= componentLook == LookOwner;
            active |= componentLook == look && owner.gameplay;
        }
        if (!ownerAlive)
            LookOwner = 0;
        auto* locked = reinterpret_cast<uint8_t*>(look + 0x18);
        auto* animated = reinterpret_cast<uint8_t*>(look + 0x19);
        if (LookOwner == look && !*locked)
            LookOwner = 0;
        const bool allowed = active && TonyRawMouse::Gameplay.load(std::memory_order_relaxed) &&
            TonyRawMouse::Enabled.load(std::memory_order_relaxed) && !*animated;
        std::array<int64_t, 2> delta{};
        if (active)
        {
            delta = TonyRawMouse::TakeMotion();
        }
        const auto [x, y] = delta;
        const auto now = GetTickCount64();
        if (allowed && (x || y) && (!*locked || LookOwner == look))
        {
            *locked = 1;
            LookOwner = look;
            LastLook = now;
            const float configured = TonyRawMouse::Sensitivity.load(std::memory_order_relaxed);
            const float sensitivity = (std::isfinite(configured) ? std::clamp(configured, 0.1f, 5.0f) : 1.0f) * 0.0025f;
            auto* pitch = reinterpret_cast<float*>(look + 0x20);
            auto* yaw = reinterpret_cast<float*>(look + 0x24);
            *yaw = std::remainder(*yaw - static_cast<float>(x) * sensitivity, 6.283185307f);
            *pitch = std::clamp(*pitch + static_cast<float>(y) * sensitivity * (TonyRawMouse::InvertY.load(std::memory_order_relaxed) ? 1.0f : -1.0f), -0.7f, 0.98f);
        }
        if (LookOwner == look && (!allowed || !TonyRawMouse::Seen.load(std::memory_order_acquire) || now - LastLook >= 1500))
        {
            if (!*animated)
                *locked = 0;
            LookOwner = 0;
        }
        LookUpdate.thiscall<void>(look);
    }

    void Install()
    {
        TonyRawMouse::InstallSettings(FixSettings());
        auto mouseState = hook::pattern("68 ? ? ? ? A3 ? ? ? ? A1 ? ? ? ? 6A 14 89 0D ? ? ? ? 89 15 ? ? ? ? 8B 08 50 FF 51 24 8B 0D ? ? ? ? 85 C9");
        static const auto* nativeState = *mouseState.get_first<int32_t*>(1);
        MouseState = safetyhook::create_mid(mouseState.get_first(35), [](SafetyHookContext& regs)
        {
            if (THUG2Device::FreeCameraBlocksInput() && SUCCEEDED(static_cast<HRESULT>(regs.eax)))
            {
                // The free camera turns with the mouse; the game sees it still
                auto* state = const_cast<int32_t*>(nativeState);
                asi_debug::FreeCamera::AddMouse(state[0], state[1]);
                std::fill_n(state, 4, 0);
            }
            TonyRawMouse::ReadRelativeState(nativeState, static_cast<HRESULT>(regs.eax));
        });
        auto cameraX = hook::pattern("8B 8F ? ? ? ? 8B 97 ? ? ? ? 51 52 55 E8 ? ? ? ? D8 0D ? ? ? ? 83 C4 0C E8 ? ? ? ? 66 85 C0 74 ? 8A 0D ? ? ? ? 84 C9 0F BF C0 74 ? F7 D8 66 89 46 12");
        auto cameraY = hook::pattern("66 89 46 12 8B 87 ? ? ? ? 8B 8F ? ? ? ? 50 51 55 E8 ? ? ? ? D8 0D ? ? ? ? 83 C4 0C");
        NativeMouseAxis = reinterpret_cast<decltype(NativeMouseAxis)>(injector::GetBranchDestination(cameraX.get_first(15)).as_int());
        injector::MakeCALL(cameraX.get_first(15), MouseAxis, true);
        injector::MakeCALL(cameraY.get_first(19), MouseAxis, true);
        auto component = hook::pattern("56 8B F1 8B 4E 0C 68 2D 12 C7 81 E8 ? ? ? ? 89 86 ? ? ? ? 5E C3");
        LookOffset = *component.get_first<uint32_t>(18);
        auto update = hook::pattern("83 EC 08 56 57 6A 00 68 ? ? ? ? 8B F1 E8 ? ? ? ? 8B 7E 40 83 C4 08 85 C0");
        auto lock = hook::pattern("8A 44 24 04 88 41 18 C2 04 00");
        LookUpdate = safetyhook::create_inline(update.get_first(), UpdateLook);
        LookLock = safetyhook::create_inline(lock.get_first(), SetLookLock);
        if (!MouseState || !LookUpdate || !LookLock)
            std::terminate();
        THUG2Device::MouseFrame = Frame;
        THUG2Device::MouseMessage = TonyRawMouse::Message;
    }
}

// Debug builds: a free camera on the skater's camera (Ctrl+B) and moving the skater from the debug menu
namespace THUG2FreeCamera
{
    SafetyHookInline UpdateHook, PadHook;
    uintptr_t Flown = 0;
    ULONGLONG FlownSeen = 0;
    std::atomic<uintptr_t> Skater{ 0 };
    std::mutex TeleportMutex;
    std::optional<asi_debug::Vector> PendingTeleport;

    // A camera component copies its view (position +0x4C, rotation rows right +0x6C, up +0x7C, back +0x8C) into the
    // camera that renders; the skater camera writes that view earlier in the frame
    constexpr size_t ComponentView = 0x0C;
    constexpr size_t ComponentCamera = 0x18;
    constexpr size_t ViewPosition = 0x4C;
    constexpr size_t ViewRight = 0x6C;
    constexpr size_t ViewUp = 0x7C;
    constexpr size_t ViewBack = 0x8C;
    constexpr size_t SkaterPosition = 0x4C;
    constexpr size_t SkaterOldPosition = 0x5C;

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
            THUG2Device::FreeCameraFlight = GetTickCount64();
        }
    }

    void __fastcall Update(uintptr_t component, void*)
    {
        Fly(component);
        UpdateHook.thiscall<void>(component);
    }

    // The pad: a DIJOYSTATE2 per port, axes -1000..1000. While the camera flies the game sees a pad at rest.
    uint8_t* __cdecl PadPoll(int port)
    {
        auto state = PadHook.ccall<uint8_t*>(port);
        if (state && THUG2Device::FreeCameraBlocksInput())
        {
            std::memset(state, 0, sizeof(DIJOYSTATE2));
            std::memset(state + offsetof(DIJOYSTATE2, rgdwPOV), 0xFF, sizeof(DIJOYSTATE2::rgdwPOV));
        }
        return state;
    }

    void Install()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        // The camera component's update: copies its view into the rendering camera
        auto update = hook::pattern("83 EC 50 56 8B F1 8B 46 0C 8B 48 4C 89 4C 24 04");
        UpdateHook = safetyhook::create_inline(update.get_first(), Update);
        SetTeleported = hook::pattern("8B 91 04 01 00 00 8A 44 24 04 83 CA 08 84 C0 89 91 04 01 00 00 74 1A 56").get_first<void(__fastcall)(uintptr_t, void*, bool)>();
        // On top of the pad prompts' hook of the same poll
        PadHook = safetyhook::create_inline(TonyPad::PadHook.target_address(), PadPoll);
        if (!UpdateHook || !PadHook)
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
    // FOV and its native projection/culling scale use the same corrected angle.
    TonyCamera::Install(
        {
            "THUG2",
            "8B 54 24 20 8B 4A 18 E8 ? ? ? ? 8B 44 24 38 83 C0 FB 83 F8 07 77 ? FF 24 85",
            7, 0x0,
            "C7 06 ? ? ? ? 89 BE C0 00 00 00 E8 ? ? ? ? D9 9E AC 00 00 00 8B CE E8",
            "8B F1 8B 86 70 01 00 00 33 ED 3B C5 0F 84 ? ? ? ? 8B 86 78 01 00 00 3B C5 74 ? 8B 40 2C",
            "E8 ? ? ? ? D9 44 24 04 D9 F2 DD D8 D9 54 24 04 D8 B6 C0 00 00 00 DE C9",
            0xac, 0xc0, 0x170, 0xbc, 0x178, 0x118
        }, FixSettings());
    pattern = hook::pattern("D9 96 B0 00 00 00 D8 0D ? ? ? ? D9 F2 DD D8");
    struct FovHook
    {
        void operator()(injector::reg_pack& regs)
        {
            float fov = 0.0f;
            _asm { fstp dword ptr[fov] }
            fov = TonyCamera::Correct(regs.esi, fov, THUG2Frame::FovAspect());
            *reinterpret_cast<float*>(regs.esi + 0xB0) = fov;
            _asm { fld dword ptr[fov] }
        }
    };
    injector::MakeInline<FovHook>(pattern.get_first(), pattern.get_first(6));
    THUG2RawMouse::Install();
}

export void InstallFreeCamera()
{
    THUG2FreeCamera::Install();
}

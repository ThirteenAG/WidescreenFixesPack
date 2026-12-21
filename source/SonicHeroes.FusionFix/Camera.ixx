module;

#include <stdafx.h>
#include <minidx8/d3d8.h>
#ifdef ASI_OVERLAY
#include "overlay/OverlayD3D8.hpp"
#include "overlay/DebugPage.hpp"
#include <chrono>
#endif

export module Camera;

import ComVars;
import Hud;

export namespace GameplayFov
{
    inline std::atomic<float> Factor{ 1.0f };
    inline std::atomic<bool> ProjectionAdjusted{ false };
    inline std::atomic<bool> RefreshPending{ true };
    inline uintptr_t(__cdecl* CurrentCamera)() = nullptr;
    inline void(__cdecl* MarkDirty)(uintptr_t) = nullptr;
    inline bool(__cdecl* SetTransform)(int, const D3DMATRIX*) = nullptr;

}

#ifdef ASI_OVERLAY
namespace
{
    using Flight = asi_debug::FreeCamera;
    using Vec = asi_debug::Vector;
    asi_overlay::D3D8Overlay overlay;
    SafetyHookInline beginHook, endHook, inputHook;
    uint8_t* firstPacket = nullptr;
    uintptr_t activeCamera = 0, activeFrame = 0;
    bool updated = false;
    struct Matrix
    {
        Vec left;
        uint32_t flags;
        Vec up;
        uint32_t pad1;
        Vec forward;
        uint32_t pad2;
        Vec eye;
        uint32_t pad3;
    };
    static_assert(sizeof(Matrix) == 64);
    Matrix original;
    float flightFactor = 0;

    bool Playing()
    {
        auto state = GameplayState.get();
        return state && *reinterpret_cast<int*>(state + 0x38) == 2;
    }

    uintptr_t* players = nullptr;
    void* setPose = nullptr;
    std::optional<Vec> pendingMove, leaderPosition;

    void MovePlayer(int index, const Vec* position)
    {
        // A null rotation preserves facing. Slot zero updates the live pose and history.
        __asm
        {
            mov eax, index
            mov esi, position
            xor ecx, ecx
            push 0
            call dword ptr [setPose]
        }
    }

    void UpdateTeam()
    {
        leaderPosition.reset();
        auto target = std::exchange(pendingMove, std::nullopt);
        if (!Playing() || !players[0])
            return;
        auto team = *reinterpret_cast<uintptr_t*>(players[0] + 0xCC);
        if (!team)
            return;
        auto count = *reinterpret_cast<uint8_t*>(team + 0x39);
        auto leader = *reinterpret_cast<uint8_t*>(team + 0x3A);
        auto members = reinterpret_cast<uint8_t*>(team + 0x110);
        if (count > 3 || leader >= count)
            return;
        for (int i = 0; i < count; ++i)
        {
            if (members[i] >= 8 || !players[members[i]] ||
                *reinterpret_cast<uintptr_t*>(players[members[i]] + 0xCC) != team)
                return;
        }
        leaderPosition = *reinterpret_cast<Vec*>(players[members[leader]] + 0x114);
        if (target)
        {
            auto delta = *target - *leaderPosition;
            for (int i = 0; i < count; ++i)
            {
                auto index = members[i];
                auto position = *reinterpret_cast<Vec*>(players[index] + 0x114) + delta;
                MovePlayer(index, &position);
            }
            leaderPosition = target;
        }
    }

    void Restore()
    {
        *reinterpret_cast<Matrix*>(activeFrame + 0x10) = original;
        GameplayFov::MarkDirty(activeFrame);
        activeCamera = 0;
        flightFactor = 0;
    }

    uintptr_t __cdecl Begin(uintptr_t camera)
    {
        if (!activeCamera && camera && Playing() && !SonicHud::Drawing && camera == GameplayFov::CurrentCamera() &&
            *reinterpret_cast<int*>(camera + 0x14) == 1)
        {
            auto frame = *reinterpret_cast<uintptr_t*>(camera + 4);
            if (frame && *reinterpret_cast<uintptr_t*>(frame + 0xA0) == frame)
            {
                auto& view = *reinterpret_cast<Matrix*>(frame + 0x10);
                // The scene starts with an identity pass on the same camera.
                if ((view.flags & 0x20000) || (view.eye.x == 0 && view.eye.y == 0 && view.eye.z == 0))
                    return beginHook.unsafe_ccall<uintptr_t>(camera);
                using Clock = std::chrono::steady_clock;
                static auto last = Clock::now();
                const auto now = Clock::now();
                const float dt = std::chrono::duration<float>(now - last).count();
                last = now;
                Vec eye = view.eye, forward = view.forward, up{ 0, 1, 0 };
                const auto scale = *reinterpret_cast<float*>(camera + 0x74);
                float fov = std::atan2(GameplayFov::Factor.load(), scale) * 114.59156f;
                bool flying = Flight::Active();
                if (!updated)
                {
                    updated = true;
                    flying = Flight::Update(dt, eye, forward, up, &fov);
                }
                else if (flying)
                {
                    eye = Flight::Position();
                    forward = Flight::Forward();
                    up = forward.Cross(up).Normalized().Cross(forward);
                    if (Flight::fov > 0)
                        fov = Flight::fov;
                }
                if (flying)
                {
                    activeCamera = camera;
                    activeFrame = frame;
                    original = view;
                    // RenderWare negates the first axis when building the Direct3D view.
                    view.left = up.Cross(forward).Normalized();
                    view.up = up;
                    view.forward = forward;
                    view.eye = eye;
                    view.flags = 3;
                    if (Flight::fov > 0)
                        flightFactor = scale * std::tan(fov / 114.59156f);
                    GameplayFov::MarkDirty(frame);
                }
            }
        }
        auto result = beginHook.unsafe_ccall<uintptr_t>(camera);
        if (!result && activeCamera && camera == activeCamera)
            Restore();
        return result;
    }

    uintptr_t __cdecl End(uintptr_t camera)
    {
        auto result = endHook.unsafe_ccall<uintptr_t>(camera);
        if (activeCamera && camera == activeCamera)
            Restore();
        return result;
    }

    int __cdecl CopyInput()
    {
        int result = inputHook.unsafe_ccall<int>();
        UpdateTeam();
        // Keep the connection and device flags in the last word of the packet.
        if (overlay.BlocksInput() || Flight::BlocksGameInput())
            memset(firstPacket, 0, 32);
        return result;
    }
}

export namespace DeveloperOverlay
{
    bool Message(HWND window, UINT msg, WPARAM wp, LPARAM lp, LRESULT& result)
    {
        Flight::window = window;
        if (overlay.Message(window, msg, wp, lp, result))
            return true;
        return Flight::Message(msg, wp, lp);
    }

    void Present(IDirect3DDevice8* device, const RECT* source)
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Present), &module);
        if (Flight::Active() && !Playing())
            Flight::Set(false);
        updated = false;
        overlay.Present(device, module, source);
    }

    void Init()
    {
        Flight::speed = 100.0f;
        Flight::maxSpeed = 2000.0f;
        auto pose = hook::pattern("83 F8 08 57 8B F9 7D 0B 8B 14 85 ? ? ? ? 85 D2 75 06 33 C0 5F C2 04 00 8A 4C 24 08 84 C9").get_first<uint8_t>();
        setPose = pose;
        players = *reinterpret_cast<uintptr_t**>(pose + 11);
        asi_debug::Menu::SetTeleport({
            [](Vec& position)
            {
                if (!leaderPosition)
                    return false;
                position = *leaderPosition;
                return true;
            },
            [](const Vec& target) { pendingMove = target; } });
        asi_debug::AddMenuPage();
        auto input = hook::pattern("E8 ? ? ? ? 56 33 C0 57 8D A4 24 00 00 00 00 85 C0 7C 0D 3D 90 00 00 00 8D B0 ? ? ? ? 7E 05 BE ? ? ? ? 8D B8 ? ? ? ? 83 C0 24").get_first<uint8_t>();
        firstPacket = *reinterpret_cast<uint8_t**>(input + 40);
        inputHook = safetyhook::create_inline(input, CopyInput);
        beginHook = safetyhook::create_inline(hook::pattern("A1 ? ? ? ? 56 8B 74 24 08 89 30 E8 ? ? ? ? 8B 0D ? ? ? ? 6A 00 56 6A 00 8B 41 4C").get_first(), Begin);
        endHook = safetyhook::create_inline(hook::pattern("A1 ? ? ? ? 56 8B 74 24 08 6A 00 8B 40 70 56 6A 00 FF D0 83 C4 0C 85 C0 74 10").get_first(), End);
    }
}
#endif

export namespace GameplayFov
{
    bool __cdecl SetProjection(int type, const D3DMATRIX* matrix)
    {
        const auto state = GameplayState.get();
        const auto camera = RenderCamera.get();
        float factor = Factor.load(std::memory_order_relaxed);
#ifdef ASI_OVERLAY
        if (activeCamera == camera && flightFactor > 0)
            factor = flightFactor;
#endif
        const bool gameplay = !SonicHud::Drawing && state && *reinterpret_cast<int32_t*>(state + 0x38) == 2 && camera &&
            camera == CurrentCamera() && *reinterpret_cast<int32_t*>(camera + 0x14) == 1;
        if (gameplay && RefreshPending.exchange(false, std::memory_order_relaxed))
        {
            const auto frame = *reinterpret_cast<uintptr_t*>(camera + 4);
            if (frame)
                MarkDirty(frame);
            else
                RefreshPending.store(true, std::memory_order_relaxed);
        }
        if (gameplay && matrix && factor != 1.0f)
        {
            D3DMATRIX adjusted = *matrix;
            adjusted._11 /= factor;
            adjusted._22 /= factor;
            adjusted._31 /= factor;
            adjusted._32 /= factor;
            adjusted._41 /= factor;
            adjusted._42 /= factor;
            const bool result = SetTransform(type, &adjusted);
            ProjectionAdjusted.store(true, std::memory_order_relaxed);
            return result;
        }
        const bool result = SetTransform(type, matrix);
        ProjectionAdjusted.store(false, std::memory_order_relaxed);
        return result;
    }
}

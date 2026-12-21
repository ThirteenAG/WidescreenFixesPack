module;

#ifdef ASI_OVERLAY
#include <stdafx.h>
#include "minidx8/d3d8.h"
#include "overlay/OverlayD3D8.hpp"
#include "overlay/DebugPage.hpp"
#pragma comment(lib, "version.lib")
#endif

export module Overlay;

#ifdef ASI_OVERLAY
namespace
{
    using Flight = asi_debug::FreeCamera;
    using Vec = asi_debug::Vector;
    asi_overlay::D3D8Overlay menu;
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
    using Placement = int(__thiscall*)(uint8_t*, int);
    Placement place, state;
    void* (__cdecl* dirty)(void*);
    SafetyHookInline procedure, worldHook;
    bool inWorld{};
    float viewX{}, viewY{};
    Matrix original;
    uint8_t* modified{};
    uintptr_t rendering{};
    uint8_t* shown{};
    uint8_t* queued{};
    Vec position, destination;
    bool seen{};

    bool Blocked()
    {
        return menu.BlocksInput() || Flight::BlocksGameInput();
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
    {
        Flight::window = hwnd;
        LRESULT reply{};
        if (menu.Message(hwnd, msg, w, l, reply))
        {
            if (msg == WM_KEYUP || msg == WM_SYSKEYUP || msg == WM_KILLFOCUS)
                Flight::Message(msg, w, l);
            return reply;
        }
        if (Flight::Message(msg, w, l))
            return msg == WM_INPUT ? DefWindowProcA(hwnd, msg, w, l) : 0;
        return procedure.unsafe_stdcall<LRESULT>(hwnd, msg, w, l);
    }

    uintptr_t __cdecl World(uintptr_t task)
    {
        // The projected shadows read the frame again after the first EndUpdate.
        inWorld = true;
        auto result = worldHook.unsafe_ccall<uintptr_t>(task);
        inWorld = false;
        if (modified)
        {
            *reinterpret_cast<Matrix*>(modified + 16) = original;
            dirty(modified);
            modified = nullptr;
        }
        return result;
    }

    void Present(SafetyHookContext& regs)
    {
        if (!seen)
        {
            shown = queued = nullptr;
            Flight::Set(false);
        }
        seen = false;
        HMODULE host{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&menu), &host);
        menu.Present(reinterpret_cast<IDirect3DDevice8*>(regs.eax), host);
    }

    void Move(SafetyHookContext& regs)
    {
        if (!queued)
            return;
        auto skater = *reinterpret_cast<uint8_t**>(regs.ecx + 0x48);
        if (skater != queued || !skater[33996])
            return;
        queued = nullptr;
        // Match the restart path's current, previous and collision positions.
        state(skater, 1);
        for (auto offset : { 0x18, 0x28, 0x554 })
            *reinterpret_cast<Vec*>(skater + offset) = destination;
        *reinterpret_cast<Vec*>(skater + 0x334) = {};
        // A negative node keeps the supplied position and rebuilds the skater basis.
        place(skater, -1);
    }
}

export namespace THPS3Debug
{
    void Install()
    {
        Flight::speed = 300.0f;
        Flight::maxSpeed = 3000.0f;
        asi_debug::Menu::SetTeleport({ [](Vec& out)
        {
            out = position;
            return shown != nullptr;
        }, [](const Vec& target)
        {
            queued = shown;
            destination = target;
        } });
        asi_debug::AddMenuPage();
        procedure = safetyhook::create_inline(hook::pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 83 EC 18 56 8B 74 24 34 57 8B 7C 24 34 83 FF 06").get_first(), WindowProc);
        dirty = reinterpret_cast<decltype(dirty)>(hook::pattern("8B 44 24 04 33 C9 8B 90 A0 00 00 00 8A 4A 03 F6 C1 03 75 53").get_first());
        place = reinterpret_cast<Placement>(hook::pattern("83 EC 54 B8 00 00 80 3F 53 55 56 8B F1 57 33 ED 8D BE 54 03 00 00").get_first());
        state = reinterpret_cast<Placement>(hook::pattern("53 56 57 8B F1 E8 ? ? ? ? 8B 7C 24 10 89 86 A0 84 00 00 8B 86 98 84 00 00").get_first());
        static auto tick = safetyhook::create_mid(hook::pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 8A 44 24 10 64 89 25 00 00 00 00 81 EC 28 02 00 00").get_first(), Move);
        worldHook = safetyhook::create_inline(hook::pattern("64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 8B 44 24 10 64 89 25 00 00 00 00 83 EC 34 53 57 8B 78 1C 33 DB 39 9F A4 00 00 00").get_first(), World);
        static auto input = safetyhook::create_mid(hook::pattern("8B CF C7 44 24 20 FF FF FF FF E8 ? ? ? ? 5F 5E 5D 5B 8B 4C 24 08 64 89 0D 00 00 00 00 83 C4 14 C3 8B 6E 34").get_first(15), [](SafetyHookContext& regs)
        {
            if (!Blocked())
                return;
            auto packet = reinterpret_cast<uint8_t*>(regs.edi);
            std::memset(packet + 30, 0xFF, 2);
            std::memset(packet + 32, 128, 4);
            std::memset(packet + 36, 0, 12);
            packet[236] = packet[237] = 0;
        });
        static auto present = safetyhook::create_mid(hook::pattern("A1 ? ? ? ? 50 8B 08 FF 51 3C 3D 68 08 76 88 89 44 24 0C").get_first(5), Present);
    }

    void View(uintptr_t camera, uintptr_t owner, float& x, float& y)
    {
        if (modified && camera == rendering)
        {
            x = viewX;
            y = viewY;
            return;
        }
        if (!inWorld || seen)
            return;
        auto frame = *reinterpret_cast<uint8_t**>(camera + 4);
        auto skater = *reinterpret_cast<uint8_t**>(owner + 0x48);
        if (!frame || *reinterpret_cast<void**>(frame + 160) != frame || !skater || !skater[33996])
            return;
        seen = true;
        shown = skater;
        position = *reinterpret_cast<Vec*>(skater + 0x18);
        auto& m = *reinterpret_cast<Matrix*>(frame + 16);
        auto eye = m.eye;
        auto forward = m.forward;
        Vec up{ 0, 1, 0 };
        using Clock = std::chrono::steady_clock;
        static auto last = Clock::now();
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - std::exchange(last, now)).count();
        float fov = std::atan(y) * 114.59156f;
        if (!Flight::Update(menu.BlocksInput() ? 0.0f : dt, eye, forward, up, &fov))
            return;

        original = m;
        modified = frame;
        rendering = camera;
        m.eye = eye;
        m.forward = forward;
        m.left = up.Cross(forward).Normalized();
        m.up = up;
        m.flags &= ~0x20000u;
        dirty(frame);
        float height = std::tan(fov * 0.00872664626f);
        x *= height / y;
        y = height;
        viewX = x;
        viewY = y;
    }
}
#endif

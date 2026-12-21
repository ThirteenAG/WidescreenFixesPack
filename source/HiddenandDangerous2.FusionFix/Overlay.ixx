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
import ComVars;
import Cutscene;

namespace
{
    using Flight = asi_debug::FreeCamera;
    using Vec = asi_debug::Vector;
    asi_overlay::D3D8Overlay menu;
    SafetyHookInline procedure, build;
    std::mutex viewMutex;
    bool sampled = false;
    bool flying = false;
    struct Matrix
    {
        Vec right;
        float pad1;
        Vec up;
        float pad2;
        Vec forward;
        float pad3;
        Vec eye;
        float pad4;
    };
    static_assert(sizeof(Matrix) == 64);
    Matrix pose;
    struct Backup
    {
        Matrix* destination{};
        Matrix original{};
    };
    thread_local Backup* active = nullptr;

    bool Blocked()
    {
        return menu.BlocksInput() || Flight::BlocksGameInput();
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
    {
        LRESULT reply{};
        if (menu.Message(hwnd, msg, w, l, reply))
        {
            if (msg == WM_KEYUP || msg == WM_SYSKEYUP || msg == WM_KILLFOCUS)
                Flight::Message(msg, w, l);
            return reply;
        }
        if (msg != WM_INPUT && Flight::Message(msg, w, l))
            return 0;
        return procedure.unsafe_stdcall<LRESULT>(hwnd, msg, w, l);
    }

    int __fastcall BuildView(uint8_t* camera, void*)
    {
        Backup backup;
        auto previous = std::exchange(active, &backup);
        int result = build.unsafe_thiscall<int>(camera);
        if (backup.destination)
            *backup.destination = backup.original;
        active = previous;
        return result;
    }

    void View(SafetyHookContext& regs)
    {
        auto camera = reinterpret_cast<uint8_t*>(regs.ebx);
        if (!active || camera != GameCamera.get() || HD2Cutscene::Active())
            return;
        auto& world = *reinterpret_cast<Matrix*>(camera + 0x40);
        std::lock_guard lock(viewMutex);
        if (!sampled)
        {
            using Clock = std::chrono::steady_clock;
            static auto last = Clock::now();
            auto now = Clock::now();
            float dt = std::chrono::duration<float>(now - std::exchange(last, now)).count();
            Vec up{ 0, 1, 0 };
            pose = world;
            Flight::rightHanded = world.forward.Cross(up).Dot(world.right) > 0;
            flying = Flight::Update(menu.BlocksInput() ? 0.0f : dt, pose.eye, pose.forward, up);
            if (flying)
            {
                pose.up = up;
                pose.right = pose.forward.Cross(up) * (Flight::rightHanded ? 1.0f : -1.0f);
            }
            sampled = true;
        }
        if (flying && Flight::Active())
        {
            active->destination = &world;
            active->original = world;
            world = pose;
        }
    }

    void Present(SafetyHookContext& regs)
    {
        auto device = reinterpret_cast<IDirect3DDevice8*>(regs.eax);
        std::lock_guard lock(viewMutex);
        sampled = false;
        Flight::window = FocusWindow.get();
        HMODULE host{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&menu), &host);
        menu.Present(device, host, *reinterpret_cast<const RECT**>(regs.esp + 4));
    }
}

export namespace HD2Debug
{
    bool Mouse(int x, int y)
    {
        if (Flight::Active() && !menu.BlocksInput())
            Flight::AddMouse(x, y);
        return Blocked();
    }

    void Install(HMODULE graphics)
    {
        Flight::UseOwnMouse();
        asi_debug::AddMenuPage();
        procedure = safetyhook::create_inline(hook::module_pattern(graphics, "53 8B 5C 24 0C 83 FB 14 55 8B 6C 24 14 56 57 0F 87").get_first(), WindowProc);
        static auto keys = *hook::module_pattern(graphics, "68 ? ? ? ? 68 00 01 00 00 50 FF 52 24 85 C0 0F 8D").get_first<uint8_t*>(1);
        static auto poll = safetyhook::create_mid(hook::module_pattern(graphics, "A0 ? ? ? ? 84 C0 0F 94 C0 A2 ? ? ? ? 5F 33 C0 5E C2 04 00").get_first(15), [](SafetyHookContext&)
        {
            if (Blocked())
                std::memset(keys, 0, 256);
        });
        static auto present = safetyhook::create_mid(hook::module_pattern(graphics, "A1 ? ? ? ? 8B 10 6A 00 6A 00 6A 00 6A 00 50 FF 52 3C 3D 68 08 76 88").get_first(15), Present);
        build = safetyhook::create_inline(hook::module_pattern(graphics, "55 8B EC 83 E4 F0 81 EC E4 00 00 00 53 8B D9 8B 83 E0 03 00 00").get_first(), BuildView);
        static auto view = safetyhook::create_mid(hook::module_pattern(graphics, "8D B3 50 01 00 00 56 E8 ? ? ? ? 8B 43 40 8B 4B 50 8B 53 60").get_first(), View);
    }
}
#endif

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
    Matrix original;
    uint8_t* modified = nullptr;
    void** mainCamera = nullptr;
    void* (__cdecl* dirty)(void*) = nullptr;

    uint8_t** player = nullptr;
    uint8_t* shownPlayer = nullptr;
    Vec destination;
    bool pending = false;
    bool sceneRendered = false;

    bool Position(Vec& value)
    {
        if (!shownPlayer || shownPlayer != *player)
            return false;
        auto clump = *reinterpret_cast<uint8_t**>(shownPlayer + 0x80);
        auto frame = clump ? *reinterpret_cast<uint8_t**>(clump + 4) : nullptr;
        if (!frame)
            return false;
        value = reinterpret_cast<Matrix*>(frame + 16)->eye;
        return true;
    }

    void Restore()
    {
        if (modified)
        {
            *reinterpret_cast<Matrix*>(modified + 16) = original;
            dirty(modified);
            modified = nullptr;
        }
    }

    struct Install
    {
        Install()
        {
            WFP::onInitEvent() += []()
            {
                player = *hook::pattern("83 3D ? ? ? ? 00 8B 6C 24 18 74 30 83 3D ? ? ? ? 00 75 27 83 3D ? ? ? ? 00 75 1E").get_first<uint8_t**>(2);
                // Present and the scene run on the main thread. Move only at the next player update.
                asi_debug::Menu::SetTeleport({ Position, [](const Vec& target)
                {
                    Vec current;
                    pending = Position(current);
                    destination = target;
                } });
                static auto tick = safetyhook::create_mid(hook::pattern("53 56 57 55 83 EC 44 89 CD 8B 45 7C 89 44 24 18 E8 ? ? ? ? 39 05").get_first(), [](SafetyHookContext& regs)
                {
                    Vec current;
                    if (!std::exchange(pending, false) || !Position(current) || reinterpret_cast<uint8_t*>(regs.ecx) != shownPlayer)
                        return;
                    using SetNewPos = void(__thiscall*)(void*, Vec&, int);
                    auto table = *reinterpret_cast<SetNewPos**>(shownPlayer);
                    table[15](shownPlayer, destination, 1);
                });
                asi_debug::AddMenuPage();
                mainCamera = *hook::pattern("FF 35 ? ? ? ? FF 35 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? E8 ? ? ? ? E8").get_first<void**>(8);
                dirty = reinterpret_cast<decltype(dirty)>(hook::pattern("8B 44 24 04 33 C9 8B 90 A0 00 00 00 8A 4A 03 F6 C1 03 75 53").get_first());
                static auto end = safetyhook::create_mid(hook::pattern("89 E9 E8 ? ? ? ? 68 ? ? ? ? 55 E8 ? ? ? ? 59 59 E8 ? ? ? ? 84 DB 74 0B").get_first(), [](SafetyHookContext&)
                {
                    Restore();
                });
                static auto present = safetyhook::create_mid(hook::pattern("A1 ? ? ? ? 50 8B 10 FF 52 3C 3D 68 08 76 88").get_first(5), [](SafetyHookContext& regs)
                {
                    if (!std::exchange(sceneRendered, false))
                    {
                        shownPlayer = nullptr;
                        pending = false;
                    }
                    HMODULE moduleHandle{};
                    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                        reinterpret_cast<LPCWSTR>(&menu), &moduleHandle);
                    menu.Present(reinterpret_cast<IDirect3DDevice8*>(regs.eax), moduleHandle, *reinterpret_cast<const RECT**>(regs.esp));
                });
            };
        }
    } install;
}

export namespace MHDebug
{
    bool Blocked()
    {
        return menu.BlocksInput() || Flight::BlocksGameInput();
    }

    void Mouse(int x, int y)
    {
        if (Flight::Active())
            Flight::AddMouse(x, y);
    }

    bool Message(HWND window, UINT message, WPARAM w, LPARAM l, LRESULT& reply)
    {
        Flight::window = window;
        if (menu.Message(window, message, w, l, reply))
            return true;
        if (!Flight::Message(message, w, l))
            return false;
        reply = message == WM_INPUT ? DefWindowProcW(window, message, w, l) : 0;
        return true;
    }

    void View(void* camera, bool gameplay, float& x, float& y)
    {
        if (camera != *mainCamera || modified)
            return;
        sceneRendered = true;
        shownPlayer = gameplay ? *player : nullptr;
        auto frame = *reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(camera) + 4);
        if (!gameplay || !frame || *reinterpret_cast<void**>(frame + 160) != frame || !(x > 0 && y > 0))
        {
            Flight::Set(false);
            return;
        }
        auto& m = *reinterpret_cast<Matrix*>(frame + 16);
        auto eye = m.eye;
        auto forward = m.forward;
        Vec up{ 0, 1, 0 };
        using Clock = std::chrono::steady_clock;
        static auto last = Clock::now();
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - std::exchange(last, now)).count();
        float fov = std::atan(y) * 114.59156f;
        if (!Flight::Update(dt, eye, forward, up, &fov))
            return;

        original = m;
        modified = frame;
        m.eye = eye;
        m.forward = forward;
        m.left = up.Cross(forward).Normalized();
        m.up = up;
        m.flags &= ~0x20000u;
        dirty(frame);
        float height = std::tan(fov * 0.00872664626f);
        x *= height / y;
        y = height;
    }
}
#endif

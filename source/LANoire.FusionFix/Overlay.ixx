module;

#ifdef ASI_OVERLAY
#include <stdafx.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/OverlayD3D11.hpp"
#include "overlay/DebugPage.hpp"
#pragma comment(lib, "version.lib")
#endif

export module Overlay;

#ifdef ASI_OVERLAY
namespace
{
    using Flight = asi_debug::FreeCamera;
    using Vec = asi_debug::Vector;
    asi_overlay::D3D9Overlay dx9;
    asi_overlay::D3D11Overlay dx11;
    std::atomic<asi_overlay::Overlay*> current{};
    std::mutex viewMutex;
    SafetyHookInline procedure;

    bool Blocked()
    {
        auto menu = current.load();
        return Flight::BlocksGameInput() || (menu && menu->BlocksInput());
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
    {
        LRESULT reply{};
        auto menu = current.load();
        if (menu && menu->Message(hwnd, msg, w, l, reply))
        {
            // A movement key can be released after the menu has taken focus.
            if (msg == WM_KEYUP || msg == WM_SYSKEYUP || msg == WM_KILLFOCUS)
                Flight::Message(msg, w, l);
            return reply;
        }
        if (msg != WM_INPUT && Flight::Message(msg, w, l))
            return 0;
        return procedure.unsafe_stdcall<LRESULT>(hwnd, msg, w, l);
    }

    HMODULE Host()
    {
        HMODULE host{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Host), &host);
        return host;
    }

    struct alignas(16) Transform
    {
        float axes[12];
        Vec position;
        float w;
    };
    using Teleport = void(__thiscall*)(void*, const Transform*, bool, bool, bool, bool, bool, bool, bool);
    Teleport teleport = nullptr;
    uint8_t** actors = nullptr;
    uint8_t** cinematics = nullptr;

    std::mutex playerMutex;
    uint8_t* owner = nullptr;
    Vec position, target;
    bool pending = false;
    ULONGLONG updated = 0;

    // Run before CameraManager::Update. Only this thread touches the live actor.
    void UpdatePlayer(SafetyHookContext&)
    {
        auto actor = *actors ? *reinterpret_cast<uint8_t**>(*actors + 16) : nullptr;
        if (!*cinematics || (*cinematics)[0x70] || (actor && *reinterpret_cast<uint16_t*>(actor + 0x1CD4) != 0xFFFF))
            actor = nullptr;

        Vec destination;
        {
            std::lock_guard lock(playerMutex);
            bool move = std::exchange(pending, false) && owner == actor && GetTickCount64() - updated < 500;
            updated = GetTickCount64();
            owner = actor;
            if (!actor)
                return;
            position = *reinterpret_cast<Vec*>(actor + 0x1D0);
            if (!move)
                return;
            destination = target;
        }

        Transform pose;
        std::memcpy(&pose, actor + 0x1A0, sizeof(pose));
        pose.position = destination;
        teleport(actor, &pose, (position - destination).Length() > 100.0f, false, true, true, false, false, false);
    }

    void Publish(SafetyHookContext& regs)
    {
        // Both engine cameras are built from the same selected pose in EDI.
        struct alignas(16) Pose
        {
            Vec eye;
            uint32_t pad;
            uint8_t attributes[32];
            Vec target;
            uint8_t rest[52];
        };
        static_assert(offsetof(Pose, target) == 0x30 && sizeof(Pose) == 0x70);
        thread_local Pose copy;
        std::lock_guard lock(viewMutex);
        std::memcpy(&copy, reinterpret_cast<void*>(regs.edi), sizeof(copy));
        Vec forward = copy.target - copy.eye;
        float distance = forward.Length();
        if (!(distance > 0.0001f && std::isfinite(distance)))
            return;
        Vec up{ 0, 1, 0 };
        using Clock = std::chrono::steady_clock;
        static auto last = Clock::now();
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - std::exchange(last, now)).count();
        auto menu = current.load();
        if (menu && menu->BlocksInput())
        {
            if (!Flight::Active())
                return;
            copy.eye = Flight::Position();
            forward = Flight::Forward();
        }
        else if (!Flight::Update(dt, copy.eye, forward, up))
            return;
        copy.target = copy.eye + forward * distance;
        regs.edi = reinterpret_cast<uintptr_t>(&copy);
    }

    struct Install
    {
        Install()
        {
            WFP::onInitEvent() += []()
            {
                actors = *hook::pattern("8B 0D ? ? ? ? 8B 41 10 85 C0 74 13 0F 28 80 D0 01 00 00 8D 54 24 20").get_first<uint8_t**>(2);
                cinematics = *hook::pattern("8B 0D ? ? ? ? 80 79 70 00 75 2D 8B 35 ? ? ? ? E8 ? ? ? ? 84 C0 75 1E").get_first<uint8_t**>(2);
                auto move = hook::pattern("0F B6 4E 55 52 6A 01 0A C3 6A 01 0F B6 D0 51 52 8D 44 24 5C 50 8B CF E8").get_first(23);
                teleport = reinterpret_cast<Teleport>(injector::GetBranchDestination(move).get<void>());
                static auto tick = safetyhook::create_mid(hook::pattern("D9 45 0C 51 8B 0D ? ? ? ? D9 1C 24 51 E8 ? ? ? ? D9 45 0C 51 8B 0D ? ? ? ? D9 1C 24 E8").get_first(), UpdatePlayer);
                asi_debug::Menu::SetTeleport({
                    [](Vec& value)
                    {
                        std::lock_guard lock(playerMutex);
                        value = position;
                        return owner && GetTickCount64() - updated < 500;
                    },
                    [](const Vec& value)
                    {
                        std::lock_guard lock(playerMutex);
                        target = value;
                        pending = owner != nullptr;
                    }
                });
                asi_debug::AddMenuPage();
                Flight::UseOwnMouse();
                auto window = hook::pattern("55 8B EC 83 E4 F8 51 8B 0D ? ? ? ? 80 79 1C 00 53 56 57 74 1F 8B 45 14");
                procedure = safetyhook::create_inline(window.get_first(), WindowProc);
                static auto view = safetyhook::create_mid(hook::pattern("8D 7E 10 8D 74 24 14 C7 84 24 40 02 00 00 00 00 00 00 E8 ? ? ? ? 8A 8B E5 00 00 00").get_first(7), Publish);
                static auto keyboard = safetyhook::create_mid(hook::pattern("88 9C 24 DD 00 00 00 C6 85 AC 00 00 00 00 56 8B 75 14 57 33 FF").get_first(14), [](SafetyHookContext& regs)
                {
                    if (Blocked())
                        std::memset(reinterpret_cast<void*>(regs.esp + 0x18), 0, 256);
                });
                static auto pad = safetyhook::create_mid(hook::pattern("55 8B EC 83 E4 F0 83 EC 34 8A 45 08 53 56 8B D9 8B 53 08 57 8D 4C 24 30").get_first(), [](SafetyHookContext& regs)
                {
                    // Let the game poll the pad and use its own neutral-state path.
                    if (Blocked())
                        *reinterpret_cast<uint8_t*>(regs.esp + 4) = 1;
                });
                static auto present9 = safetyhook::create_mid(hook::pattern("8B 54 24 10 8B 41 38 8B 08 52 8B 54 24 10 52 8B 54 24 10 52 8B 54 24 10 52 50 8B 41 44 FF D0").get_first(7), [](SafetyHookContext& regs)
                {
                    auto device = reinterpret_cast<IDirect3DDevice9*>(regs.eax);
                    std::lock_guard lock(viewMutex);
                    if (current.load() != &dx9)
                    {
                        D3DDEVICE_CREATION_PARAMETERS parameters{};
                        if (SUCCEEDED(device->GetCreationParameters(&parameters)))
                            Flight::window = parameters.hFocusWindow;
                    }
                    dx9.Present(device, Host());
                    current = &dx9;
                });
                static auto reset = safetyhook::create_mid(hook::pattern("8B 49 38 8B 11 89 44 24 08 89 4C 24 04 8B 42 40 FF E0").get_first(), [](SafetyHookContext&)
                {
                    dx9.BeforeReset();
                });
                static auto present11 = safetyhook::create_mid(hook::pattern("8B 47 44 8B 08 8B 51 20 6A 00 6A 01 50 FF D2 BE ? ? ? ? 8B D8").get_first(3), [](SafetyHookContext& regs)
                {
                    auto chain = reinterpret_cast<IDXGISwapChain*>(regs.eax);
                    std::lock_guard lock(viewMutex);
                    if (current.load() != &dx11)
                    {
                        DXGI_SWAP_CHAIN_DESC desc{};
                        if (SUCCEEDED(chain->GetDesc(&desc)))
                            Flight::window = desc.OutputWindow;
                    }
                    dx11.Present(chain, Host());
                    current = &dx11;
                });
            };
        }
    } install;
}

export namespace LADebug
{
    bool Mouse(int x, int y)
    {
        auto menu = current.load();
        if (Flight::Active() && !(menu && menu->BlocksInput()))
            Flight::AddMouse(x, y);
        return Blocked();
    }
}
#endif

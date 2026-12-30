module;

#ifdef ASI_OVERLAY
#include "stdafx.h"
#include "FixSettings.hpp"
#include <intrin.h>
#include <overlay/OverlayD3D11.hpp>
#include <overlay/DebugPage.hpp>
#include <overlay/shaders/Device11.hpp>
#pragma comment(lib, "version.lib")
#endif

export module DeveloperOverlay;

#ifdef ASI_OVERLAY
import Engine;

namespace
{
    using Camera = asi_debug::FreeCamera;
    using Vector = asi_debug::Vector;
    asi_overlay::D3D11Overlay overlay;
    std::recursive_mutex cameraMutex;
    constexpr wchar_t Property[] = L"WatchDogs.FusionFix.Overlay";

    std::atomic<bool> passInput = false;

    bool BlocksGame()
    {
        return overlay.BlocksInput() || (Camera::Active() && !passInput.load());
    }

    // Only neutralize reads made by the game. The camera polls the pad independently.
    template<int Slot>
    struct Pad
    {
        static inline SafetyHookInline hook;

        static DWORD WINAPI Read(DWORD index, XINPUT_STATE* state)
        {
            auto result = hook.unsafe_stdcall<DWORD>(index, state);
            if (result == ERROR_SUCCESS && state && BlocksGame())
            {
                HMODULE caller = nullptr;
                GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller);
                if (caller == Engine::Module() || caller == GetModuleHandleW(nullptr))
                    state->Gamepad = {};
            }
            return result;
        }

        static void Attach(const wchar_t* name)
        {
            if (auto module = GetModuleHandleW(name))
                if (auto read = GetProcAddress(module, "XInputGetState"))
                {
                    // The game can poll the pad as soon as the hook is enabled.
                    hook = safetyhook::create_inline(read, Read, SafetyHookInline::StartDisabled);
                    if (hook)
                        (void)hook.enable();
                }
        }
    };

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto previous = reinterpret_cast<WNDPROC>(GetPropW(window, Property));
        LRESULT result = 0;
        if (overlay.Message(window, message, wParam, lParam, result))
            return result;
        if (Camera::Message(message, wParam, lParam))
            return message == WM_INPUT ? DefWindowProcW(window, message, wParam, lParam) : 0;
        if (message == WM_NCDESTROY)
            RemovePropW(window, Property);
        return CallWindowProcW(previous, window, message, wParam, lParam);
    }

    void BindWindow(HWND window)
    {
        if (!window || GetPropW(window, Property))
            return;
        auto previous = GetWindowLongPtrW(window, GWLP_WNDPROC);
        if (!SetPropW(window, Property, reinterpret_cast<HANDLE>(previous)))
            return;
        if (!SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc)))
            RemovePropW(window, Property);
        else
            Camera::window = window;
    }

    uint8_t** player = nullptr;
    void (*SetPosition)(void*, const Vector*) = nullptr;
    std::optional<Vector> playerPosition, destination;
    ULONGLONG playerSample = 0;

    // CPlayer holds an entity handle. Leave mounted actors with their parent.
    void UpdatePlayer()
    {
        auto actor = *player;
        auto handle = actor ? *reinterpret_cast<uint8_t**>(actor + 0x1D8) : nullptr;
        auto entity = handle ? *reinterpret_cast<uint8_t**>(handle + 8) : nullptr;
        auto binding = entity ? *reinterpret_cast<uint8_t**>(entity + 0x80) : nullptr;
        auto parent = binding ? *reinterpret_cast<uint8_t**>(binding + 0x30) : nullptr;
        auto now = GetTickCount64();
        if (!entity || (parent && *reinterpret_cast<void**>(parent + 8)))
        {
            playerPosition.reset();
            destination.reset();
            return;
        }
        if (destination && now - playerSample < 500)
            SetPosition(entity, &*destination);
        destination.reset();
        playerPosition = *reinterpret_cast<Vector*>(entity + 0x50);
        playerSample = now;
    }

    uint8_t** environment = nullptr;
    void (*SetTime)(void*, unsigned, unsigned) = nullptr;
    void (*SetStorm)(void*, float, float) = nullptr;
    void (*RemoveStorm)(void*, float) = nullptr;
    std::atomic<float> hours = 0;
    std::atomic<int> weather = 0;
    std::atomic<int> requestedMinute = -1;
    std::atomic<int> requestedWeather = -1;

    // Apply the menu requests on the game's main thread.
    void UpdateEnvironment()
    {
        auto handle = *environment;
        auto manager = handle ? *reinterpret_cast<uint8_t**>(handle + 8) : nullptr;
        if (!manager)
            return;
        int minute = requestedMinute.exchange(-1);
        if (minute >= 0)
            SetTime(manager, minute / 60, minute % 60);
        hours = *reinterpret_cast<float*>(manager + 1880) / 3600.0f;

        int storm = requestedWeather.exchange(-1);
        if (storm == 0)
            RemoveStorm(manager, 1.0f);
        else if (storm > 0)
            SetStorm(manager, float(storm - 1), 1.0f);
        weather = *reinterpret_cast<float*>(manager + 1700) == 0.0f ? 0 :
            (*reinterpret_cast<float*>(manager + 1692) >= 0.5f ? 2 : 1);
    }

    uint8_t** views = nullptr;
    void* (*GetCamera)(uint8_t*, int) = nullptr;
    uint8_t* (*GetView)(void*) = nullptr;
    void (*SetRotation)(uint8_t*, const Vector*) = nullptr;
    std::atomic<bool> ready = false;
    uint8_t* (*Publish)(void*) = nullptr;
    void* selectedCamera = nullptr;
    Vector flyPosition, flyAngles;

    uint8_t* OnPublish(void* camera)
    {
        auto view = Publish(camera);
        std::scoped_lock lock(cameraMutex);
        if (view && selectedCamera && camera == selectedCamera)
        {
            *reinterpret_cast<Vector*>(view + 12) = flyPosition;
            SetRotation(view + 8, &flyAngles);
        }
        return view;
    }
}

export namespace DeveloperOverlay
{
    // Sample input and apply game requests once on the main thread.
    void Tick(float dt)
    {
        if (!ready)
            return;
        std::scoped_lock lock(cameraMutex);
        selectedCamera = nullptr;
        UpdatePlayer();
        UpdateEnvironment();
        auto list = *views;
        if (!list || !*reinterpret_cast<unsigned*>(list + 8))
            return;
        auto viewport = **reinterpret_cast<uint8_t***>(list);
        if (!viewport)
            return;
        auto data = *reinterpret_cast<uint8_t**>(viewport + 8);
        if (!data)
            return;
        auto selection = data + 208;
        auto camera = GetCamera(selection, *reinterpret_cast<int*>(selection + 8));
        auto view = camera ? GetView(camera) : nullptr;
        if (!view)
            return;
        auto position = *reinterpret_cast<Vector*>(view + 12);
        auto forward = *reinterpret_cast<Vector*>(view + 76);
        Vector up{ 0, 0, 1 };
        if (Camera::Update(dt, position, forward, up))
        {
            flyPosition = position;
            flyAngles = { std::asin(std::clamp(forward.z, -1.0f, 1.0f)), 0, std::atan2(-forward.x, forward.y) };
            selectedCamera = camera;
        }
    }

    void Init()
    {
        auto actor = Engine::Pattern("39 48 18 74 02 33 DB 48 89 1D ? ? ? ? 48 8B C3 48 85 DB 74");
        player = injector::ReadRelativeOffset(actor.get_first(10), 4, true).get<uint8_t*>();
        // SetEntityPosition resolves the entity and passes its new world coordinates to this call.
        auto move = Engine::Pattern("40 53 48 83 EC 60 0F 29 74 24 50 0F 29 7C 24 40 44 0F 29 44 24 30 44 0F 28 C1 0F 28 F3 0F 28 FA E8 ? ? ? ? 48 8B D8 48 8B 48 08 FF 40 18 48 85 C9 74 1D 48 8D 54 24 20 F3 44 0F 11 44 24 20 F3 0F 11 7C 24 24 F3 0F 11 74 24 28 E8");
        SetPosition = reinterpret_cast<decltype(SetPosition)>(injector::GetBranchDestination(move.get_first(76)).as_int());
        asi_debug::Menu::SetTeleport({ [](Vector& position)
        {
            std::scoped_lock lock(cameraMutex);
            if (!playerPosition || GetTickCount64() - playerSample >= 500)
                return false;
            position = *playerPosition;
            return true;
        }, [](const Vector& position)
        {
            std::scoped_lock lock(cameraMutex);
            if (playerPosition)
                destination = position;
        } });

        auto manager = Engine::Pattern("48 8B 1D ? ? ? ? 48 8B 4B 08 FF 43 18 48 85 C9 74 0B F3 0F 10 4C 24 48 E8");
        environment = injector::ReadRelativeOffset(manager.get_first(3), 4, true).get<uint8_t*>();
        SetTime = Engine::Pattern("48 83 EC 28 F3 0F 10 81 58 07 00 00 F3 0F 59 05 ? ? ? ? F3 48 0F 2C C0 3B C2 76 06 FF 81 70 08 00 00").get_first<void(void*, unsigned, unsigned)>();
        SetStorm = Engine::Pattern("0F 57 C0 0F 2F C8 76 0F F3 0F 10 05 ? ? ? ? 0F 2F C8 76 05 EB 06 0F 28 C8 0F 28 C1 F3 0F 11 81 9C 06 00 00").get_first<void(void*, float, float)>();
        RemoveStorm = Engine::Pattern("8B 81 B0 06 00 00 F3 0F 11 89 A8 06 00 00 89 81 A0 06 00 00 33 C0 89 81 A4 06 00 00 89 81 AC 06 00 00 C3").get_first<void(void*, float)>();
        asi_debug::Menu::SetTime({ [] { return hours.load(); }, [](float value)
        {
            requestedMinute = int(std::round(value * 60.0f)) % 1440;
        } });
        asi_debug::Menu::SetWeather({ { "Set by the game", "No storm", "Storm" }, [] { return weather.load(); }, [](int value)
        {
            requestedWeather = value;
        } });
        auto list = Engine::Pattern("48 8B 15 ? ? ? ? 0F 29 74 24 70 0F 57 F6 48 8B F9 F3 0F 11 45 C4 F3 0F 11 45 B0");
        views = injector::ReadRelativeOffset(list.get_first(3), 4, true).get<uint8_t*>();
        auto select = Engine::Pattern("40 53 48 83 EC 20 48 8B D9 48 8B 49 08 48 81 C1 D0 00 00 00 8B 51 08 E8 ? ? ? ? 48 85 C0 74 18");
        GetCamera = reinterpret_cast<decltype(GetCamera)>(injector::GetBranchDestination(select.get_first(23)).as_int());
        SetRotation = Engine::Pattern("40 53 48 83 EC 70 0F 57 C0 C6 41 40 01 8B 02 89 41 68 8B 42 04 48 8B D9").get_first<void(uint8_t*, const Vector*)>();
        GetView = reinterpret_cast<decltype(GetView)>(injector::GetBranchDestination(select.get_first(36)).as_int());
        // The derived gameplay camera replaces both tables after base construction.
        auto ctor = Engine::Pattern("4C 8D 1D ? ? ? ? 48 89 43 08 4C 89 1B 48 8B C3 48 83 C4 20 5B C3 48 83 C4 20 5B C3 CC CC CC CC CC CC CC E9 ? ? ? ? CC CC CC CC CC CC CC CC CC CC CC 48 8B 49 38 48 8B 01 48 FF 60 08");
        auto table = injector::ReadRelativeOffset(ctor.get_first(3), 4, true).get<void*>();
        Publish = reinterpret_cast<decltype(Publish)>(table[40]);
        injector::WriteMemory(&table[40], reinterpret_cast<void*>(OnPublish), true);
        ready = true;
        asi_debug::AddMenuPage();
        Camera::UseOwnMouse();
        Pad<0>::Attach(L"xinput1_3.dll");
        Pad<1>::Attach(L"xinput1_4.dll");
        Pad<2>::Attach(L"xinput9_1_0.dll");
    }

    void Attach(IDXGISwapChain* chain)
    {
        DXGI_SWAP_CHAIN_DESC desc{};
        if (SUCCEEDED(chain->GetDesc(&desc)))
            BindWindow(desc.OutputWindow);
        asi_overlay::shaders::Attach11(chain);
    }

    void Present(IDXGISwapChain* chain)
    {
        asi_overlay::shaders::Attach11(chain, true);
        asi_overlay::shaders::OverlayPass pass;
        std::scoped_lock lock(cameraMutex);
        overlay.Present(chain, ThisModule());
        passInput = Camera::PassesInput();
    }

    bool BlockInput()
    {
        return BlocksGame();
    }

    void Mouse(int x, int y)
    {
        Camera::AddMouse(x, y);
    }
}
#endif

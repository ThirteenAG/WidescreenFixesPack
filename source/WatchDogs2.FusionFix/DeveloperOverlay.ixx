module;

#ifdef ASI_OVERLAY
#include "stdafx.h"
#include "FixSettings.hpp"
#include <intrin.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")
#include <dxgi1_4.h>
#pragma comment(lib, "dxgi.lib")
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
    constexpr wchar_t Property[] = L"WatchDogs2.FusionFix.Overlay";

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
                    hook = safetyhook::create_inline(read, Read);
        }
    };

    // DirectInput also polls devices without going through the window procedure.
    template<int Slot>
    struct Input
    {
        static inline SafetyHookInline stateHook, dataHook;

        static HRESULT WINAPI State(void* device, DWORD size, void* data)
        {
            auto result = stateHook.unsafe_stdcall<HRESULT>(device, size, data);
            if (SUCCEEDED(result) && data && BlocksGame())
                std::memset(data, 0, size);
            return result;
        }

        static HRESULT WINAPI Data(void* device, DWORD size, DIDEVICEOBJECTDATA* data, DWORD* count, DWORD flags)
        {
            auto result = dataHook.unsafe_stdcall<HRESULT>(device, size, data, count, flags);
            if (SUCCEEDED(result) && count && BlocksGame())
                *count = 0;
            return result;
        }

        template<typename Interface, typename Device>
        static void Attach()
        {
            Microsoft::WRL::ComPtr<Interface> input;
            Microsoft::WRL::ComPtr<Device> device;
            if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, Slot == 0 ? IID_IDirectInput8A : IID_IDirectInput8W, reinterpret_cast<void**>(input.GetAddressOf()), nullptr)) ||
                FAILED(input->CreateDevice(GUID_SysKeyboard, &device, nullptr)))
                return;
            auto table = *reinterpret_cast<void***>(device.Get());
            stateHook = safetyhook::create_inline(table[9], State);
            dataHook = safetyhook::create_inline(table[10], Data);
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
        if (Camera::Message(message, wParam, lParam) || (message == WM_INPUT && BlocksGame()))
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

    void (*UpdateAll)(uint8_t*, float) = nullptr;
    void* (*GetCamera)(uint8_t*, int) = nullptr;
    uint8_t* (*GetView)(void*) = nullptr;
    void (*SetRotation)(uint8_t*, const Vector*) = nullptr;
    void (*SetTime)(unsigned, unsigned) = nullptr;
    uint8_t** environment = nullptr;
    std::atomic<float> hours = 0;
    std::atomic<int> requestedMinute = -1;

    uint8_t** terminals = nullptr;
    void (*SetPosition)(uint64_t, float, float, float) = nullptr;
    std::optional<Vector> playerPosition, destination;
    ULONGLONG playerSample = 0;
    uint64_t playerId = UINT64_MAX;

    // GetLocalPlayerEntityId uses the first terminal's player handle.
    void UpdatePlayer(uint8_t* data)
    {
        auto handle = *reinterpret_cast<uint8_t**>(data + 8);
        auto entity = handle ? *reinterpret_cast<uint8_t**>(handle + 16) : nullptr;
        if (!entity || (entity[160] & 0x10))
        {
            playerPosition.reset();
            destination.reset();
            return;
        }
        auto id = *reinterpret_cast<uint64_t*>(handle + 8);
        auto now = GetTickCount64();
        playerPosition = *reinterpret_cast<Vector*>(entity + 144);
        if (destination && playerId == id && now - playerSample < 500)
            SetPosition(id, destination->x, destination->y, destination->z);
        destination.reset();
        playerSample = now;
        playerId = id;
    }

    // The camera manager updates the game cameras before the renderer consumes their views.
    void OnUpdateAll(uint8_t* manager, float step)
    {
        UpdateAll(manager, step);
        auto list = *terminals;
        if (!list || !(*reinterpret_cast<unsigned*>(list + 20) & 0x7FFFFFFF))
            return;
        auto main = **reinterpret_cast<uint8_t***>(list + 8);
        auto cameras = *reinterpret_cast<uint8_t***>(manager + 24);
        auto count = *reinterpret_cast<unsigned*>(manager + 36) & 0x7FFFFFFF;
        for (unsigned i = 0; i < count; ++i)
        {
            auto camera = cameras[i];
            auto terminal = *reinterpret_cast<uint8_t**>(camera + 160);
            if (!terminal || terminal != main || !camera[64])
                continue;
            auto data = *reinterpret_cast<uint8_t**>(terminal + 8);
            if (!data || GetCamera(data + 224, *reinterpret_cast<int*>(data + 232)) != camera)
                continue;
            auto view = GetView(camera);
            if (!view)
                continue;

            std::scoped_lock lock(cameraMutex);
            UpdatePlayer(data);
            if (auto clock = *environment)
            {
                auto minute = requestedMinute.exchange(-1);
                if (minute >= 0)
                    SetTime(minute / 60, minute % 60);
                hours = *reinterpret_cast<float*>(clock + 960) / 3600.0f;
            }

            static auto last = std::chrono::steady_clock::now();
            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - last).count();
            last = now;
            auto position = *reinterpret_cast<Vector*>(view + 12);
            auto forward = *reinterpret_cast<Vector*>(view + 76);
            Vector up{ 0, 0, 1 };
            if (Camera::Update(dt, position, forward, up))
            {
                *reinterpret_cast<Vector*>(view + 12) = position;
                Vector angles{ std::asin(std::clamp(forward.z, -1.0f, 1.0f)), 0, std::atan2(-forward.x, forward.y) };
                SetRotation(view + 8, &angles);
            }
            break;
        }
    }

    std::atomic<int> rain = 0;
    SafetyHookInline rainHook;

    // Change only the blended precipitation during publication. Keep the forecast intact.
    void OnRain(uint8_t* manager, bool update)
    {
        auto mode = rain.load();
        auto& intensity = *reinterpret_cast<float*>(manager + 0xBB0);
        auto saved = intensity;
        if (mode)
            intensity = mode == 1 ? 0.0f : 1.0f;
        rainHook.unsafe_call<void>(manager, update);
        if (mode)
            intensity = saved;
    }


    void RegisterDebug()
    {
        auto player = Engine::Pattern("48 89 CA 48 8B 0D ? ? ? ? 48 8B 41 10 48 C1 E8 20 A9 FF FF FF 7F 74 1F 48 8B 41 08 48 8B 00 48 85 C0 74 13 48 8B 40 08 48 8B 48 08 48 8B 41 08");
        terminals = injector::ReadRelativeOffset(player.get_first(6), 4, true).get<uint8_t*>();
        SetPosition = Engine::Pattern("53 48 83 EC 70 0F 29 74 24 60 0F 29 7C 24 50 44 0F 29 44 24 40 44 0F 28 C1 0F 28 F3 0F 28 FA E8 ? ? ? ? 48 89 C3 FF 40 20 48 8B 48 10 48 85 C9 74 3C 8B 81 A0 00 00 00 C1 E8 04 A8 01 75 2F").get_first<void(uint64_t, float, float, float)>();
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

        auto time = Engine::Pattern("53 48 83 EC 20 48 8B 1D ? ? ? ? 41 89 D0 89 CA 48 8D 4C 24 40 45 31 C9 E8");
        SetTime = time.get_first<void(unsigned, unsigned)>();
        environment = injector::ReadRelativeOffset(time.get_first(8), 4, true).get<uint8_t*>();
        asi_debug::Menu::SetTime({ [] { return hours.load(); }, [](float value)
        {
            requestedMinute = int(std::round(value * 60.0f)) % 1440;
        } });
        auto publish = Engine::Pattern("B2 01 48 89 F9 E8 ? ? ? ? 48 89 F9 41 0F 28 C8 E8 ? ? ? ? 41 88 F0 48 89 F9 41 0F 28 C8 E8");
        rainHook = safetyhook::create_inline(reinterpret_cast<void*>(injector::GetBranchDestination(publish.get_first(5)).as_int()), OnRain);
        asi_debug::Menu::SetWeather({ { "Game", "No rain", "Heavy rain" }, [] { return rain.load(); }, [](int mode)
        {
            rain = mode;
        } });
        asi_debug::AddMenuPage();
        Pad<0>::Attach(L"xinput1_3.dll");
        Pad<1>::Attach(L"xinput1_4.dll");
        Pad<2>::Attach(L"xinput9_1_0.dll");

        // The terminal retrieves the selected component, then its scene view.
        auto select = Engine::Pattern("53 48 83 EC 20 48 89 CB 48 8B 49 08 48 81 C1 E0 00 00 00 8B 51 08 E8 ? ? ? ? 48 85 C0 74 18 48 89 C1 E8");
        GetCamera = reinterpret_cast<decltype(GetCamera)>(injector::GetBranchDestination(select.get_first(22)).as_int());
        GetView = reinterpret_cast<decltype(GetView)>(injector::GetBranchDestination(select.get_first(35)).as_int());
        SetRotation = Engine::Pattern("53 48 83 EC 70 C6 41 40 01 8B 02 48 89 CB 89 41 68 8B 42 04 4C 8D 44 24 20").get_first<void(uint8_t*, const Vector*)>();

        // The neighbouring managers have identical constructors except for the table displacement.
        auto ctor = Engine::Pattern("48 8D 15 47 4F 39 FE 48 89 10 44 89 48 28 4C 89 81 98 00 00 00");
        auto table = injector::ReadRelativeOffset(ctor.get_first(3), 4, true).get<void*>();
        UpdateAll = reinterpret_cast<decltype(UpdateAll)>(table[7]);
        injector::WriteMemory(&table[7], reinterpret_cast<void*>(OnUpdateAll), true);
    }

    std::atomic<IDXGISwapChain*> gameChain = nullptr;
    SafetyHookInline presentHook, present1Hook;
    SafetyHookInline createHook, createWindowHook;
    std::mutex chainMutex;

    void Draw(IDXGISwapChain* chain, UINT flags)
    {
        if ((flags & DXGI_PRESENT_TEST) || chain != gameChain.load())
            return;
        std::scoped_lock lock(cameraMutex);
        asi_overlay::shaders::Attach11(chain, true);
        asi_overlay::shaders::OverlayPass pass;
        overlay.Present(chain, ThisModule());
        passInput = Camera::PassesInput();
    }

    HRESULT WINAPI Present(IDXGISwapChain* chain, UINT interval, UINT flags)
    {
        Draw(chain, flags);
        return presentHook.unsafe_stdcall<HRESULT>(chain, interval, flags);
    }

    HRESULT WINAPI Present1(IDXGISwapChain1* chain, UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS* parameters)
    {
        Draw(chain, flags);
        return present1Hook.unsafe_stdcall<HRESULT>(chain, interval, flags, parameters);
    }

    void Attach(IDXGISwapChain* chain, IUnknown* device)
    {
        DXGI_SWAP_CHAIN_DESC desc{};
        if (!chain || FAILED(chain->GetDesc(&desc)) || !desc.OutputWindow)
            return;
        DWORD pid = 0;
        GetWindowThreadProcessId(desc.OutputWindow, &pid);
        if (pid != GetCurrentProcessId())
            return;

        std::scoped_lock lock(chainMutex);
        static std::once_flag input;
        std::call_once(input, []()
        {
            Input<0>::Attach<IDirectInput8A, IDirectInputDevice8A>();
            Input<1>::Attach<IDirectInput8W, IDirectInputDevice8W>();
        });
        asi_overlay::shaders::Attach11(chain);
        BindWindow(desc.OutputWindow);

        auto table = *reinterpret_cast<void***>(chain);
        if (!presentHook)
            presentHook = safetyhook::create_inline(table[8], Present);
        Microsoft::WRL::ComPtr<IDXGISwapChain1> chain1;
        if (!present1Hook && SUCCEEDED(chain->QueryInterface(IID_PPV_ARGS(&chain1))))
            present1Hook = safetyhook::create_inline((*reinterpret_cast<void***>(chain1.Get()))[22], Present1);
        gameChain = chain;
    }

    HRESULT WINAPI CreateChain(IDXGIFactory* factory, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** chain)
    {
        auto result = createHook.unsafe_stdcall<HRESULT>(factory, device, desc, chain);
        if (SUCCEEDED(result) && chain)
            Attach(*chain, device);
        return result;
    }

    HRESULT WINAPI CreateWindowChain(IDXGIFactory2* factory, IUnknown* device, HWND window, const DXGI_SWAP_CHAIN_DESC1* desc,
        const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fullscreen, IDXGIOutput* output, IDXGISwapChain1** chain)
    {
        auto result = createWindowHook.unsafe_stdcall<HRESULT>(factory, device, window, desc, fullscreen, output, chain);
        if (SUCCEEDED(result) && chain)
            Attach(*chain, device);
        return result;
    }
}

export namespace DeveloperOverlay
{
    void Init()
    {
        Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
            throw std::runtime_error("No DXGI factory");
        auto table = *reinterpret_cast<void***>(factory.Get());
        createHook = safetyhook::create_inline(table[10], CreateChain);
        createWindowHook = safetyhook::create_inline(table[15], CreateWindowChain);
        WFP::onInitEventAsync() += RegisterDebug;
    }
}
#endif

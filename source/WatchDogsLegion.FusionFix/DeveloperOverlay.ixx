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
#include <overlay/OverlayD3D12.hpp>
#pragma comment(lib, "d3d12.lib")
#include <overlay/DebugPage.hpp>
#include <overlay/shaders/Device11.hpp>
#pragma comment(lib, "version.lib")
#endif

export module DeveloperOverlay;

#ifdef ASI_OVERLAY
import Engine;

namespace
{
    asi_overlay::D3D11Overlay renderer11;
    asi_overlay::D3D12Overlay renderer12;
    std::atomic<asi_overlay::Overlay*> active = nullptr;
    std::recursive_mutex drawMutex;
    constexpr wchar_t Property[] = L"WatchDogsLegion.FusionFix.Overlay";

    using Camera = asi_debug::FreeCamera;
    using Vector = asi_debug::Vector;
    std::atomic<bool> passInput = false;

    bool BlocksGame()
    {
        auto overlay = active.load();
        return (overlay && overlay->BlocksInput()) || (Camera::Active() && !passInput.load());
    }

    // Keep input available to the overlay and other plugins.
    bool BlockDeviceRead(void* address)
    {
        if (!BlocksGame())
            return false;
        HMODULE caller = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(address), &caller);
        return caller == Engine::Module() || caller == GetModuleHandleW(nullptr);
    }

    template<int Slot>
    struct Pad
    {
        static inline SafetyHookInline hook;

        static DWORD WINAPI Read(DWORD index, XINPUT_STATE* state)
        {
            auto result = hook.unsafe_stdcall<DWORD>(index, state);
            if (result == ERROR_SUCCESS && state && BlockDeviceRead(_ReturnAddress()))
                state->Gamepad = {};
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
            if (SUCCEEDED(result) && data && BlockDeviceRead(_ReturnAddress()))
                std::memset(data, 0, size);
            return result;
        }

        static HRESULT WINAPI Data(void* device, DWORD size, DIDEVICEOBJECTDATA* data, DWORD* count, DWORD flags)
        {
            auto result = dataHook.unsafe_stdcall<HRESULT>(device, size, data, count, flags);
            if (SUCCEEDED(result) && count && BlockDeviceRead(_ReturnAddress()))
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
        auto overlay = active.load();
        if (overlay && overlay->Message(window, message, wParam, lParam, result))
            return message == WM_INPUT ? DefWindowProcW(window, message, wParam, lParam) : result;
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

    struct WorldTime
    {
        float seconds;
        uint32_t day;
    };

    uint8_t** terminals = nullptr;
    uint8_t* (*SelectedCamera)(uint8_t*) = nullptr;
    void (*SetRotation)(uint8_t*, const Vector*) = nullptr;
    uintptr_t (*SetPosition)(uint8_t*, const Vector*) = nullptr;
    uintptr_t (*SetTime)(uint8_t*, const WorldTime*) = nullptr;
    void* gameplayReturn = nullptr;
    std::atomic<float> speed = 1.0f;
    std::atomic<int> rain = 0;
    SafetyHookInline weatherHook, clockHook;

    std::mutex playerMutex;
    std::optional<Vector> destination;
    Vector playerPosition;
    uint64_t playerIdentity = 0;
    ULONGLONG playerSample = 0;

    void UpdatePlayer(uint8_t* data)
    {
        auto handle = *reinterpret_cast<uint8_t**>(data + 8);
        auto entity = handle ? *reinterpret_cast<uint8_t**>(handle + 24) : nullptr;
        std::optional<Vector> move;
        {
            std::scoped_lock lock(playerMutex);
            if (!entity || (entity[184] & 0x18))
            {
                playerIdentity = 0;
                destination.reset();
                return;
            }
            auto now = GetTickCount64();
            auto id = *reinterpret_cast<uint64_t*>(handle + 16);
            if (playerIdentity == id && now - playerSample < 500)
                move = destination;
            destination.reset();
            playerIdentity = id;
            playerSample = now;
            playerPosition = *reinterpret_cast<Vector*>(entity + 64);
        }
        if (move)
            SetPosition(entity, &*move);
    }

    // Only the gameplay publisher tail-calls this writer with the live scene view.
    void OnView(SafetyHookContext& ctx)
    {
        if (*reinterpret_cast<void**>(ctx.rsp + 0xD8) != gameplayReturn)
            return;
        auto manager = *terminals;
        if (!manager)
            return;
        auto count = *reinterpret_cast<uint32_t*>(manager + 20);
        if (!(count & 0x7FFFFFFF))
            return;
        auto list = reinterpret_cast<uint8_t**>(manager + 24);
        if (!(count & 0x80000000))
            list = *reinterpret_cast<uint8_t***>(list);
        auto camera = reinterpret_cast<uint8_t*>(ctx.rdi);
        if (!list || !*list || *reinterpret_cast<uint8_t**>(camera + 152) != *list)
            return;
        auto data = *reinterpret_cast<uint8_t**>(*list + 8);
        if (!data || SelectedCamera(data + 208) != camera)
            return;

        UpdatePlayer(data);
        auto view = reinterpret_cast<uint8_t*>(ctx.rbx);
        auto position = *reinterpret_cast<Vector*>(view + 4);
        auto forward = *reinterpret_cast<Vector*>(view + 56);
        Vector up{ 0, 0, 1 };
        std::scoped_lock lock(drawMutex);
        static auto last = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        if (Camera::Update(dt, position, forward, up))
        {
            *reinterpret_cast<Vector*>(view + 4) = position;
            Vector angles{ std::asin(std::clamp(forward.z, -1.0f, 1.0f)), 0, std::atan2(-forward.x, forward.y) };
            SetRotation(view, &angles);
        }
    }

    std::mutex timeMutex;
    float hours = 0;
    int requestedMinute = -1;
    uintptr_t clockIdentity = 0;
    ULONGLONG clockSample = 0;

    void OnClock(uint8_t* clock, float dt)
    {
        clockHook.unsafe_call<void>(clock, dt);
        auto& current = *reinterpret_cast<WorldTime*>(clock + 160);
        int minute = -1;
        {
            std::scoped_lock lock(timeMutex);
            auto now = GetTickCount64();
            if (clockIdentity == reinterpret_cast<uintptr_t>(clock) && now - clockSample < 500)
                minute = requestedMinute;
            requestedMinute = -1;
            clockIdentity = reinterpret_cast<uintptr_t>(clock);
            clockSample = now;
            hours = current.seconds / 3600.0f;
        }
        if (minute >= 0)
        {
            WorldTime value{ minute * 60.0f, current.day };
            SetTime(clock, &value);
        }
    }

    // Keep interior checks and restore the forecast after publication.
    void OnWeather(uint8_t* state, bool update)
    {
        auto mode = rain.load();
        if (!mode)
            return weatherHook.unsafe_call<void>(state, update);
        auto& intensity = *reinterpret_cast<float*>(state + 0xB58);
        auto saved = intensity;
        auto enabled = state[0x400];
        intensity = mode == 1 ? 0.0f : 1.0f;
        if (mode == 2)
            state[0x400] = 1;
        weatherHook.unsafe_call<void>(state, update);
        intensity = saved;
        state[0x400] = enabled;
    }

    void RegisterDebug()
    {
        auto terminal = Engine::Pattern("F3 0F 10 7F 7C F3 44 0F 10 05 ? ? ? ? 48 8B 05 ? ? ? ? 48 8B 48 10 4C 85 F1");
        terminals = injector::ReadRelativeOffset(terminal.get_first(17), 4, true).get<uint8_t*>();
        SelectedCamera = Engine::Pattern("56 48 83 EC 20 48 63 41 08 48 83 F8 04 75 08 31 C0 48 83 C4 20 5E C3 48 8D 04 40 80 7C C1 10 00").get_first<uint8_t*(uint8_t*)>();
        SetPosition = Engine::Pattern("48 81 EC 98 00 00 00 48 8B 05 ? ? ? ? 48 31 E0 48 89 84 24 90 00 00 00 0F 28 41 10 0F 28 49 20 0F 28 51 30 0F 29 54 24 40 0F 29 4C 24 30 0F 29 44 24 20 44 8B 41 4C 48 8B 02 8B 52 08").get_first<uintptr_t(uint8_t*, const Vector*)>();
        gameplayReturn = Engine::Pattern("48 89 F1 41 0F 28 C9 E8 ? ? ? ? 48 89 F1 E8 ? ? ? ? 48 8B 4C 24 38").get_first(12);
        auto rotation = Engine::Pattern("E8 ? ? ? ? 48 89 D9 0F 28 CF 45 31 C0 E8 ? ? ? ? 48 89 D9 41 0F 28 C8 E8 ? ? ? ? F3 0F 59 B7 8C 00 00 00");
        SetRotation = reinterpret_cast<decltype(SetRotation)>(injector::GetBranchDestination(rotation.get_first()).as_int());
        static auto viewHook = safetyhook::create_mid(rotation.get_first(5), OnView);

        SetTime = Engine::Pattern("56 57 53 48 83 EC 40 0F 29 74 24 30 48 89 CE 48 8B 05 ? ? ? ? 48 31 E0 48 89 44 24 28 F3 0F 10 32 F3 0F 5C B1 A0 00 00 00").get_first<uintptr_t(uint8_t*, const WorldTime*)>();
        clockHook = safetyhook::create_inline(Engine::Pattern("56 57 48 81 EC F8 00 00 00 0F 29 BC 24 E0 00 00 00 0F 29 B4 24 D0 00 00 00 48 89 CE 48 8B 05 ? ? ? ? 48 31 E0 48 89 84 24 C8 00 00 00 48 8B 41 70").get_first(), OnClock);
        weatherHook = safetyhook::create_inline(Engine::Pattern("56 57 55 53 48 83 EC 68 0F 29 7C 24 50 0F 29 74 24 40 48 8B 05 ? ? ? ? 48 31 E0 48 89 44 24 38 F3 0F 10 81 58 0B 00 00").get_first(), OnWeather);

        // Scale simulation time before accumulation. Leave real time and pause handling intact.
        auto timer = Engine::Pattern("F2 0F 10 46 78 F2 0F 59 C1 F2 0F 11 46 50 66 0F 10 56 30 66 0F 28 E0");
        static auto speedHook = safetyhook::create_mid(timer.get_first(5), [](SafetyHookContext& ctx)
        {
            ctx.xmm0.f64[0] *= speed.load();
        });

        asi_debug::Menu::SetSpeed({ [] { return speed.load(); }, [](float value) { speed = value; }, 0.05f });
        asi_debug::Menu::SetTime({ []()
        {
            std::scoped_lock lock(timeMutex);
            return requestedMinute >= 0 ? requestedMinute / 60.0f : hours;
        }, [](float value)
        {
            std::scoped_lock lock(timeMutex);
            requestedMinute = int(std::round(value * 60.0f)) % 1440;
        } });
        asi_debug::Menu::SetWeather({ { "Game", "No rain", "Heavy rain" }, [] { return rain.load(); }, [](int mode)
        {
            rain = mode;
        } });
        asi_debug::Menu::SetTeleport({ [](Vector& position)
        {
            std::scoped_lock lock(playerMutex);
            if (!playerIdentity || GetTickCount64() - playerSample >= 500)
                return false;
            position = playerPosition;
            return true;
        }, [](const Vector& position)
        {
            std::scoped_lock lock(playerMutex);
            if (playerIdentity && GetTickCount64() - playerSample < 500)
                destination = position;
        } });
        asi_debug::AddMenuPage();
        Pad<0>::Attach(L"xinput1_3.dll");
        Pad<1>::Attach(L"xinput1_4.dll");
        Pad<2>::Attach(L"xinput9_1_0.dll");
    }


    std::atomic<IDXGISwapChain*> gameChain = nullptr;
    SafetyHookInline presentHook, present1Hook;
    SafetyHookInline createHook, createWindowHook;
    std::mutex chainMutex;

    void Draw(IDXGISwapChain* chain, UINT flags)
    {
        if ((flags & DXGI_PRESENT_TEST) || chain != gameChain.load())
            return;
        std::scoped_lock lock(drawMutex);
        if (active == &renderer12)
            renderer12.Present(chain, ThisModule());
        else
        {
            asi_overlay::shaders::Attach11(chain, true);
            asi_overlay::shaders::OverlayPass pass;
            renderer11.Present(chain, ThisModule());
        }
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
        std::scoped_lock draw(drawMutex);
        if (renderer12.SetQueue(device))
            active = &renderer12;
        else
        {
            Microsoft::WRL::ComPtr<ID3D11Device> d3d11;
            if (FAILED(chain->GetDevice(IID_PPV_ARGS(&d3d11))))
                return;
            active = &renderer11;
            asi_overlay::shaders::Attach11(d3d11.Get());
        }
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

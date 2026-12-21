module;

#include "stdafx.h"
#ifdef ASI_OVERLAY
#include <dxgi1_2.h>
#include <optional>
#include <overlay/OverlayD3D11.hpp>
#include <overlay/DebugPage.hpp>
#pragma comment(lib, "dxgi.lib")
#endif

export module DevOverlay;

#ifdef ASI_OVERLAY
namespace
{
    asi_overlay::D3D11Overlay overlay;
    std::atomic<bool> blockMouse{};
    SafetyHookInline legacy, modern, present, present1;
    std::atomic<IDXGISwapChain*> primary{};
    std::atomic<HWND> window{};
    constexpr auto previous = L"Mafia2DefinitiveEdition.FusionFix.Debug.WndProc";
    thread_local bool drawing{};
    using namespace asi_debug;
    std::recursive_mutex cameraMutex;
    uintptr_t* game{};
    uintptr_t* environment{};
    bool (*lockControls)(void*, bool){};
    void (*setClock)(void*, const char*, const char*){};
    uintptr_t player{};
    bool ownsLock{};
    float hours{}, requestedTime{ -1.0f };
    Vector position;
    std::optional<Vector> destination;

    struct Matrix
    {
        float rows[3][4];

        Vector Column(int i) const
        {
            return { rows[0][i], rows[1][i], rows[2][i] };
        }

        void Set(int i, Vector v)
        {
            rows[0][i] = v.x;
            rows[1][i] = v.y;
            rows[2][i] = v.z;
        }
    };

    void UpdateView(SafetyHookContext& ctx)
    {
        // Only the main player camera, after the director and before the frame consumes the transform.
        if (*reinterpret_cast<int*>(ctx.rdi + 320) != 1)
            return;
        std::lock_guard guard(cameraMutex);
        auto current = *game ? *reinterpret_cast<uintptr_t*>(*game + 384) : 0;
        if (current && *reinterpret_cast<uint8_t*>(current + 36) != 16)
            current = 0;
        if (current != player)
        {
            destination.reset();
            requestedTime = -1.0f;
            ownsLock = false;
            player = current;
        }

        using Clock = std::chrono::steady_clock;
        static auto last = Clock::now();
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        FreeCamera::window = window;
        static thread_local Matrix view;
        view = *reinterpret_cast<const Matrix*>(ctx.rdx);
        auto eye = view.Column(3);
        auto forward = view.Column(1);
        Vector up{ 0, 0, 1 };
        bool replace = FreeCamera::Active() && blockMouse.load();
        if (replace)
        {
            eye = FreeCamera::Position();
            forward = FreeCamera::Forward();
            up = forward.Cross(up).Normalized().Cross(forward);
        }
        else
            replace = FreeCamera::Update(dt, eye, forward, up);
        if (replace)
        {
            view.Set(0, forward.Cross(up).Normalized());
            view.Set(1, forward);
            view.Set(2, up);
            view.Set(3, eye);
            ctx.rdx = reinterpret_cast<uintptr_t>(&view);
        }
        if (!player)
            return;
        bool block = FreeCamera::BlocksGameInput() || blockMouse.load();
        if (block && !ownsLock)
            ownsLock = !lockControls(nullptr, true);
        else if (!block && ownsLock)
        {
            lockControls(nullptr, false);
            ownsLock = false;
        }
        auto methods = *reinterpret_cast<uintptr_t**>(player);
        if (destination)
        {
            reinterpret_cast<void(*)(uintptr_t, const Vector*)>(methods[32])(player, &*destination);
            destination.reset();
        }
        Vector value;
        position = *reinterpret_cast<Vector*(*)(uintptr_t, Vector*)>(methods[36])(player, &value);
        auto weather = *environment ? *reinterpret_cast<uintptr_t*>(*environment + 32) : 0;
        if (weather)
        {
            if (requestedTime >= 0.0f)
            {
                auto minutes = int(std::lround(requestedTime * 60.0f)) % 1440;
                char clock[16]{};
                snprintf(clock, sizeof(clock), "%02d:%02d", minutes / 60, minutes % 60);
                setClock(nullptr, "", clock);
                requestedTime = -1.0f;
            }
            hours = *reinterpret_cast<float*>(weather + 80) * 24.0f;
        }
    }

    void InstallCamera()
    {
        auto controls = hook::pattern("48 89 74 24 10 57 48 83 EC 20 48 8B 05 ? ? ? ? 0F B6 F2 48 8B B8 80 01 00 00 48 85 FF 74 40 80 7F 24 10").get_first<uint8_t>();
        game = reinterpret_cast<uintptr_t*>(injector::ReadRelativeOffset(controls + 13).as_int());
        lockControls = reinterpret_cast<decltype(lockControls)>(controls);
        auto clock = hook::pattern("40 53 48 83 EC 30 48 8B 05 ? ? ? ? 48 8B DA 48 83 78 20 00 74 48 49 8B D0 48 8D 4C 24 20").get_first<uint8_t>();
        environment = reinterpret_cast<uintptr_t*>(injector::ReadRelativeOffset(clock + 9).as_int());
        setClock = reinterpret_cast<decltype(setClock)>(clock);
        Menu::SetTeleport({
            [](Vector& out) { out = position; return player != 0; },
            [](const Vector& target) { if (player) destination = target; }
        });
        Menu::SetTime({
            [] { return hours; },
            [](float value) { if (player) requestedTime = value; }
        });
        static auto normal = safetyhook::create_mid(hook::pattern("48 8B 8F 90 01 00 00 48 8D 57 0C E8 ? ? ? ? 33 DB E9 ? ? ? ? F3 0F 10 AF 64 01 00 00").get_first(11), UpdateView);
        static auto tilted = safetyhook::create_mid(hook::pattern("48 8B 8F 90 01 00 00 48 8D 55 B0 0F 11 75 B0 0F 11 5D C0 0F 11 55 D0 E8").get_first(23), UpdateView);
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
    {
        auto proc = reinterpret_cast<WNDPROC>(GetPropW(hwnd, previous));
        LRESULT result{};
        if (hwnd == window && overlay.Message(hwnd, msg, w, l, result))
            return result;
        if (hwnd == window)
        {
            std::lock_guard guard(cameraMutex);
            if (FreeCamera::Message(msg, w, l) && w != VK_ESCAPE)
                return 0;
        }
        if (msg == WM_NCDESTROY)
            RemovePropW(hwnd, previous);
        return CallWindowProcW(proc, hwnd, msg, w, l);
    }

    void Draw(IDXGISwapChain* chain, UINT interval, UINT flags)
    {
        if (chain != primary || (flags & DXGI_PRESENT_TEST))
            return;
        HMODULE module{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Draw), &module);
        overlay.Present(chain, module);
        blockMouse = overlay.BlocksInput();
    }

    HRESULT WINAPI Present(IDXGISwapChain* chain, UINT interval, UINT flags)
    {
        const bool nested = std::exchange(drawing, true);
        if (!nested)
            Draw(chain, interval, flags);
        auto result = present.unsafe_stdcall<HRESULT>(chain, interval, flags);
        drawing = nested;
        return result;
    }

    HRESULT WINAPI Present1(IDXGISwapChain1* chain, UINT interval, UINT flags, const DXGI_PRESENT_PARAMETERS* params)
    {
        const bool nested = std::exchange(drawing, true);
        if (!nested)
            Draw(chain, interval, flags);
        auto result = present1.unsafe_stdcall<HRESULT>(chain, interval, flags, params);
        drawing = nested;
        return result;
    }

    void Attach(IUnknown* device, IDXGISwapChain* chain)
    {
        DXGI_SWAP_CHAIN_DESC desc{};
        if (!chain || FAILED(chain->GetDesc(&desc)))
            return;
        HWND hwnd = desc.OutputWindow;
        DWORD pid{};
        GetWindowThreadProcessId(hwnd, &pid);
        if (!hwnd || pid != GetCurrentProcessId() || GetAncestor(hwnd, GA_ROOT) != hwnd)
            return;
        ID3D11Device* renderer{};
        if (FAILED(device->QueryInterface(IID_PPV_ARGS(&renderer))))
            return;
        renderer->Release();
        if (!GetPropW(hwnd, previous))
        {
            auto proc = GetWindowLongPtrW(hwnd, GWLP_WNDPROC);
            if (!proc || !SetPropW(hwnd, previous, reinterpret_cast<HANDLE>(proc)))
                return;
            if (!SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc)))
            {
                RemovePropW(hwnd, previous);
                return;
            }
        }
        static std::once_flag once;
        std::call_once(once, [chain]()
        {
            present = safetyhook::create_inline((*reinterpret_cast<void***>(chain))[8], Present);
            IDXGISwapChain1* newer{};
            if (SUCCEEDED(chain->QueryInterface(IID_PPV_ARGS(&newer))))
            {
                present1 = safetyhook::create_inline((*reinterpret_cast<void***>(newer))[22], Present1);
                newer->Release();
            }
        });
        window = hwnd;
        primary = chain;
    }

    HRESULT WINAPI CreateChain(IDXGIFactory* self, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** chain)
    {
        auto result = legacy.unsafe_stdcall<HRESULT>(self, device, desc, chain);
        if (SUCCEEDED(result))
            Attach(device, *chain);
        return result;
    }

    HRESULT WINAPI CreateWindowChain(IDXGIFactory2* self, IUnknown* device, HWND hwnd, const DXGI_SWAP_CHAIN_DESC1* desc,
        const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* full, IDXGIOutput* output, IDXGISwapChain1** chain)
    {
        auto result = modern.unsafe_stdcall<HRESULT>(self, device, hwnd, desc, full, output, chain);
        if (SUCCEEDED(result))
            Attach(device, *chain);
        return result;
    }
}

export bool DebugBlocksMouse()
{
    std::lock_guard guard(cameraMutex);
    return blockMouse.load() || FreeCamera::BlocksGameInput();
}

export void InitDeveloperOverlay()
{
    InstallCamera();
    asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
    {
        std::lock_guard guard(cameraMutex);
        DrawMenu(ui);
    }, -100);
    IDXGIFactory2* factory{};
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
    {
        auto table = *reinterpret_cast<void***>(factory);
        legacy = safetyhook::create_inline(table[10], CreateChain);
        modern = safetyhook::create_inline(table[15], CreateWindowChain);
        factory->Release();
    }
    WFP::onShutdownEvent() += []()
    {
        auto hwnd = window.exchange(nullptr);
        primary = nullptr;
        if (hwnd && GetWindowLongPtrW(hwnd, GWLP_WNDPROC) == reinterpret_cast<LONG_PTR>(WindowProc))
        {
            SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GetPropW(hwnd, previous)));
            RemovePropW(hwnd, previous);
        }
        overlay.ShutdownRenderer();
    };
}
#endif


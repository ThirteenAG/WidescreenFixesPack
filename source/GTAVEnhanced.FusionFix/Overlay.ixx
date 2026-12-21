module;

#include "stdafx.h"
#ifdef ASI_OVERLAY
#include <dxgi1_2.h>
#include <overlay/OverlayD3D12.hpp>
#pragma comment(lib, "dxgi.lib")
#endif

export module DevOverlay;

#ifdef ASI_OVERLAY
namespace
{
    asi_overlay::D3D12Overlay overlay;
    SafetyHookInline legacy, modern, present, present1;
    std::atomic<IDXGISwapChain*> primary{};
    std::atomic<HWND> window{};
    constexpr auto previous = L"GTAVEnhanced.FusionFix.Debug.WndProc";
    thread_local bool drawing{};
    thread_local DXGI_SWAP_CHAIN_DESC display{};
    thread_local UINT syncInterval{};

    struct WeatherType
    {
        const char* name;
        uint32_t hash;
    };

    constexpr WeatherType types[] = {
        { "Automatic", 0 }, { "Extra sunny", 0x97AA0A79 }, { "Clear", 0x36A83D84 },
        { "Clouds", 0x30FDAF5C }, { "Smog", 0x10DCF4B5 }, { "Fog", 0xAE737644 },
        { "Overcast", 0xBB898D2D }, { "Rain", 0x54A69840 }, { "Thunder", 0xB677829F },
        { "Clearing", 0x6DB1A50D }, { "Neutral", 0xA4CA1326 }, { "Snow", 0xEFB6EFF6 },
        { "Blizzard", 0x27EA2814 }, { "Light snow", 0x23FB812B }, { "Christmas", 0xAAC9C895 }
    };

    std::atomic<int> selected{ -1 }, requested{ -1 };
    void (*forceWeather)(uintptr_t, int, bool){};
    void (*clearWeather)(uintptr_t){};

    void UpdateWeather(SafetyHookContext& ctx)
    {
        // Resolve names against the loaded weather table before the game reads the override.
        auto weather = ctx.rsi;
        int count = *reinterpret_cast<const int*>(weather);
        if (count < 1 || count > 34)
            return;
        auto hash = [weather](int slot) { return *reinterpret_cast<const uint32_t*>(weather + 4 + slot * 196); };
        int change = requested.exchange(-1);
        if (change == 0)
            clearWeather(weather);
        else if (change > 0 && change < static_cast<int>(std::size(types)))
        {
            for (int i = 0; i < count; ++i)
            {
                if (hash(i) == types[change].hash)
                {
                    forceWeather(weather, i, true);
                    break;
                }
            }
        }
        int slot = *reinterpret_cast<const int*>(weather + 0x1BB0);
        int index = slot == -1 ? 0 : -1;
        if (slot >= 0 && slot < count)
        {
            for (int i = 1; i < static_cast<int>(std::size(types)); ++i)
                if (types[i].hash == hash(slot))
                    index = i;
        }
        selected = index;
    }

    std::atomic<int> clockMinutes{ -1 }, requestedMinutes{ -1 };
    std::atomic<bool> stopClock{};
    void (*setClock)(int, int, int){};
    const int* hour{};
    const int* minute{};
    const uint32_t* elapsed{};
    uint32_t* lastMinute{};

    void UpdateClock(SafetyHookContext& ctx)
    {
        int change = requestedMinutes.exchange(-1);
        if (change >= 0 && change < 1440)
            setClock(change / 60, change % 60, 0);

        // Keep the partial minute intact, just as the game's paused clock does.
        if (stopClock)
            *lastMinute = static_cast<uint32_t>(ctx.r12) - *elapsed;
        clockMinutes = *hour * 60 + *minute;
    }

    std::atomic<float> gameSpeed{ 1.0f };

    void InstallSpeed()
    {
        // Scale the timer's combined value without replacing any of its inputs.
        static auto speedHook = safetyhook::create_mid(hook::pattern("F3 44 0F 11 15 ? ? ? ? E8 ? ? ? ? 48 8B 0D ? ? ? ? 48 29 C8 0F 57 F6 F3 48 0F 2A F0").get_first(), [](SafetyHookContext& ctx)
        {
            ctx.xmm10.f32[0] *= gameSpeed.load();
        });
    }

    void InstallClock()
    {
        auto setter = hook::pattern("48 83 EC 28 F3 41 0F 2A C0 89 0D ? ? ? ? 89 15 ? ? ? ? F3 0F 5E 05 ? ? ? ? 8B 05 ? ? ? ? F3 48 0F 2A C8 44 89 05").get_first<uint8_t>();
        auto update = hook::pattern("8B 05 ? ? ? ? 44 39 E0 76 0A 44 89 25 ? ? ? ? 44 89 E0 44 89 E1 29 C1 44 39 E9").get_first<uint8_t>();
        auto target = [](uint8_t* displacement)
        {
            return displacement + 4 + *reinterpret_cast<int32_t*>(displacement);
        };
        setClock = reinterpret_cast<void(*)(int, int, int)>(setter);
        hour = reinterpret_cast<const int*>(target(setter + 11));
        minute = reinterpret_cast<const int*>(target(setter + 17));
        elapsed = reinterpret_cast<const uint32_t*>(target(setter + 57));
        lastMinute = reinterpret_cast<uint32_t*>(target(update + 2));
        static auto clockHook = safetyhook::create_mid(update, UpdateClock);
    }

    void InstallWeather()
    {
        forceWeather = hook::pattern("56 57 48 83 EC 28 45 89 C1 89 D6 48 89 CF 45 31 C0 E8 ? ? ? ? 89 B7 B0 1B 00 00").get_first<void(uintptr_t, int, bool)>();
        clearWeather = hook::pattern("56 48 83 EC 20 83 B9 B0 1B 00 00 00 0F 88 ? ? ? ? 48 89 CE C7 81 B0 1B 00 00").get_first<void(uintptr_t)>();
        static auto update = safetyhook::create_mid(hook::pattern("8B 86 B0 1B 00 00 85 C0 78 0C 89 86 B0 1A 00 00 89 86 AC 1A 00 00").get_first(), UpdateWeather);
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
    {
        auto proc = reinterpret_cast<WNDPROC>(GetPropW(hwnd, previous));
        LRESULT result{};
        if (hwnd == window && overlay.Message(hwnd, msg, w, l, result))
            return result;
        if (msg == WM_NCDESTROY)
            RemovePropW(hwnd, previous);
        return CallWindowProcW(proc, hwnd, msg, w, l);
    }

    void Draw(IDXGISwapChain* chain, UINT interval, UINT flags)
    {
        if (chain != primary || (flags & DXGI_PRESENT_TEST) || FAILED(chain->GetDesc(&display)))
            return;
        syncInterval = interval;
        HMODULE module{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Draw), &module);
        overlay.Present(chain, module);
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
        if (!overlay.SetQueue(device))
            return;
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

export void InitDeveloperOverlay()
{
    InstallSpeed();
    InstallClock();
    InstallWeather();
    asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
    {
        if (ui.Section("World"))
        {
            float speed = gameSpeed;
            if (ui.Percent("Game speed", speed, 0.1f, 1.0f, "100% is normal."))
                gameSpeed = speed;
            int current = clockMinutes;
            if (current >= 0 && current < 1440)
            {
                float value = static_cast<float>(current);
                char shown[8];
                snprintf(shown, sizeof(shown), "%02d:%02d", current / 60, current % 60);
                if (ui.Slider("Time of day", value, 0.0f, 1439.0f, 1.0f, shown))
                    requestedMinutes = static_cast<int>(value + 0.5f);
                bool freeze = stopClock;
                if (ui.Toggle("Stop the clock", freeze))
                    stopClock = freeze;
            }
            static const auto names = []()
            {
                std::vector<std::string> labels;
                for (const auto& type : types)
                    labels.emplace_back(type.name);
                return labels;
            }();
            int choice = selected;
            if (ui.Combo("Weather", choice, names, "Automatic returns control to the game.", "Other"))
                requested = choice;
        }
        if (ui.Section("Display"))
        {
            ui.Value("Renderer", "Direct3D 12");
            ui.Value("Back buffer", std::to_string(display.BufferDesc.Width) + " x " + std::to_string(display.BufferDesc.Height) + " pixels");
            ui.Value("Window mode", display.Windowed ? "Windowed" : "Exclusive fullscreen");
            ui.Value("Sync interval", syncInterval == 0 ? "Immediate" : syncInterval == 1 ? "Every refresh" : std::to_string(syncInterval) + " refresh periods");
        }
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


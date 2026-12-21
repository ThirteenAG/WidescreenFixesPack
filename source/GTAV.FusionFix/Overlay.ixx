module;

#include "stdafx.h"
#ifdef ASI_OVERLAY
#include <dxgi1_2.h>
#include <chrono>
#include <overlay/OverlayD3D11.hpp>
#include <overlay/shaders/Device11.hpp>
#include <overlay/DebugPage.hpp>
#pragma comment(lib, "dxgi.lib")
#endif

export module DevOverlay;

#ifdef ASI_OVERLAY
namespace
{
    asi_overlay::D3D11Overlay overlay;
    SafetyHookInline legacy, modern, present, present1;
    std::atomic<IDXGISwapChain*> primary{};
    std::atomic<HWND> window{};
    constexpr auto previous = L"GTAV.FusionFix.Debug.WndProc";
    thread_local bool drawing{};
    thread_local DXGI_SWAP_CHAIN_DESC display{};
    thread_local UINT syncInterval{};

    using Camera = asi_debug::FreeCamera;
    using Vector = asi_debug::Vector;
    using Clock = std::chrono::steady_clock;

    struct alignas(16) Frame
    {
        uint8_t header[16];
        Vector right;
        float rightW;
        Vector forward;
        float forwardW;
        Vector up;
        float upW;
        Vector position;
        float positionW;
        uint8_t lens[32];
        float fov;
        uint8_t tail[108];
    };
    static_assert(sizeof(Frame) == 0xE0 && offsetof(Frame, fov) == 0x70);

    SafetyHookInline propagate;
    uintptr_t* factory{};
    float (*ground)(void*, const Vector*, bool*, void*, void*, int){};
    std::mutex playerMutex;
    uintptr_t currentPed{}, currentEntity{};
    Vector playerPosition;
    std::optional<Vector> destination;
    Clock::time_point deadline;
    const char* moveStatus{};

    void (*setHealth)(uintptr_t, float, bool, bool){};
    void (*setWanted)(uintptr_t, int){};
    int wanted{}, wantedRequest{ -1 };
    bool heal{}, protect{}, repair{};
    int healthPercent{}, armourPercent{};

    void UpdatePlayer()
    {
        auto ped = *factory ? *reinterpret_cast<uintptr_t*>(*factory + 8) : 0;
        auto entity = ped;
        if (ped && (*reinterpret_cast<uint32_t*>(ped + 0x1448) & (1u << 30)))
            entity = *reinterpret_cast<uintptr_t*>(ped + 0x1530);

        std::unique_lock lock(playerMutex);
        if (ped != currentPed || entity != currentEntity)
        {
            if (currentPed != ped)
                Camera::Set(false);
            wantedRequest = -1;
            heal = protect = repair = false;
            currentPed = ped;
            currentEntity = entity;
            destination.reset();
            moveStatus = nullptr;
        }
        if (!entity)
            return;
        auto info = *reinterpret_cast<uintptr_t*>(ped + 0x10A8);
        if (info)
        {
            auto level = info + 0x830;
            if (wantedRequest >= 0 && wantedRequest <= 5)
                setWanted(level, wantedRequest);
            wanted = *reinterpret_cast<int*>(level + 0xB8);
            float maxHealth = *reinterpret_cast<uint16_t*>(info + 0x1EC);
            float maxArmour = *reinterpret_cast<uint16_t*>(info + 0x1EE);
            float health = *reinterpret_cast<float*>(ped + 0x280);
            auto& armour = *reinterpret_cast<float*>(ped + 0x150C);
            if (health >= *reinterpret_cast<float*>(ped + 0x1518))
            {
                if (heal && maxHealth > health)
                    setHealth(ped, maxHealth, false, true);
                if (protect && maxArmour > armour)
                {
                    auto& lost = *reinterpret_cast<float*>(ped + 0x1510);
                    lost = (std::max)(0.0f, lost + armour - maxArmour);
                    armour = maxArmour;
                }
                if (repair && entity != ped && (*reinterpret_cast<uint8_t*>(entity + 0xD8) & 7) != 3)
                {
                    setHealth(entity, 1000.0f, false, true);
                    using Fix = void(*)(uintptr_t, bool, bool);
                    (*reinterpret_cast<Fix**>(entity))[0x5F8 / sizeof(void*)](entity, true, false);
                }
            }
            healthPercent = maxHealth > 0 ? std::lround(100 * health / maxHealth) : 0;
            armourPercent = maxArmour > 0 ? std::lround(100 * armour / maxArmour) : 0;
        }
        heal = protect = repair = false;
        wantedRequest = -1;
        playerPosition = *reinterpret_cast<const Vector*>(entity + 0x90);
        if (!destination)
            return;
        alignas(16) Vector target = *destination;
        if (Clock::now() > deadline || !(std::abs(target.x) < 10000 && std::abs(target.y) < 10000 && std::abs(target.z) < 2000))
        {
            destination.reset();
            moveStatus = "Destination unavailable";
            return;
        }
        bool hit{};
        float z = ground(nullptr, &target, &hit, nullptr, nullptr, 4);
        if (!hit || !std::isfinite(z))
            return;
        target.z = (std::max)(target.z, z + (entity == ped ? 1.0f : 1.25f));
        destination.reset();
        moveStatus = nullptr;
        lock.unlock();
        using Teleport = void(*)(uintptr_t, const Vector*, float, bool, bool, bool, bool, bool, bool);
        auto table = *reinterpret_cast<Teleport**>(entity);
        table[0x1F8 / sizeof(void*)](entity, &target, -10.0f, false, true, false, true, false, true);
    }

    void Propagate(uintptr_t viewport, const Frame* source)
    {
        static thread_local auto previousFrame = Clock::now();
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - previousFrame).count();
        previousFrame = now;
        Frame frame = *source;
        Vector up{ 0, 0, 1 };
        if (Camera::Update(overlay.IsOpen() ? 0.0f : dt, frame.position, frame.forward, up, &frame.fov))
        {
            frame.up = up;
            frame.right = frame.forward.Cross(up).Normalized();
            propagate.unsafe_call<void>(viewport, &frame);
        }
        else
            propagate.unsafe_call<void>(viewport, source);
    }

    void InstallCamera()
    {
        setWanted = hook::pattern("83 FA 05 0F 8F ? ? ? ? 48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 50 33 FF 8B DA 48 8B F1 85 D2").get_first<void(uintptr_t, int)>();
        setHealth = hook::pattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 70 0F 29 74 24 60 0F 28 F1 48 8B F1 0F 2F B1 80 02 00 00").get_first<void(uintptr_t, float, bool, bool)>();
        Camera::UseOwnMouse();
        auto player = hook::pattern("48 8B 05 ? ? ? ? 48 8B 48 08 48 85 C9 74 38 8B 81 48 14 00 00 C1 E8 1E 41 22 C6 74 13 48 39 B1 30 15 00 00").get_first<uint8_t>();
        factory = reinterpret_cast<uintptr_t*>(player + 7 + *reinterpret_cast<int32_t*>(player + 3));
        ground = hook::pattern("48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 70 20 55 48 8D A8 F8 F7 FF FF 48 81 EC 00 09 00 00 F3 0F 10 42 08").get_first<float(void*, const Vector*, bool*, void*, void*, int)>();
        propagate = safetyhook::create_inline(hook::pattern("48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 55 48 8D 68 A1 48 81 EC 90 00 00 00 48 8B F9 48 8D 0D").get_first(), Propagate);

        // Only filter the game's private copies, after polling and before mapping.
        static auto keys = safetyhook::create_mid(hook::pattern("B9 14 00 00 00 FF 15 ? ? ? ? 24 01 83 35").get_first(), [](SafetyHookContext& ctx)
        {
            if (Camera::BlocksGameInput() || overlay.BlocksInput())
                memset(reinterpret_cast<void*>(ctx.r15), 0, 256);
        });
        static auto buffered = safetyhook::create_mid(hook::pattern("8B 84 24 50 03 00 00 85 C0 74 54 3B C5 0F 47 C5").get_first(), [](SafetyHookContext& ctx)
        {
            if (Camera::BlocksGameInput() || overlay.BlocksInput())
                *reinterpret_cast<uint32_t*>(ctx.rsp + 0x350) = 0;
        });
        // Use the pad update's intercepted path. It clears controls and still checks connection.
        static auto pad = safetyhook::create_mid(hook::pattern("48 89 5C 24 08 48 89 74 24 18 48 89 7C 24 20 55 41 54 41 57 48 8B EC 48 83 EC 30 8B 41 0C").get_first(), [](SafetyHookContext& ctx)
        {
            if (Camera::BlocksGameInput() || overlay.BlocksInput())
                ctx.rdx = 1;
        });
        static auto raw = safetyhook::create_mid(hook::pattern("44 39 2E 75 58 B8 FF 00 00 00 66 39 46 1E").get_first(), [](SafetyHookContext& ctx)
        {
            if (!Camera::Active() && !overlay.BlocksInput())
                return;
            auto& input = *reinterpret_cast<RAWINPUT*>(ctx.rsi);
            if (input.header.dwType == RIM_TYPEMOUSE)
            {
                auto& mouse = input.data.mouse;
                if (Camera::Active() && !overlay.BlocksInput() && !(mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
                    Camera::AddMouse(mouse.lLastX, mouse.lLastY);
                if (Camera::BlocksGameInput() || overlay.BlocksInput())
                    mouse = {};
            }
            else if (input.header.dwType == RIM_TYPEKEYBOARD && (Camera::BlocksGameInput() || overlay.BlocksInput()))
                input.data.keyboard.Flags |= RI_KEY_BREAK;
        });
        asi_debug::Menu::SetTeleport({
            [](Vector& position)
            {
                std::lock_guard lock(playerMutex);
                position = playerPosition;
                return currentEntity != 0;
            },
            [](const Vector& position)
            {
                std::lock_guard lock(playerMutex);
                destination = position;
                deadline = Clock::now() + std::chrono::seconds(8);
                moveStatus = "Waiting for ground collision";
            }
        });
    }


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
        auto weather = ctx.rbx;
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
        UpdatePlayer();
        int change = requestedMinutes.exchange(-1);
        if (change >= 0 && change < 1440)
            setClock(change / 60, change % 60, 0);

        // Keep the partial minute intact, just as the game's paused clock does.
        if (stopClock)
            *lastMinute = static_cast<uint32_t>(ctx.rbx) - *elapsed;
        clockMinutes = *hour * 60 + *minute;
    }

    std::atomic<float> gameSpeed{ 1.0f };

    void InstallSpeed()
    {
        // Scale the timer's combined value without replacing any of its inputs.
        static auto speedHook = safetyhook::create_mid(hook::pattern("F3 0F 11 35 ? ? ? ? E8 ? ? ? ? 48 8B 0D ? ? ? ? 45 0F 57 C0 48 2B C1 F3 4C 0F 2A C0").get_first(), [](SafetyHookContext& ctx)
        {
            ctx.xmm6.f32[0] *= gameSpeed.load();
        });
    }

    void InstallClock()
    {
        auto setter = hook::pattern("8B 05 ? ? ? ? 66 41 0F 6E C8 0F 57 C0 89 0D ? ? ? ? 89 15 ? ? ? ? 44 89 05 ? ? ? ? F3 48 0F 2A C0").get_first<uint8_t>();
        auto update = hook::pattern("8B 0D ? ? ? ? 3B CB 0F 47 CB 89 0D ? ? ? ? EB 23 03 CF 45 33 C9 33 D2").get_first<uint8_t>();
        auto target = [](uint8_t* displacement)
        {
            return displacement + 4 + *reinterpret_cast<int32_t*>(displacement);
        };
        setClock = reinterpret_cast<void(*)(int, int, int)>(setter);
        hour = reinterpret_cast<const int*>(target(setter + 16));
        minute = reinterpret_cast<const int*>(target(setter + 22));
        elapsed = reinterpret_cast<const uint32_t*>(target(setter + 67));
        lastMinute = reinterpret_cast<uint32_t*>(target(update + 2));
        static auto clockHook = safetyhook::create_mid(update, UpdateClock);
    }

    void InstallWeather()
    {
        forceWeather = hook::pattern("48 89 5C 24 08 57 48 83 EC 20 45 8A C8 45 33 C0 8B DA 48 8B F9 E8 ? ? ? ? 8B 8F AC 1A 00 00").get_first<void(uintptr_t, int, bool)>();
        clearWeather = hook::pattern("40 53 48 83 EC 20 83 B9 B0 1B 00 00 00 48 8B D9 7C 7E").get_first<void(uintptr_t)>();
        static auto update = safetyhook::create_mid(hook::pattern("8B 83 B0 1B 00 00 85 C0 78 0C 89 83 B0 1A 00 00 89 83 AC 1A 00 00").get_first(), UpdateWeather);
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
    {
        auto proc = reinterpret_cast<WNDPROC>(GetPropW(hwnd, previous));
        LRESULT result{};
        if (hwnd == window)
        {
            // The camera also gets the key releases the menu uses, otherwise a held key stays pressed
            bool release = msg == WM_KEYUP || msg == WM_SYSKEYUP || msg == WM_KILLFOCUS;
            bool consumed = overlay.Message(hwnd, msg, w, l, result);
            if (release || (!consumed && !overlay.IsOpen() && msg != WM_INPUT))
            {
                if (Camera::Message(msg, w, l) && !consumed)
                    return 0;
            }
            if (consumed)
                return result;
        }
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
        asi_overlay::shaders::Attach11(chain, true);
        asi_overlay::shaders::OverlayPass pass;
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
        wchar_t name[64]{};
        if (!GetClassNameW(hwnd, name, static_cast<int>(std::size(name))) || wcscmp(name, L"grcWindow") != 0)
            return;
        DWORD pid{};
        GetWindowThreadProcessId(hwnd, &pid);
        if (!hwnd || pid != GetCurrentProcessId() || GetAncestor(hwnd, GA_ROOT) != hwnd)
            return;
        ID3D11Device* renderer{};
        if (FAILED(device->QueryInterface(IID_PPV_ARGS(&renderer))))
            return;
        asi_overlay::shaders::Attach11(renderer);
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
        Camera::window = hwnd;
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
    InstallCamera();
    InstallSpeed();
    InstallClock();
    InstallWeather();
    asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
    {
        asi_debug::DrawMenu(ui);
        {
            std::lock_guard lock(playerMutex);
            if (currentPed && ui.Section("Player"))
            {
                if (ui.Button("Restore health", nullptr, (std::to_string(healthPercent) + "%").c_str()))
                    heal = true;
                if (ui.Button("Restore armour", nullptr, (std::to_string(armourPercent) + "%").c_str()))
                    protect = true;
                static const std::vector<std::string> stars{ "Clear", "One star", "Two stars", "Three stars", "Four stars", "Five stars" };
                int choice = wanted;
                if (ui.Combo("Wanted level", choice, stars, nullptr, "Other"))
                    wantedRequest = choice;
                if (currentEntity && currentEntity != currentPed && ui.Button("Repair vehicle", nullptr, "Repair"))
                    repair = true;
            }
            if (moveStatus)
                ui.Value("Teleport", moveStatus);
        }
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
            ui.Value("Renderer", "Direct3D 11");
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


#pragma once

#include <optional>
#include <unordered_set>
#include <overlay/OverlayD3D11.hpp>
#include <overlay/OverlayD3D12.hpp>
#include <overlay/DebugPage.hpp>
#include <overlay/shaders/Device11.hpp>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

namespace DefinitiveOverlay
{
    using namespace asi_debug;
    using namespace asi_overlay;

    inline D3D11Overlay dx11;
    inline D3D12Overlay dx12;
    inline SafetyHookInline legacy, modern, present, deviceHook, padHook;
    inline SafetyHookMid viewHook;
    inline std::atomic<IDXGISwapChain*> mainChain;
    inline std::atomic<bool> use12, menuOpen;
    inline std::mutex cameraMutex;
    inline std::atomic<HWND> window;

    inline HRESULT WINAPI Present(IDXGISwapChain* chain, UINT interval, UINT flags)
    {
        if (chain == mainChain && !(flags & DXGI_PRESENT_TEST))
        {
            HMODULE module = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&Present), &module);
            if (use12)
            {
                dx12.Present(chain, module);
                menuOpen = dx12.BlocksInput();
            }
            else
            {
                shaders::Attach11(chain, true);
                shaders::OverlayPass pass;
                dx11.Present(chain, module);
                menuOpen = dx11.BlocksInput();
            }
        }
        return present.unsafe_stdcall<HRESULT>(chain, interval, flags);
    }

    inline void Attach(IUnknown* device, IDXGISwapChain* chain)
    {
        DXGI_SWAP_CHAIN_DESC desc{};
        if (FAILED(chain->GetDesc(&desc)) || !desc.OutputWindow)
            return;
        wchar_t name[128]{};
        GetClassNameW(desc.OutputWindow, name, 128);
        if (wcscmp(name, L"UnrealWindow") != 0)
            return;
        window = desc.OutputWindow;
        use12 = dx12.SetQueue(device);
        if (!use12)
            shaders::Attach11(chain);
        static std::once_flag once;
        std::call_once(once, [chain]()
        {
            present = safetyhook::create_inline((*reinterpret_cast<void***>(chain))[8], Present);
        });
        mainChain = chain;
    }

    inline HRESULT WINAPI CreateChain(IDXGIFactory* self, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** chain)
    {
        auto hr = legacy.unsafe_stdcall<HRESULT>(self, device, desc, chain);
        if (SUCCEEDED(hr))
            Attach(device, *chain);
        return hr;
    }

    inline HRESULT WINAPI CreateWindowChain(IDXGIFactory2* self, IUnknown* device, HWND hwnd, const DXGI_SWAP_CHAIN_DESC1* desc,
        const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* full, IDXGIOutput* output, IDXGISwapChain1** chain)
    {
        auto hr = modern.unsafe_stdcall<HRESULT>(self, device, hwnd, desc, full, output, chain);
        if (SUCCEEDED(hr))
            Attach(device, *chain);
        return hr;
    }

    inline HRESULT WINAPI CreateDevice(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software, UINT flags,
        const D3D_FEATURE_LEVEL* levels, UINT count, UINT version, ID3D11Device** device,
        D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
    {
        auto hr = deviceHook.unsafe_stdcall<HRESULT>(adapter, type, software, flags, levels, count, version, device, level, context);
        if (SUCCEEDED(hr) && device && *device)
            shaders::Attach11(*device);
        return hr;
    }

    inline bool Message(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
    {
        if (hwnd != window)
            return false;
        LRESULT result{};
        auto& overlay = use12 ? static_cast<Overlay&>(dx12) : static_cast<Overlay&>(dx11);
        if (overlay.Message(hwnd, msg, w, l, result))
            return true;
        std::lock_guard lock(cameraMutex);
        const auto handled = FreeCamera::Message(msg, w, l);
        return handled && !((msg == WM_KEYDOWN || msg == WM_KEYUP) && w == VK_ESCAPE);
    }

    inline void FilterPad(uint8_t* pad, size_t stateBytes)
    {
        std::lock_guard lock(cameraMutex);
        // Direct device queries check DisablePlayerControls before reading either stick.
        static std::unordered_set<uint8_t*> gated;
        constexpr uint16_t cameraFlag = 0x8000;
        auto& controls = *reinterpret_cast<uint16_t*>(pad + 48);
        if (menuOpen || FreeCamera::BlocksGameInput())
        {
            if (!controls)
            {
                gated.insert(pad);
                controls = cameraFlag;
            }
            std::memset(pad + 56, 0, stateBytes);
        }
        else if (gated.erase(pad))
            controls &= ~cameraFlag;
    }

    struct Matrix
    {
        Vector right;
        uint32_t flags;
        Vector forward;
        uint32_t pad1;
        Vector up;
        uint32_t pad2;
        Vector position;
    };

    inline void Camera(Matrix& matrix)
    {
        using Clock = std::chrono::steady_clock;
        static auto last = Clock::now();
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        std::lock_guard lock(cameraMutex);
        FreeCamera::window = window;
        // The Unreal conversion reflects Y. Keep the handedness of the incoming basis.
        const bool reflected = matrix.forward.Cross(matrix.up).Dot(matrix.right) < 0;
        Vector up{ 0, 0, 1 };
        if (FreeCamera::Update(dt, matrix.position, matrix.forward, up))
        {
            matrix.up = up;
            matrix.right = (reflected ? up.Cross(matrix.forward) : matrix.forward.Cross(up)).Normalized();
        }
    }

    inline uint8_t* Find(const char* signature, int offset = 0)
    {
        return hook::pattern(signature).get_first<uint8_t>(offset);
    }

    template<typename T>
    T* Relative(uint8_t* displacement)
    {
        return reinterpret_cast<T*>(injector::ReadRelativeOffset(displacement).as_int());
    }

    inline std::atomic<float> timeOfDay, speed{ 1 }, setTime{ -1 }, setSpeed{ -1 };
    inline std::atomic<int> weather{ -1 }, setWeather{ -1 }, action{ -1 };
    inline std::atomic<bool> ready, frozen;
    inline std::vector<std::pair<const char*, std::function<void()>>> actions;

    struct TeleportState
    {
        std::mutex mutex;
        Vector position;
        std::optional<Vector> destination;
        bool available = false;
    };

    inline TeleportState travel;

    inline const char* Verb(std::string_view label)
    {
        if (label.starts_with("Spawn"))
            return "Spawn";
        if (label.starts_with("Clear"))
            return "Clear";
        if (label.starts_with("Restore"))
            return "Fill";
        if (label.starts_with("Add"))
            return "Add";
        if (label.find("eapon") != std::string_view::npos)
            return "Give";
        return "Apply";
    }

    // Resolve the current entity on the game thread, including after a vehicle change.
    template<bool SanAndreas>
    void Travel(uint8_t* ped, bool seated, int vehicleOffset)
    {
        auto entity = seated ? *reinterpret_cast<uint8_t**>(ped + vehicleOffset) : ped;
        std::optional<Vector> destination;
        {
            std::lock_guard lock(travel.mutex);
            travel.available = false;
            destination = std::exchange(travel.destination, std::nullopt);
        }
        if (!entity)
            return;

        if (destination)
        {
            auto table = *reinterpret_cast<void***>(entity);
            if constexpr (SanAndreas)
                reinterpret_cast<void(*)(void*, Vector, bool)>(table[14])(entity, *destination, false);
            else
                reinterpret_cast<void(*)(void*, Vector)>(table[11])(entity, *destination);
        }

        auto position = entity + 56;
        if constexpr (SanAndreas)
        {
            auto matrix = *reinterpret_cast<uint8_t**>(entity + 24);
            position = matrix ? matrix + 48 : entity + 8;
        }
        std::lock_guard lock(travel.mutex);
        std::memcpy(&travel.position, position, sizeof(Vector));
        travel.available = true;
    }

    inline void Process(uint8_t* hours, uint8_t* minutes, float* scale, int16_t* current, void(*force)(int16_t), bool playing)
    {
        ready = playing;
        int choice = action.exchange(-1);
        auto t = setTime.exchange(-1);
        auto w = setWeather.exchange(-1);
        auto rate = setSpeed.exchange(-1);
        if (!playing)
            return;
        if (t >= 0 || frozen)
        {
            int value = int(std::round((t >= 0 ? t : timeOfDay.load()) * 60)) % 1440;
            *hours = uint8_t(value / 60);
            *minutes = uint8_t(value % 60);
        }
        if (w >= 0)
            force(int16_t(w));
        if (rate >= 0)
            *scale = rate;
        if (choice >= 0)
            actions[choice].second();
        timeOfDay = *hours + *minutes / 60.0f;
        weather = *current;
        speed = *scale;
    }

    inline void Init(std::vector<std::string> names)
    {
        FreeCamera::UseOwnMouse();
        Menu::SetTeleport({
            [](Vector& position)
            {
                std::lock_guard lock(travel.mutex);
                position = travel.position;
                return travel.available;
            },
            [](const Vector& destination)
            {
                std::lock_guard lock(travel.mutex);
                if (travel.available)
                    travel.destination = destination;
            }
        });
        WFP::onGameInitEvent() += []()
        {
            std::lock_guard lock(travel.mutex);
            travel.available = false;
            travel.destination.reset();
        };
        Menu::SetTime({ [] { return timeOfDay.load(); }, [](float v) { setTime = v; },
            [] { return frozen.load(); }, [](bool v) { frozen = v; } });
        Menu::SetWeather({ std::move(names), [] { return weather.load(); }, [](int v) { setWeather = v; } });
        Menu::SetSpeed({ [] { return speed.load(); }, [](float v) { setSpeed = v; }, 0.25f });
        Overlay::AddPage("Debug", "Debug menu", [](OverlayUI& ui)
        {
            std::lock_guard lock(cameraMutex);
            DrawMenu(ui);
            if (ui.Section("Player"))
            {
                if (!ready)
                    ui.Value("Player", "Unavailable");
                else
                    for (int i = 0; i < int(actions.size()); ++i)
                        if (ui.Button(actions[i].first, nullptr, Verb(actions[i].first)))
                            action = i;
            }
        }, -100);
        IDXGIFactory2* factory = nullptr;
        if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
        {
            auto table = *reinterpret_cast<void***>(factory);
            legacy = safetyhook::create_inline(table[10], CreateChain);
            modern = safetyhook::create_inline(table[15], CreateWindowChain);
            factory->Release();
        }
        deviceHook = safetyhook::create_inline(&D3D11CreateDevice, CreateDevice);
        WFP::onShutdownEvent() += []()
        {
            dx11.ShutdownRenderer();
            dx12.ShutdownRenderer();
        };
    }
}

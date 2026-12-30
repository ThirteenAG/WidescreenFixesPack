module;

#include "stdafx.h"
#include <set>
#include "FixSettings.hpp"
#include "Shared/FrameLimit.hpp"
#include <d3d11.h>
#include <dxgi.h>
#pragma comment(lib, "dxgi.lib")

export module Display;

import Engine;
import Filtering;
#ifdef ASI_OVERLAY
import DeveloperOverlay;
#endif

// Loading screens: the game loads a little on each frame while a loading screen is up, so a loading screen takes about as many frames
// whatever the frame rate: capped at 30 FPS (by vertical sync or a frame limiter) it lasts two to three times longer
// than uncapped. While a loading screen is up, the frames don't wait for the cap: one frame in each 1/30 s is shown,
// without waiting for the screen's refresh, and the frames between are made without being shown. Vertical sync and
// frame limiters wait when a frame is shown, so they hold back only the frames that are shown.
//
// The loading logo is a single image. A stencil mask reveals it a stroke at a time. Early in a load the renderer
// misses the masks made of positions alone, though it draws the final rectangle with texture coordinates. Give
// the moving masks the same vertex format as the rectangle. The stencil only needs the positions.
//
// A new resolution in fullscreen: the game makes a new fullscreen swap chain for its window while the old one is still
// fullscreen, and releases the old one afterwards. DXGI may crash making the new one: two swap chains are then
// fullscreen on the same window. The old one is put in a window first.

namespace LoadingScreen
{
    // The application, its loading screen, and what the screen tells: whether it is up
    constexpr ptrdiff_t pScreen = 8;
    constexpr size_t IsShownIndex = 8;

    std::atomic<bool> ready = false;
    uint8_t** ppApplication = nullptr;

    bool IsShown()
    {
        if (!ready)
            return false;
        auto application = *ppApplication;
        auto screen = application ? *reinterpret_cast<void**>(application + pScreen) : nullptr;
        return screen && (*reinterpret_cast<bool (***)(void*)>(screen))[IsShownIndex](screen);
    }
}

namespace LoadingMask
{
    constexpr ptrdiff_t bLoadingScreen = 336;
    constexpr ptrdiff_t MaskMode = 24;
    constexpr uint32_t WriteMask = 1;
    constexpr uint32_t PositionOnly = 0;
    constexpr uint32_t Textured = 1;

    struct Position
    {
        float x, y;
    };

    struct Vertex
    {
        Position position;
        float u, v;
    };

    // A cached Fire shape points to a reference-counted buffer of vertices.
    struct Buffer
    {
        void* table;
        int32_t references;
        uint8_t* data;
        size_t size;
    };

    struct Shape
    {
        void* table;
        int32_t references;
        Buffer* buffer;
    };

    using DrawShapeFn = int32_t* (*)(uint8_t*, int32_t*, Shape*, uint32_t, uint32_t, uint32_t);
    using DrawVerticesFn = int32_t* (*)(uint8_t*, int32_t*, const Vertex*, uint32_t, uint32_t);
    DrawShapeFn DrawShape = nullptr;
    DrawVerticesFn DrawVertices = nullptr;

    int32_t* OnDrawShape(uint8_t* renderer, int32_t* result, Shape* shape, uint32_t offset, uint32_t count, uint32_t format)
    {
        if (renderer[bLoadingScreen] && format == PositionOnly && *reinterpret_cast<uint32_t*>(renderer + MaskMode) == WriteMask)
        {
            auto buffer = shape->buffer;
            if (buffer && buffer->data && offset + count * sizeof(Position) <= buffer->size)
            {
                auto positions = reinterpret_cast<const Position*>(buffer->data + offset);
                // The immediate draw copies the vertices into the game's own command buffer.
                thread_local std::vector<Vertex> vertices;
                vertices.resize(count);
                for (uint32_t i = 0; i < count; ++i)
                    vertices[i] = { positions[i], 0.0f, 0.0f };
                return DrawVertices(renderer, result, vertices.data(), count, Textured);
            }
        }
        return DrawShape(renderer, result, shape, offset, count, format);
    }

    void Hook()
    {
        // The Fire renderer created for the loading screen. Several renderers share the draw functions.
        auto renderer = Engine::Pattern("4C 8D 1D ? ? ? ? 48 8D 54 24 40 48 8D 0D ? ? ? ? 45 33 C9 41 B0 01 4C 89 1F 48 C7 87 F8 02 00 00");
        auto table = injector::ReadRelativeOffset(renderer.get_first(3), 4, true).get<void*>();
        DrawShape = reinterpret_cast<DrawShapeFn>(table[6]);
        DrawVertices = reinterpret_cast<DrawVerticesFn>(table[7]);
        injector::WriteMemory(&table[6], reinterpret_cast<void*>(OnDrawShape), true);
    }
}

namespace SwapChain
{
    // IUnknown::Release, IDXGISwapChain::Present
    constexpr size_t ReleaseIndex = 2;
    constexpr size_t PresentIndex = 8;
    // The time between the frames shown while a loading screen is up
    constexpr double ShownEvery = 1.0 / 30.0;

    using ReleaseFn = ULONG(__stdcall*)(IDXGISwapChain* swapChain);
    using PresentFn = HRESULT(__stdcall*)(IDXGISwapChain* swapChain, UINT syncInterval, UINT flags);
    ReleaseFn Release = nullptr;
    PresentFn Present = nullptr;
    void** pHookedTable = nullptr;

    // The game's swap chain while it lives
    std::atomic<IDXGISwapChain*> pGameSwapChain = nullptr;

    // Overlays that hook Release count the references with another AddRef and Release, so this function can run again
    // inside the call: no lock may be held over it
    ULONG __stdcall OnRelease(IDXGISwapChain* swapChain)
    {
        auto count = Release(swapChain);
        if (count == 0)
            pGameSwapChain.compare_exchange_strong(swapChain, nullptr);
        return count;
    }

    double fShownAt = 0.0;
    std::atomic<int> nLimit = 0;
    uint8_t** ppTimer = nullptr;
    uint8_t** ppMovie = nullptr;
    std::atomic<bool> inCinema = false;
    std::mutex cinemaMutex;
    std::set<void*> cameras;

    void SetCamera(void* state, bool active)
    {
        std::lock_guard lock(cinemaMutex);
        if (active)
            cameras.insert(state);
        else
            cameras.erase(state);
        inCinema.store(!cameras.empty(), std::memory_order_relaxed);
    }

    void* (*DestroyCinema)(void*, unsigned int) = nullptr;

    void* OnDestroyCinema(void* state, unsigned int flags)
    {
        SetCamera(state, false);
        return DestroyCinema(state, flags);
    }

    void (*StartCinema)(void*) = nullptr;
    void (*StopCinema)(void*) = nullptr;

    void OnStartCinema(void* state)
    {
        SetCamera(state, true);
        StartCinema(state);
    }

    void OnStopCinema(void* state)
    {
        StopCinema(state);
        SetCamera(state, false);
    }

    void HookCinema()
    {
        // Another class shares the start and stop methods. The destructor identifies the table of this one.
        constexpr size_t DestroyIndex = 0;
        constexpr size_t StartIndex = 40;
        constexpr size_t StopIndex = 48;
        auto constructor = Engine::Pattern("48 8D 05 ? ? ? ? 66 C7 83 90 00 00 00 00 00 48 89 03 48 8D 05 ? ? ? ? 48 89 43 08 48 8B C3 48 83 C4 20 5B C3").get_first<uint8_t>();
        auto table = reinterpret_cast<void**>(constructor + 7 + *reinterpret_cast<int32_t*>(constructor + 3));
        Engine::Virtual cinema[] =
        {
            { table[DestroyIndex], DestroyIndex, reinterpret_cast<void*>(OnDestroyCinema), reinterpret_cast<void**>(&DestroyCinema) },
            { table[StartIndex], StartIndex, reinterpret_cast<void*>(OnStartCinema), reinterpret_cast<void**>(&StartCinema) },
            { table[StopIndex], StopIndex, reinterpret_cast<void*>(OnStopCinema), reinterpret_cast<void**>(&StopCinema) },
        };
        Engine::ReplaceVirtuals(cinema);

        // Full-screen video has a separate player.
        auto movie = Engine::Pattern("48 8B 3D ? ? ? ? 48 8B CF E8 ? ? ? ? 84 C0 74 08 48 8B CF E8 ? ? ? ? 48 8B 7C 24 30").get_first<uint8_t>();
        ppMovie = reinterpret_cast<uint8_t**>(movie + 7 + *reinterpret_cast<int32_t*>(movie + 3));
    }

    void Pace()
    {
        const auto limit = nLimit.load(std::memory_order_acquire);
        if (!limit)
            return;

        constexpr ptrdiff_t bFixedStep = 0x81;
        constexpr ptrdiff_t nEngineLimit = 0x88;
        constexpr ptrdiff_t bBackground = 0x10A;
        constexpr ptrdiff_t bPlaying = 0x10B;
        static FrameLimit::Pacer pacer;
        const auto timer = *ppTimer;
        const auto movie = *ppMovie;
        if (!timer || timer[bFixedStep] || *reinterpret_cast<int*>(timer + nEngineLimit) ||
            inCinema.load(std::memory_order_relaxed) || (movie && movie[bPlaying] && !movie[bBackground]))
            pacer.Reset();
        else
            pacer.Wait(limit);
    }

    double Now()
    {
        static const double frequency = []()
        {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            return double(f.QuadPart);
        }();
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return double(counter.QuadPart) / frequency;
    }

    // The game's immediate context: a frame not shown still sends its work to the GPU, as Present would
    ID3D11DeviceContext* pContext = nullptr;

    HRESULT __stdcall OnPresent(IDXGISwapChain* swapChain, UINT syncInterval, UINT flags)
    {
        WFP::onGameProcessEvent().executeAll();
        if (!(flags & DXGI_PRESENT_TEST) && LoadingScreen::IsShown())
        {
            auto now = Now();
            if (now - fShownAt < ShownEvery)
            {
                if (!pContext)
                {
                    ID3D11Device* device = nullptr;
                    if (FAILED(swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&device))))
                        return Present(swapChain, syncInterval, flags);
                    device->GetImmediateContext(&pContext);
                    device->Release();
                }
                pContext->Flush();
                return S_OK;
            }
            fShownAt = now;
            syncInterval = 0;
        }
        else if (!(flags & DXGI_PRESENT_TEST) && swapChain == pGameSwapChain)
            Pace();
#ifdef ASI_OVERLAY
        if (!(flags & DXGI_PRESENT_TEST) && swapChain == pGameSwapChain)
            DeveloperOverlay::Present(swapChain);
#endif
        return Present(swapChain, syncInterval, flags);
    }

    // The swap chains of DXGI share their table of functions: one change covers the game's swap chain and any made
    // again later
    void Hook(IDXGISwapChain* swapChain)
    {
        auto table = *reinterpret_cast<void***>(swapChain);
        if (table == pHookedTable)
            return;
        pHookedTable = table;
        Release = reinterpret_cast<ReleaseFn>(table[ReleaseIndex]);
        Present = reinterpret_cast<PresentFn>(table[PresentIndex]);
        injector::WriteMemory(&table[ReleaseIndex], reinterpret_cast<void*>(OnRelease), true);
        injector::WriteMemory(&table[PresentIndex], reinterpret_cast<void*>(OnPresent), true);
    }
}

// The game makes its swap chain with IDXGIFactory::CreateSwapChain
namespace Factory
{
    constexpr size_t CreateSwapChainIndex = 10;

    using CreateSwapChainFn = HRESULT(__stdcall*)(IDXGIFactory* factory, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** swapChain);
    CreateSwapChainFn CreateSwapChain = nullptr;

    // The swap chain is created on the render thread. Install the subclass on the window thread.
    UINT WindowMessage()
    {
        static const UINT message = RegisterWindowMessageW(L"WatchDogs.FusionFix.Window");
        return message;
    }

    std::atomic<HHOOK> pending = nullptr;

    LRESULT CALLBACK WindowThread(int code, WPARAM remove, LPARAM data)
    {
        if (code == HC_ACTION && remove == PM_REMOVE)
        {
            const auto& message = *reinterpret_cast<MSG*>(data);
            if (message.message == WindowMessage())
            {
                auto hook = reinterpret_cast<HHOOK>(message.lParam);
                if (hook && pending.compare_exchange_strong(hook, nullptr))
                {
                    UnhookWindowsHookEx(hook);
                    WindowStyle::Follow(message.hwnd, message.wParam != 0);
                }
            }
        }
        return CallNextHookEx(nullptr, code, remove, data);
    }

    void FollowWindow(const DXGI_SWAP_CHAIN_DESC& desc)
    {
        const auto thread = GetWindowThreadProcessId(desc.OutputWindow, nullptr);
        if (!thread || !WindowMessage())
            return;
        if (auto hook = pending.exchange(nullptr))
            UnhookWindowsHookEx(hook);
        if (thread == GetCurrentThreadId())
            WindowStyle::Follow(desc.OutputWindow, !desc.Windowed);
        else
        {
            auto hook = SetWindowsHookExW(WH_GETMESSAGE, WindowThread, nullptr, thread);
            pending = hook;
            if (hook && !PostMessageW(desc.OutputWindow, WindowMessage(), !desc.Windowed, reinterpret_cast<LPARAM>(hook)))
            {
                pending = nullptr;
                UnhookWindowsHookEx(hook);
            }
        }
    }

    // Puts the old swap chain in a window when the new one is to be fullscreen
    void LeaveFullscreen(const DXGI_SWAP_CHAIN_DESC* desc)
    {
        if (!desc || desc->Windowed)
            return;
        auto old = SwapChain::pGameSwapChain.load();
        BOOL fullscreen = FALSE;
        if (old && SUCCEEDED(old->GetFullscreenState(&fullscreen, nullptr)) && fullscreen)
            old->SetFullscreenState(FALSE, nullptr);
    }

    HRESULT __stdcall OnCreateSwapChain(IDXGIFactory* factory, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** swapChain)
    {
        LeaveFullscreen(desc);
        auto result = CreateSwapChain(factory, device, desc, swapChain);
        if (SUCCEEDED(result))
        {
            FollowWindow(*desc);
            Filtering::Attach(device);
#ifdef ASI_OVERLAY
            DeveloperOverlay::Attach(*swapChain);
#endif
            SwapChain::Hook(*swapChain);
            SwapChain::pGameSwapChain = *swapChain;
        }
        return result;
    }
}

class Display
{
public:
    Display()
    {
        // The game makes its swap chain well after the start, once its own start-up has run
        auto hookFactory = []()
        {
            // A factory made here leads to the table of functions of the game's factory. The engine's own memory isn't
            // changed: each change of its protection holds up the start.
            IDXGIFactory1* factory = nullptr;
            if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))))
                throw std::runtime_error("Display: no DXGI factory");
            auto table = *reinterpret_cast<void***>(factory);
            Factory::CreateSwapChain = reinterpret_cast<Factory::CreateSwapChainFn>(table[Factory::CreateSwapChainIndex]);
            injector::WriteMemory(&table[Factory::CreateSwapChainIndex], reinterpret_cast<void*>(Factory::OnCreateSwapChain), true);
            factory->Release();
        };
        // The game can create its only swap chain while the engine hooks are still being installed.
        WFP::onInitEvent() += hookFactory;
        WFP::onInitEventAsync() += []()
        {
            // CDriverLegalPrepareLoadingScreenOperation::Update asks the application whether its loading screen is up
            auto pattern = Engine::Pattern("40 53 48 83 EC 20 48 8B D9 E8 ? ? ? ? 48 8B 48 08 48 8B 01 FF 50 40 84 C0 0F 84 ? ? ? ? F3 0F 10 4B 68 0F 2F 0D");
            // The application's getter: mov rax, [rip + application]
            auto getter = reinterpret_cast<uint8_t*>(injector::GetBranchDestination(pattern.get_first(9)).as_int());
            LoadingScreen::ppApplication = reinterpret_cast<uint8_t**>(getter + 7 + *reinterpret_cast<int32_t*>(getter + 3));
            LoadingMask::Hook();

            SwapChain::HookCinema();
            auto timer = Engine::Pattern("48 8B 0D ? ? ? ? E8 ? ? ? ? 48 8B CB E8 ? ? ? ? 80 BF 6D 01 00 00 00").get_first<uint8_t>();
            SwapChain::ppTimer = reinterpret_cast<uint8_t**>(timer + 7 + *reinterpret_cast<int32_t*>(timer + 3));
            auto updateLimit = []()
            {
                SwapChain::nLimit = FixSettings().Int("MAIN.FPSLimit");
            };
            FixSettings().OnChange("MAIN.FPSLimit", updateLimit);
            updateLimit();

            LoadingScreen::ready = true;
#ifdef ASI_OVERLAY
            DeveloperOverlay::Init();
#endif
        };
    }
} Display;

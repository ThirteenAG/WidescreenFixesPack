#include "stdafx.h"
#ifdef ASI_OVERLAY
#include <Xinput.h>
#include <commctrl.h>
#include <overlay/OverlayD3D12.hpp>
#include <overlay/DebugPage.hpp>
#include "Overlay.hpp"
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "comctl32.lib")

namespace RdrDebug
{
    using Flight = asi_debug::FreeCamera;
    using Vec = asi_debug::Vector;
    asi_overlay::D3D12Overlay overlay;
    HMODULE host{};
    std::atomic<HWND> window{};
    std::recursive_mutex renderMutex;
    IDXGISwapChain* selected{};
    IUnknown* selectedQueue{};
    SafetyHookInline create, createHwnd, present, resize;
    bool Blocked() { return Flight::BlocksGameInput() || overlay.BlocksInput(); }

    struct Row
    {
        Vec xyz;
        float w;
    };
    static_assert(sizeof(Row) == 16);
    using SetMatrix = void* (*)(void*, Row*);
    using SetProjection = void* (*)(void*);
    SetMatrix setMatrix{};
    SetProjection setProjection{};
    SafetyHookMid viewHook, keyboardHook, padHook;

    void UpdateView(SafetyHookContext& ctx)
    {
        // Both copies belong to the renderer. The camera controller keeps its own pose.
        auto viewport = reinterpret_cast<uint8_t*>(ctx.rbx);
        if (!window || !viewport[0x370])
        {
            Flight::Set(false);
            return;
        }
        auto rows = reinterpret_cast<Row*>(ctx.rdi);
        auto& degrees = *reinterpret_cast<float*>(viewport + 0x338);
        Vec eye = rows[3].xyz;
        Vec forward = rows[2].xyz * -1.0f;
        Vec up{ 0, 1, 0 };
        float fov = degrees;
        using Clock = std::chrono::steady_clock;
        static thread_local auto previous = Clock::now();
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;
        if (!Flight::Update(overlay.IsOpen() ? 0.0f : dt, eye, forward, up, &fov)) return;
        rows[0].xyz = forward.Cross(up).Normalized();
        rows[1].xyz = up;
        rows[2].xyz = forward * -1.0f;
        rows[3].xyz = eye;
        setMatrix(viewport, rows);
        if (fov != degrees)
        {
            degrees = fov;
            setProjection(viewport);
        }
    }

    void InstallView()
    {
        auto matrix = hook::pattern("48 8B CF E8 ? ? ? ? 81 A3 C0 05 00 00 FF F0 FF FF 8B 83 C0 05 00 00").get_first<uint8_t>(3);
        auto projection = hook::pattern("89 87 38 03 00 00 C6 87 70 03 00 00 01 E8 ? ? ? ? 81 A3 C0 05 00 00 F0 EF FF FF").get_first<uint8_t>(13);
        setMatrix = reinterpret_cast<SetMatrix>(matrix + 5 + *reinterpret_cast<int32_t*>(matrix + 1));
        setProjection = reinterpret_cast<SetProjection>(projection + 5 + *reinterpret_cast<int32_t*>(projection + 1));
        auto view = hook::pattern("8B 42 38 48 8B D3 89 47 38 E8 ? ? ? ? 49 8D 8D E0 01 00 00 4C 8B C7 48 8B D3 E8 ? ? ? ? 48 85 DB");
        viewHook = safetyhook::create_mid(view.get_first(9), UpdateView);
        // Filter the state after the game has polled all input providers.
        auto read = hook::pattern("8B 8F 38 03 00 00 48 8D 54 24 20 8B D8 E8 ? ? ? ? 85 DB 48 8B 5C 24 60");
        padHook = safetyhook::create_mid(read.get_first(18), [](SafetyHookContext& ctx)
        {
            if (Blocked() && !ctx.rax)
                reinterpret_cast<XINPUT_STATE*>(ctx.rsp + 0x20)->Gamepad = {};
        });
        auto keyboard = hook::pattern("48 8B 01 4C 8D 43 08 BA 00 01 00 00 FF 50 48 85 C0 79 34 48 8B 8B 20 08 00 00");
        keyboardHook = safetyhook::create_mid(keyboard.get_first(15), [](SafetyHookContext& ctx)
        {
            if (Blocked()) memset(reinterpret_cast<void*>(ctx.rbx + 8), 0, 256);
        });
    }


    void Mouse(float& x, float& y, float& wheel, bool* buttons)
    {
        if (Flight::Active() && !overlay.IsOpen()) Flight::AddMouse(int(x), int(y));
        if (Blocked())
        {
            x = y = wheel = 0;
            std::fill_n(buttons, 5, false);
        }
    }

    LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR)
    {
        if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hwnd, Proc, id);
            if (window == hwnd)
            {
                window = nullptr;
                Flight::Set(false);
            }
        }
        if (hwnd == window && msg != WM_INPUT)
        {
            LRESULT result{};
            bool consumed = Flight::Message(msg, wp, lp);
            if (overlay.Message(hwnd, msg, wp, lp, result)) return result;
            if (consumed) return 0;
        }
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    // Install the subclass on the window's thread.
    LRESULT CALLBACK Attach(int code, WPARAM wp, LPARAM lp)
    {
        if (code >= 0)
        {
            auto hwnd = reinterpret_cast<CWPSTRUCT*>(lp)->hwnd;
            if (hwnd == window) SetWindowSubclass(hwnd, Proc, 1, 0);
        }
        return CallNextHookEx(nullptr, code, wp, lp);
    }

    HRESULT WINAPI Present(IDXGISwapChain* chain, UINT sync, UINT flags)
    {
        if (!(flags & DXGI_PRESENT_TEST))
        {
            std::lock_guard lock(renderMutex);
            if (chain == selected)
                overlay.Present(chain, host);
        }
        return present.call<HRESULT>(chain, sync, flags);
    }

    HRESULT WINAPI Resize(IDXGISwapChain* chain, UINT count, UINT w, UINT h, DXGI_FORMAT format, UINT flags)
    {
        {
            std::lock_guard lock(renderMutex);
            if (chain == selected && selectedQueue)
            {
                overlay.ShutdownRenderer();
                overlay.SetQueue(selectedQueue);
            }
        }
        return resize.call<HRESULT>(chain, count, w, h, format, flags);
    }

    void Track(IUnknown* device, IDXGISwapChain* chain, HWND hwnd)
    {
        DWORD pid{};
        DWORD thread = GetWindowThreadProcessId(hwnd, &pid);
        if (!thread || pid != GetCurrentProcessId() || GetWindow(hwnd, GW_OWNER)) return;
        {
            std::lock_guard lock(renderMutex);
            if (!overlay.SetQueue(device)) return;
            auto methods = *reinterpret_cast<void***>(chain);
            if (!present) present = safetyhook::create_inline(methods[8], Present);
            if (!resize) resize = safetyhook::create_inline(methods[13], Resize);
            device->AddRef();
            if (selectedQueue) selectedQueue->Release();
            selectedQueue = device;
            selected = chain;
            window = hwnd;
            Flight::window = hwnd;
        }
        if (thread == GetCurrentThreadId())
            SetWindowSubclass(hwnd, Proc, 1, 0);
        else if (auto hook = SetWindowsHookExW(WH_CALLWNDPROC, Attach, nullptr, thread))
        {
            SendMessageTimeoutW(hwnd, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 1000, nullptr);
            UnhookWindowsHookEx(hook);
        }
    }

    HRESULT WINAPI Create(IDXGIFactory* factory, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** out)
    {
        auto result = create.call<HRESULT>(factory, device, desc, out);
        if (SUCCEEDED(result)) Track(device, *out, desc->OutputWindow);
        return result;
    }

    HRESULT WINAPI CreateHwnd(IDXGIFactory2* factory, IUnknown* device, HWND hwnd, const DXGI_SWAP_CHAIN_DESC1* desc,
        const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* full, IDXGIOutput* output, IDXGISwapChain1** out)
    {
        auto result = createHwnd.call<HRESULT>(factory, device, hwnd, desc, full, output, out);
        if (SUCCEEDED(result)) Track(device, *out, hwnd);
        return result;
    }

    decltype(&GetAsyncKeyState) asyncKey = GetAsyncKeyState;
    decltype(&GetKeyState) key = GetKeyState;
    decltype(&GetKeyboardState) keys = GetKeyboardState;

    SHORT WINAPI AsyncKey(int k) { return Blocked() ? 0 : asyncKey(k); }
    SHORT WINAPI Key(int k) { return Blocked() ? 0 : key(k); }
    BOOL WINAPI Keys(PBYTE data)
    {
        auto result = keys(data);
        if (result && Blocked()) memset(data, 0, 256);
        return result;
    }
    void Init()
    {
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Init), &host);
        Flight::UseOwnMouse();
        InstallView();
        asi_debug::AddMenuPage();
        IDXGIFactory2* factory{};
        if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
        {
            auto methods = *reinterpret_cast<void***>(factory);
            create = safetyhook::create_inline(methods[10], Create);
            createHwnd = safetyhook::create_inline(methods[15], CreateHwnd);
            factory->Release();
        }
        auto game = GetModuleHandleW(nullptr);
        auto user = IATHook::Replace(game, "user32.dll", std::forward_as_tuple("GetAsyncKeyState", AsyncKey),
            std::forward_as_tuple("GetKeyState", Key), std::forward_as_tuple("GetKeyboardState", Keys));
        if (user.contains("GetAsyncKeyState")) asyncKey = reinterpret_cast<decltype(asyncKey)>(user.at("GetAsyncKeyState").get());
        if (user.contains("GetKeyState")) key = reinterpret_cast<decltype(key)>(user.at("GetKeyState").get());
        if (user.contains("GetKeyboardState")) keys = reinterpret_cast<decltype(keys)>(user.at("GetKeyboardState").get());
    }

    void Shutdown()
    {
        std::lock_guard lock(renderMutex);
        overlay.ShutdownRenderer();
        if (selectedQueue) selectedQueue->Release();
        selectedQueue = nullptr;
        selected = nullptr;
    }
}
#endif

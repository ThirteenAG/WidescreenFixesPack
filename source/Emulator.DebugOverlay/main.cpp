#ifdef ASI_OVERLAY
#include <windows.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include <wrl/client.h>
#include <safetyhook.hpp>
#include <overlay/OverlayD3D11.hpp>
#include <overlay/OverlayD3D12.hpp>
#include <overlay/OverlayOpenGL.hpp>
#include <overlay/OverlayVulkan.hpp>
#include "Bridge.hpp"
#include <dinput.h>

namespace emulator
{
using Microsoft::WRL::ComPtr;
HMODULE module;
std::atomic<asi_overlay::Overlay*> active;
std::atomic<HWND> renderWindow;
std::recursive_mutex drawMutex;
std::atomic<ULONGLONG> lastPresent;
std::atomic<HWND> rawWindow;
int debugPage;
thread_local bool drawing;
// Other threads can call the function while it is hooked: the hook is stored before it goes live, so the
// replacement never calls an original that is not set yet
template <typename Target, typename Detour>
void Hook(SafetyHookInline& hook, Target target, Detour detour)
{
    if (!target)
        return;
    auto created = SafetyHookInline::create(reinterpret_cast<void*>(target), reinterpret_cast<void*>(detour), SafetyHookInline::StartDisabled);
    if (!created)
        return;
    hook = std::move(*created);
    (void)hook.enable();
}
#include "DolphinInput.hpp"

void log(const char* message)
{
    if (dolphin::enabled && !dolphin::available) return;
    wchar_t path[MAX_PATH]{};
    if (GetModuleFileNameW(module, path, MAX_PATH) >= MAX_PATH) return;
    std::ofstream file(std::filesystem::path(path).replace_extension(L".log"), std::ios::app);
    file << message << '\n';
}

// The window and the presenter run on different threads. MessageGate
// cannot wait on a drawing frame. Keep value-only events until the next one.
struct Event { UINT message; WPARAM key; LPARAM data; };
struct Pending
{
    std::mutex mutex;
    std::array<Event, 256> events{};
    size_t count{};
    bool ctrl{};

    bool submit(UINT msg, WPARAM w, LPARAM l, bool open)
    {
        std::lock_guard lock(mutex);
        if (msg == WM_KILLFOCUS) ctrl = false;
        if (w == VK_CONTROL || w == VK_LCONTROL || w == VK_RCONTROL)
        {
            if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) ctrl = true;
            if (msg == WM_KEYUP || msg == WM_SYSKEYUP) ctrl = false;
        }
        const bool toggle = ctrl && (w == VK_F10 || w == 'B') && (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN);
        if (msg == WM_MOUSEMOVE && count && events[count - 1].message == msg) --count;
        if (count == events.size())
        {
            count = 0;
            events[count++] = {WM_KILLFOCUS, 0, 0};
        }
        events[count++] = {msg, w, l};
        return toggle || open;
    }

    void pump(asi_overlay::Overlay& ui)
    {
        std::array<Event, 256> batch;
        size_t size{};
        {
            std::lock_guard lock(mutex);
            size = std::exchange(count, 0);
            std::copy_n(events.begin(), size, batch.begin());
        }
        for (size_t i = 0; i < size; ++i)
        {
            const auto [msg, w, l] = batch[i];
            LRESULT result{};
            bool open = ui.IsOpen();
            const bool handled = ui.Message(renderWindow.load(), msg, w, l, result);
            const bool cameraKey = msg >= WM_KEYFIRST && msg <= WM_KEYLAST &&
                (w == VK_CONTROL || w == VK_LCONTROL || w == VK_RCONTROL || w == 'B');
            if ((!dolphin::enabled || dolphin::camera) && (!handled || cameraKey))
                CameraControl::Message(msg, w, l);
            if (open != ui.IsOpen()) CameraControl::Message(WM_KILLFOCUS, 0, 0);
        }
    }
};
Pending pending;

bool ownsInput(asi_overlay::Overlay& ui)
{
    return dolphin::enabled ? ui.BlocksInput() || CameraControl::BlocksGameInput() :
        ui.IsOpen() || CameraControl::BlocksGameInput();
}

// PPSSPP translates accelerators before dispatching to its window procedure.
// Only filter the game window's own UI thread while the overlay owns input.
LRESULT CALLBACK queuedKey(int code, WPARAM remove, LPARAM data)
{
    if (code == HC_ACTION && remove == PM_REMOVE)
    {
        auto& msg = *reinterpret_cast<MSG*>(data);
        auto* ui = active.load();
        if (dolphin::enabled && msg.message == WM_INPUT && dolphin::blocked())
        {
            if (ui && !ui->IsOpen()) CameraControl::Message(msg.message, msg.wParam, msg.lParam);
            DefWindowProcW(msg.hwnd, msg.message, msg.wParam, msg.lParam);
            msg.message = WM_NULL;
        }
        if (dolphin::enabled && msg.hwnd && msg.message >= WM_MOUSEFIRST && msg.message <= WM_MOUSELAST &&
            dolphin::blocked())
        {
            auto pos = msg.lParam;
            if (msg.message != WM_MOUSEWHEEL && msg.message != WM_MOUSEHWHEEL)
            {
                POINT point{ short(LOWORD(pos)), short(HIWORD(pos)) };
                MapWindowPoints(msg.hwnd, renderWindow.load(), &point, 1);
                pos = MAKELPARAM(point.x, point.y);
            }
            pending.submit(msg.message, msg.wParam, pos, true);
            msg.message = WM_NULL;
        }
        if (ui && GetTickCount64() - lastPresent.load() < 500 && ownsInput(*ui) &&
            msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST &&
            msg.hwnd && (dolphin::enabled || GetAncestor(msg.hwnd, GA_ROOT) == GetAncestor(renderWindow.load(), GA_ROOT)))
        {
            if (ui->IsOpen() && msg.message == WM_KEYDOWN) TranslateMessage(&msg);
            pending.submit(msg.message, msg.wParam, msg.lParam, true);
            msg.message = WM_NULL;
        }
    }
    return CallNextHookEx(nullptr, code, remove, data);
}

void watchKeyboard(HWND root)
{
    static DWORD watched{};
    static HHOOK filter{};
    const auto thread = GetWindowThreadProcessId(root, nullptr);
    if (!thread || (filter && watched == thread)) return;
    if (filter) UnhookWindowsHookEx(filter);
    watched = thread;
    filter = SetWindowsHookExW(WH_GETMESSAGE, queuedKey, module, thread);
}

LRESULT CALLBACK messages(HWND window, UINT msg, WPARAM w, LPARAM l)
{
    auto original = reinterpret_cast<WNDPROC>(GetPropW(window, L"WFP.Emulator.Proc"));
    if (msg == WM_NCDESTROY) RemovePropW(window, L"WFP.Emulator.Proc");
    auto* ui = active.load();
    if (ui && GetTickCount64() - lastPresent.load() < 500 && (window != rawWindow || msg == WM_INPUT))
    {
        if (msg == WM_INPUT)
        {
            // HRAWINPUT is valid only for the lifetime of this message.
            if (!ui->IsOpen()) CameraControl::Message(msg, w, l);
            if (ownsInput(*ui)) return DefWindowProcW(window, msg, w, l);
        }
        else if ((msg >= WM_KEYFIRST && msg <= WM_KEYLAST) || (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST))
        {
            // The Qt frame includes a menu bar above the render child.
            if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST && msg != WM_MOUSEWHEEL &&
                msg != WM_MOUSEHWHEEL && window != renderWindow.load())
            {
                POINT point{short(LOWORD(l)), short(HIWORD(l))};
                MapWindowPoints(window, renderWindow.load(), &point, 1);
                const auto local = MAKELPARAM(point.x, point.y);
                if (pending.submit(msg, w, local, ownsInput(*ui))) return 0;
                return CallWindowProcW(original, window, msg, w, l);
            }
            const bool swallow = pending.submit(msg, w, l, ownsInput(*ui));
            const bool ctrlUp = (msg == WM_KEYUP || msg == WM_SYSKEYUP) &&
                (w == VK_CONTROL || w == VK_LCONTROL || w == VK_RCONTROL);
            if (swallow && !ctrlUp) return 0;
        }
        else if (msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !w))
            pending.submit(WM_KILLFOCUS, 0, 0, false);
        else if (msg == WM_SETCURSOR && ui->IsOpen() && LOWORD(l) == HTCLIENT)
        {
            SetCursor(nullptr);
            return TRUE;
        }
    }
    return original ? CallWindowProcW(original, window, msg, w, l) : DefWindowProcW(window, msg, w, l);
}

void listen(HWND window)
{
    if (!window || GetPropW(window, L"WFP.Emulator.Proc")) return;
    auto old = GetWindowLongPtrW(window, GWLP_WNDPROC);
    if (!old || !SetPropW(window, L"WFP.Emulator.Proc", HANDLE(old))) return;
    if (!SetWindowLongPtrW(window, GWLP_WNDPROC, LONG_PTR(messages)))
        RemovePropW(window, L"WFP.Emulator.Proc");
}

template<class Renderer> struct Adapter
{
    Renderer ui;
    HWND attached{};
    ULONGLONG nextInputCheck{};
    void attach(HWND window)
    {
        if (attached != window)
        {
            if (attached) ui.ShutdownRenderer();
            attached = window;
            nextInputCheck = 0;
        }
        const auto now = GetTickCount64();
        if (now < nextInputCheck) return;
        nextInputCheck = now + 500;
        const auto root = GetAncestor(window, GA_ROOT);
        renderWindow = window;
        CameraControl::window = root;
        watchKeyboard(root);
        listen(root);
        listen(window);
        if (dolphin::enabled)
        {
            std::call_once(dolphin::inputOnce, dolphin::installInput);
            return;
        }
        // PCSX2F routes relative mouse counts to its own input sink.
        HWND sink{};
        while ((sink = FindWindowExW(nullptr, sink, L"PCSX2PluginInjectorRawInput", nullptr)))
        {
            DWORD pid{};
            GetWindowThreadProcessId(sink, &pid);
            if (pid != GetCurrentProcessId()) continue;
            rawWindow = sink;
            listen(sink);
            break;
        }
    }
    template<class Draw> void present(HWND window, Draw draw)
    {
        if (active.load() == &ui) pending.pump(ui);
        if (!bridge.update(ui))
        {
            if (!bridge.connected) active = nullptr;
            return;
        }
        attach(window);
        draw(ui);
        if (active.load() != &ui)
        {
            log(bridge.game.game);
            ui.SelectPage(debugPage);
        }
        active = &ui;
        bridge.publish(ui);
    }
    void resize() { ui.ShutdownRenderer(); }
    void detach()
    {
        if (active.load() == &ui)
        {
            active = nullptr;
            bridge.stop(ui);
        }
        attached = nullptr;
        ui.ShutdownRenderer();
    }
};
Adapter<asi_overlay::D3D11Overlay> dx11;
Adapter<asi_overlay::D3D12Overlay> dx12;
SafetyHookInline present, present1, create, createForWindow;
// A driver can present OpenGL or Vulkan through DXGI on another thread.
std::atomic<ULONGLONG> nativePresent{};

#include "Present.hpp"

void draw(IDXGISwapChain* chain)
{
    if (drawing || GetTickCount64() - nativePresent.load() < 500) return;
    std::unique_lock lock(drawMutex, std::try_to_lock);
    if (!lock) return;
    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(chain->GetDesc(&desc)) || !desc.OutputWindow || !IsWindowVisible(desc.OutputWindow)) return;
    lastPresent = GetTickCount64();
    drawing = true;
    ComPtr<ID3D11Device> device;
    auto submit = [&](auto& ui) { ui.Present(chain, module); };
    if (SUCCEEDED(chain->GetDevice(IID_PPV_ARGS(&device)))) dx11.present(desc.OutputWindow, submit);
    else dx12.present(desc.OutputWindow, submit);
    drawing = false;
}

HRESULT WINAPI onPresent(IDXGISwapChain* chain, UINT sync, UINT flags)
{
    if (!(flags & DXGI_PRESENT_TEST)) draw(chain);
    return present.unsafe_call<HRESULT>(chain, sync, flags);
}
HRESULT WINAPI onPresent1(IDXGISwapChain1* chain, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* params)
{
    if (!(flags & DXGI_PRESENT_TEST)) draw(chain);
    return present1.unsafe_call<HRESULT>(chain, sync, flags, params);
}
HRESULT WINAPI onCreate(IDXGIFactory* factory, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** out)
{
    auto result = create.unsafe_call<HRESULT>(factory, device, desc, out);
    if (SUCCEEDED(result)) dx12.ui.SetQueue(device);
    return result;
}
HRESULT WINAPI onCreateForWindow(IDXGIFactory2* factory, IUnknown* device, HWND window,
    const DXGI_SWAP_CHAIN_DESC1* desc, const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* full, IDXGIOutput* output,
    IDXGISwapChain1** out)
{
    auto result = createForWindow.unsafe_call<HRESULT>(factory, device, window, desc, full, output, out);
    if (SUCCEEDED(result)) dx12.ui.SetQueue(device);
    return result;
}

void install()
{
    dolphin::enabled = GetModuleHandleW(L"Dolphin.exe") == GetModuleHandleW(nullptr);
    debugPage = asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui) { bridge.rows(ui); }, -100);
    CameraControl::UseOwnMouse();
    installPresenters();
    const auto window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr, module, nullptr);
    if (!window) return;
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 1;
    desc.OutputWindow = window;
    desc.Windowed = TRUE;
    ComPtr<IDXGISwapChain> chain;
    ComPtr<ID3D11Device> device;
    auto hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &desc, &chain, &device, nullptr, nullptr);
    if (SUCCEEDED(hr))
    {
        const auto methods = [](auto* p) { return *reinterpret_cast<void***>(p); };
        ComPtr<IDXGIFactory2> factory;
        if (SUCCEEDED(chain->GetParent(IID_PPV_ARGS(&factory))))
        {
            Hook(create, methods(factory.Get())[10], onCreate);
            Hook(createForWindow, methods(factory.Get())[15], onCreateForWindow);
        }
        Hook(present, methods(chain.Get())[8], onPresent);
        ComPtr<IDXGISwapChain1> extended;
        if (SUCCEEDED(chain.As(&extended)))
            Hook(present1, methods(extended.Get())[22], onPresent1);
    }
    DestroyWindow(window);
    log(present ? "DXGI presentation hooks installed." : "DXGI presentation hook failed.");
}
}

extern "C" __declspec(dllexport) void InitializeASI()
{
    static std::once_flag once;
    std::call_once(once, emulator::install);
}
BOOL WINAPI DllMain(HMODULE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        emulator::module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
#endif


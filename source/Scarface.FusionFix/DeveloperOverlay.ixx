module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include "Frame.hpp"
#include "OverlayInput.hpp"
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module DeveloperOverlay;

export namespace ScarfaceOverlay
{
    asi_overlay::D3D9Overlay Overlay;
    IDirect3DDevice9* CurrentDevice = nullptr;
    SafetyHookInline ResetHook, PresentHook, SwapChainHook;
    thread_local bool Presenting = false;
    LONG HotkeyDown = 0, HotkeyRequested = 0;

    HMODULE ThisModule()
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ThisModule), &module);
        return module;
    }

    std::string BuildTime()
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(ThisModule(), path, DWORD(std::size(path)));
        DWORD ignored = 0;
        const auto size = GetFileVersionInfoSizeW(path, &ignored);
        std::vector<uint8_t> data(size);
        if (!size || !GetFileVersionInfoW(path, 0, size, data.data()))
            return "Unknown";
        wchar_t* value = nullptr;
        UINT length = 0;
        if (!VerQueryValueW(data.data(), L"\\StringFileInfo\\040004b0\\BuildTimeUtc", reinterpret_cast<void**>(&value), &length) || !value)
            return "Unknown";
        return asi_settings::text::Narrow(value);
    }

    HRESULT WINAPI Reset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
    {
        if (device == CurrentDevice)
            Overlay.BeforeReset();
        return ResetHook.unsafe_stdcall<HRESULT>(device, parameters);
    }

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
        if constexpr (!WFP::DeveloperOverlay)
            return false;
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN || message == WM_KEYUP || message == WM_SYSKEYUP) &&
            wParam == VK_F10 && ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || HotkeyDown))
        {
            if (message == WM_KEYUP || message == WM_SYSKEYUP)
                InterlockedExchange(&HotkeyDown, 0);
            else if (!(lParam & (1u << 30)) && GetForegroundWindow() == window &&
                !InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
            result = 0;
            return true;
        }
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if (asi_debug::FreeCamera::Message(message, wParam, lParam))
        {
            result = 0;
            return true;
        }
        return false;
    }

    void Keyboard(HWND window)
    {
        const bool down = window && GetForegroundWindow() == window &&
            (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F10) & 0x8000);
        if (down)
        {
            if (!InterlockedCompareExchange(&HotkeyDown, 1, 0))
                InterlockedExchange(&HotkeyRequested, 1);
        }
        else
            InterlockedExchange(&HotkeyDown, 0);
        if (InterlockedExchange(&HotkeyRequested, 0) && window && GetForegroundWindow() == window)
            Overlay.SetOpen(!Overlay.IsOpen());
    }

    bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    void Draw(IDirect3DDevice9* device)
    {
        if (!device)
            return;
        static const bool page = []()
        {
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 9");
                IDirect3DSurface9* surface = nullptr;
                if (CurrentDevice && SUCCEEDED(CurrentDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
                {
                    D3DSURFACE_DESC desc{};
                    surface->GetDesc(&desc);
                    surface->Release();
                    ui.Value("Resolution", std::to_string(desc.Width) + " x " + std::to_string(desc.Height));
                }
            });
            return true;
        }();
        CurrentDevice = device;
        if constexpr (WFP::DeveloperOverlay)
            Overlay.Present(device, ThisModule());
    }

    HRESULT WINAPI Present(IDirect3DDevice9* device, const RECT* source, const RECT* destination, HWND window, const RGNDATA* dirty)
    {
        if (device == CurrentDevice)
            Draw(device);
        const bool previous = std::exchange(Presenting, true);
        const auto result = PresentHook.unsafe_stdcall<HRESULT>(device, source, destination, window, dirty);
        Presenting = previous;
        return result;
    }

    HRESULT WINAPI SwapChainPresent(IDirect3DSwapChain9* chain, const RECT* source, const RECT* destination,
        HWND window, const RGNDATA* dirty, DWORD flags)
    {
        IDirect3DDevice9* device = nullptr;
        if (!Presenting && SUCCEEDED(chain->GetDevice(&device)))
        {
            if (device == CurrentDevice)
                Draw(device);
            device->Release();
        }
        return SwapChainHook.unsafe_stdcall<HRESULT>(chain, source, destination, window, dirty, flags);
    }

    void Attach(IDirect3DDevice9* device)
    {
        if (!device)
            return;
        if (PresentHook)
        {
            CurrentDevice = device;
            return;
        }
        auto table = *reinterpret_cast<void***>(device);
        IDirect3DSwapChain9* chain = nullptr;
        if (FAILED(device->GetSwapChain(0, &chain)))
            return;
        auto chainTable = *reinterpret_cast<void***>(chain);
        ResetHook = safetyhook::create_inline(table[16], Reset);
        PresentHook = safetyhook::create_inline(table[17], Present);
        SwapChainHook = safetyhook::create_inline(chainTable[3], SwapChainPresent);
        chain->Release();
        CurrentDevice = device;
    }

    SafetyHookInline ActionMapHook;

    char __fastcall ProcessActionMap(void* self, void*, bool blocked)
    {
        return ActionMapHook.unsafe_thiscall<char>(self, blocked || BlocksInput());
    }

    void Install()
    {
        if constexpr (!WFP::DeveloperOverlay)
            return;
        auto pattern = hook::pattern("8B 4C 24 04 51 8B CE E8 ? ? ? ? 84 C0 74 27 80 7E 29 00 75 09 80 3D");
        const auto call = pattern.get_first<uint8_t>(7);
        const auto target = call + 5 + *reinterpret_cast<const int32_t*>(call + 1);
        ActionMapHook = safetyhook::create_inline(target, ProcessActionMap);
        ScarfaceOverlayInput::message = Message;
        ScarfaceOverlayInput::blocks = BlocksInput;
        asi_debug::AddMenuPage();
        ScarfaceFrame::Handlers.push_back([](void* display)
        {
            auto bytes = static_cast<uint8_t*>(display);
            Attach(*reinterpret_cast<IDirect3DDevice9**>(bytes + 16));
            Keyboard(*reinterpret_cast<HWND*>(bytes + 0x1C8));
            asi_debug::FreeCamera::window = *reinterpret_cast<HWND*>(bytes + 0x1C8);
        });
        WFP::onShutdownEvent() += []()
        {
            ScarfaceOverlayInput::message = nullptr;
            ScarfaceOverlayInput::blocks = nullptr;
            Overlay.ShutdownRenderer();
            CurrentDevice = nullptr;
            SwapChainHook.reset();
            PresentHook.reset();
            ResetHook.reset();
            ActionMapHook.reset();
        };
    }

}

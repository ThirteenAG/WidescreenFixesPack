module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d11.h>
#include "Shared/PadInput.hpp"
#include "overlay/OverlayD3D11.hpp"
#ifdef ASI_OVERLAY
#include "overlay/shaders/Device11.hpp"
#endif

#pragma comment(lib, "version.lib")

export module DevOverlay;

import ComVars;

// The developer overlay (Ctrl+F10, or Back + Start on a pad), drawn after the game's frame. It gets the window's
// messages before the game: while it's open, the game's raw keyboard and mouse input and its pad stay at rest.
namespace
{
    asi_overlay::D3D11Overlay Overlay;

#ifdef ASI_OVERLAY
    SafetyHookInline DeviceHook, ChainHook;

    HRESULT WINAPI CreateDevice11(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software, UINT flags,
        const D3D_FEATURE_LEVEL* levels, UINT count, UINT version, ID3D11Device** device,
        D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
    {
        auto result = DeviceHook.unsafe_stdcall<HRESULT>(adapter, type, software, flags, levels, count, version, device, level, context);
        auto error = GetLastError();
        if (SUCCEEDED(result) && device && *device)
            asi_overlay::shaders::Attach11(*device);
        SetLastError(error);
        return result;
    }

    HRESULT WINAPI CreateChain11(IDXGIAdapter* adapter, D3D_DRIVER_TYPE type, HMODULE software, UINT flags,
        const D3D_FEATURE_LEVEL* levels, UINT count, UINT version, const DXGI_SWAP_CHAIN_DESC* description,
        IDXGISwapChain** chain, ID3D11Device** device, D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
    {
        auto result = ChainHook.unsafe_stdcall<HRESULT>(adapter, type, software, flags, levels, count, version,
            description, chain, device, level, context);
        auto error = GetLastError();
        if (SUCCEEDED(result) && chain && *chain)
            asi_overlay::shaders::Attach11(*chain);
        SetLastError(error);
        return result;
    }
#endif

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
        auto size = GetFileVersionInfoSizeW(path, &ignored);
        std::vector<uint8_t> data(size);
        if (!size || !GetFileVersionInfoW(path, 0, size, data.data()))
            return "Unknown";
        wchar_t* value = nullptr;
        UINT length = 0;
        if (!VerQueryValueW(data.data(), L"\\StringFileInfo\\040004b0\\BuildTimeUtc", reinterpret_cast<void**>(&value), &length) || !value)
            return "Unknown";
        return asi_settings::text::Narrow(value);
    }

    // The game window's procedure, after the overlay's
    HWND Window = nullptr;
    WNDPROC GameWindowProc = nullptr;

    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        LRESULT result = 0;
        if (Overlay.Message(window, message, wParam, lParam, result))
            return result;
        return CallWindowProcA(GameWindowProc, window, message, wParam, lParam);
    }

    void Subclass(HWND window)
    {
        if (!window || window == Window || !IsWindow(window))
            return;
        Window = window;
        GameWindowProc = reinterpret_cast<WNDPROC>(SetWindowLongA(window, GWL_WNDPROC, reinterpret_cast<LONG>(&WindowProc)));
    }

    // The game's pad: the overlay's buttons, and a pad at rest while it's open
    decltype(&XInputGetState) GameXInputGetState = nullptr;

    DWORD WINAPI XInputGetStateHook(DWORD userIndex, XINPUT_STATE* state)
    {
        auto result = GameXInputGetState(userIndex, state);
        if (result != ERROR_SUCCESS || !state || userIndex != 0)
            return result;
        auto& pad = state->Gamepad;
        PadInput::ToOverlay(Overlay, pad);
        if (Overlay.BlocksInput())
            pad = {};
        return result;
    }
}

export namespace DeveloperOverlay
{
    bool BlocksInput()
    {
        return Overlay.BlocksInput();
    }

    // After the game's frame, before it's presented
    void Present(IDXGISwapChain* swapChain)
    {
        if constexpr (WFP::DeveloperOverlay)
        {
#ifdef ASI_OVERLAY
            asi_overlay::shaders::Attach11(swapChain, true);
            asi_overlay::shaders::OverlayPass pass;
#endif
            Overlay.Present(swapChain, ThisModule());
        }
    }
}

class DevOverlay
{
public:
    DevOverlay()
    {
        WFP::onInitEvent() += []()
        {
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 11");
                RECT client{};
                if (Window && GetClientRect(Window, &client))
                    ui.Value("Resolution", std::to_string(client.right) + " x " + std::to_string(client.bottom));
            });

            // The overlay's pad and its input block exist only in Debug builds
            if constexpr (WFP::DeveloperOverlay)
            {
#ifdef ASI_OVERLAY
                auto runtime = GetModuleHandleW(L"d3d11.dll");
                DeviceHook = safetyhook::create_inline(GetProcAddress(runtime, "D3D11CreateDevice"), CreateDevice11);
                ChainHook = safetyhook::create_inline(GetProcAddress(runtime, "D3D11CreateDeviceAndSwapChain"), CreateChain11);
#endif
                auto originals = IATHook::Replace(GetModuleHandleA(NULL), "xinput9_1_0.dll", std::forward_as_tuple("XInputGetState", XInputGetStateHook));
                GameXInputGetState = reinterpret_cast<decltype(GameXInputGetState)>(originals.at("XInputGetState").get());

                WFP::onGameProcessEvent() += []()
                {
                    Subclass(hWnd.get());
                };
            }

            WFP::onShutdownEvent() += []()
            {
                Overlay.ShutdownRenderer();
            };
        };
    }
} DevOverlay;

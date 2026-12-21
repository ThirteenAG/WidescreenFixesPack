module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d11.h>
#include "Shared/PadInput.hpp"
#include "overlay/OverlayD3D11.hpp"
#include "overlay/DebugPage.hpp"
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
        if constexpr (WFP::DeveloperOverlay)
        {
            asi_debug::FreeCamera::window = window;
            if (asi_debug::FreeCamera::Message(message, wParam, lParam))
                return 0;
            // The game's raw keyboard and mouse stay at rest while the free camera flies
            if (message == WM_INPUT && asi_debug::FreeCamera::BlocksGameInput())
                return DefWindowProcA(window, message, wParam, lParam);
        }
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
        if (Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput())
            pad = {};
        return result;
    }

    // The free camera (Ctrl+B) and the game speed. ClientCameraManager::frameUpdate puts the frame's camera into the
    // render view (manager +0xA50: the camera's transform, rows right, up, back, position; y is up). After it the
    // free camera's transform goes there instead. Both run on the game's main thread.
    namespace FreeFly
    {
        SafetyHookInline FrameUpdateHook;
        std::atomic<float> Speed{ 1.0f };
        bool SpeedSet = false;
        alignas(16) float SecondView[16]{};     // the game's transform at +0x10 while the free camera replaces it
        bool SecondViewSaved = false;

        using Vector = asi_debug::Vector;

        Vector Row(const float* m, int row)
        {
            return { m[row * 4], m[row * 4 + 1], m[row * 4 + 2] };
        }

        void SetRow(float* m, int row, const Vector& v)
        {
            m[row * 4] = v.x;
            m[row * 4 + 1] = v.y;
            m[row * 4 + 2] = v.z;
            m[row * 4 + 3] = 0.0f;
        }

        // GameTimeSettings.TimeScale scales the game's time step. The game's own slow motion sets it too, so it's
        // set on every frame while the speed isn't normal.
        void ApplySpeed()
        {
            const float speed = std::max(Speed.load(), 0.001f);
            if (speed == 1.0f && !SpeedSet)
                return;
            if (auto scale = fb::Settings::Field<float>("GameTimeSettings", "TimeScale"))
            {
                *scale = speed;
                SpeedSet = speed != 1.0f;
            }
        }

        void __fastcall FrameUpdate(uintptr_t manager, void* edx, float alpha, int a3, int a4, int a5)
        {
            FrameUpdateHook.unsafe_fastcall(manager, edx, alpha, a3, a4, a5);
            ApplySpeed();
            if (!*reinterpret_cast<const uint8_t*>(manager + 0xF81))
                return;

            const auto view = manager + 0xA50;
            auto* transform = reinterpret_cast<float*>(view);
            static auto last = std::chrono::steady_clock::now();
            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - last).count();
            last = now;

            // The frame can be drawn from a second view instead (ClientCameraManager::buildViews): with +0x54 set
            // from the transform at +0x10, else with +0xF74 set from the camera's own transform at +0x60
            const auto* shown = *reinterpret_cast<const uint8_t*>(manager + 0x54) ? reinterpret_cast<const float*>(manager + 0x10) :
                *reinterpret_cast<const uint8_t*>(manager + 0xF74) ? reinterpret_cast<const float*>(manager + 0x60) : transform;
            // The third row points away from where the camera looks
            const Vector right = Row(shown, 0), back = Row(shown, 2);
            if (std::fabs(back.Length() - 1.0f) > 0.01f)
                return;
            // Which way the game's right points from up and back
            const float handed = right.Dot(Row(shown, 1).Cross(back)) < 0.0f ? -1.0f : 1.0f;
            Vector position = Row(shown, 3), forward = back * -1.0f, up{ 0.0f, 1.0f, 0.0f };
            float fov = 0.0f;
            if (!asi_debug::FreeCamera::Update(dt, position, forward, up, &fov))
            {
                if (SecondViewSaved)
                {
                    std::memcpy(reinterpret_cast<void*>(manager + 0x10), SecondView, sizeof(SecondView));
                    SecondViewSaved = false;
                }
                return;
            }

            alignas(16) float output[16]{};
            SetRow(output, 0, up.Cross(forward * -1.0f).Normalized() * handed);
            SetRow(output, 1, up);
            SetRow(output, 2, forward * -1.0f);
            SetRow(output, 3, position);
            output[15] = 1.0f;
            std::memcpy(transform, output, sizeof(output));
            // Every view the frame can be drawn from. The transform at +0x10 isn't set again on every update, so the
            // game's own comes back when the free camera stops.
            if (*reinterpret_cast<const uint8_t*>(manager + 0x54))
            {
                if (!SecondViewSaved)
                    std::memcpy(SecondView, reinterpret_cast<const void*>(manager + 0x10), sizeof(SecondView));
                SecondViewSaved = true;
                std::memcpy(reinterpret_cast<void*>(manager + 0x10), output, sizeof(output));
            }
            std::memcpy(reinterpret_cast<void*>(manager + 0x60), output, sizeof(output));
            std::memcpy(reinterpret_cast<void*>(manager + 0xA0), output, sizeof(output));
            auto& dirty = *reinterpret_cast<uint32_t*>(view + 0xA0);
            dirty |= 9;
            if (fov > 0.0f)
            {
                // Vertical, in radians
                *reinterpret_cast<float*>(view + 0x48) = std::clamp(fov, 1.0f, 170.0f) * 0.0174533f;
                dirty |= 0xD;
            }
        }

        void Init()
        {
            auto pattern = hook::pattern("55 8B EC 83 E4 F0 83 EC 24 53 8B D9 80 BB 81 0F 00 00 00 56 57 0F 84");
            FrameUpdateHook = safetyhook::create_inline(pattern.get_first(), FrameUpdate);

            asi_debug::FreeCamera::rightHanded = true;
            asi_debug::FreeCamera::speed = 20.0f;
            asi_debug::FreeCamera::maxSpeed = 400.0f;
            asi_debug::Menu::SetSpeed({ [] { return Speed.load(); }, [](float speed) { Speed = speed; } });
            asi_debug::AddMenuPage();
        }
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
                FreeFly::Init();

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

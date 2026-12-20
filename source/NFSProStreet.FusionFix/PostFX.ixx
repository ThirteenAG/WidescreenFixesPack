module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"

#pragma comment(lib, "version.lib")

export module PostFX;

import ComVars;
import PostFXCore;

namespace
{
    asi_overlay::D3D9Overlay Overlay;
#ifdef ASI_OVERLAY
    std::atomic<unsigned> RenderFrame{ 1 };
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
}

// The developer overlay: its window messages and whether it takes the game's input
export namespace DeveloperOverlay
{
#ifdef ASI_OVERLAY
    std::atomic<float> GameSpeed{ 1.0f };
    std::atomic<bool> ResetRequested{ false };
    std::atomic<unsigned> ChaseFrame{ 0 };

    bool Driving()
    {
        return ChaseFrame != 0 && RenderFrame - ChaseFrame <= 2;
    }

    void MouseLook(int x, int y)
    {
        if (asi_debug::FreeCamera::Active() && !Overlay.BlocksInput())
            asi_debug::FreeCamera::AddMouse(x, y);
    }

    bool Fly(bVector3& from, bVector3& to, bVector3& up)
    {
        using namespace asi_debug;
        using Clock = std::chrono::steady_clock;
        static auto last = Clock::now();
        static unsigned previous = 0;
        static Vector eye, forward, vertical;
        static bool flying = false;
        const auto frame = RenderFrame.load();
        ChaseFrame = frame;
        if (previous != frame)
        {
            previous = frame;
            auto now = Clock::now();
            float dt = std::chrono::duration<float>(now - last).count();
            last = now;
            eye = { from.x, from.y, from.z };
            forward = { to.x - from.x, to.y - from.y, to.z - from.z };
            vertical = { 0.0f, 0.0f, 1.0f };
            float distance = forward.Length();
            flying = distance > 0.001f && FreeCamera::Update(dt > 0.25f ? 0.0f : dt, eye, forward, vertical);
            if (flying)
                forward = forward * distance;
        }
        if (!flying || !FreeCamera::Active())
            return false;

        auto target = eye + forward;
        from = { eye.x, eye.y, eye.z };
        to = { target.x, target.y, target.z };
        up = { vertical.x, vertical.y, vertical.z };
        return true;
    }
#endif

    bool Message(HWND window, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
    {
#ifdef ASI_OVERLAY
        asi_debug::FreeCamera::window = window;
        bool consumed = asi_debug::FreeCamera::Message(message, wParam, lParam);
        if (Overlay.Message(window, message, wParam, lParam, result))
            return true;
        if (consumed)
            result = 0;
        return consumed;
#else
        return Overlay.Message(window, message, wParam, lParam, result);
#endif
    }

    bool BlocksInput()
    {
        return Overlay.BlocksInput() || asi_debug::FreeCamera::BlocksGameInput();
    }

    void MouseButton(bool down)
    {
        Overlay.MouseButton(0, down);
    }

    void Gamepad(uint16_t buttons, int8_t x, int8_t y)
    {
        Overlay.Gamepad(buttons, x, y);
    }
}

class PostFX
{
public:
    PostFX()
    {
        WFP::onInitEventAsync() += []()
        {
#ifdef ASI_OVERLAY
            asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
            {
                asi_debug::DrawMenu(ui);
                if (ui.Section("Game speed"))
                {
                    float speed = DeveloperOverlay::GameSpeed;
                    if (ui.Slider("Game speed", speed, 0.1f, 2.0f, "%.2f x", "Scales simulation time in chase view."))
                        DeveloperOverlay::GameSpeed = speed;
                    if (ui.Button("Normal speed", nullptr, "Reset"))
                        DeveloperOverlay::GameSpeed = 1.0f;
                }
                if (DeveloperOverlay::Driving() && ui.Section("Vehicle") &&
                    ui.Button("Reset car to road", "Uses the keyboard reset binding while racing.", "Reset"))
                    DeveloperOverlay::ResetRequested = true;
            }, -100);
#endif
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                ui.Value("Graphics API", "Direct3D 9");
                IDirect3DSurface9* backbuffer = nullptr;
                if (auto device = *Direct3DDevice ? **Direct3DDevice : nullptr; device && SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer)))
                {
                    D3DSURFACE_DESC desc{};
                    backbuffer->GetDesc(&desc);
                    backbuffer->Release();
                    ui.Value("Resolution", std::to_string(desc.Width) + " x " + std::to_string(desc.Height));
                }
            });

            // Both can be switched in the game's options
            static const int* pConsoleGamma = &FixSettings().Int("GRAPHICS.ConsoleGamma");
            static const int* pSmaa = &FixSettings().Int("GRAPHICS.AntiAliasing");
            CPostFX::bConsoleGammaEnabled = *pConsoleGamma != 0;
            CPostFX::bSmaaEnabled = *pSmaa != 0;
            CPostFX::bRenderToBackBuffer = true;

            WFP::onEndScene() += []()
            {
#ifdef ASI_OVERLAY
                ++RenderFrame;
#endif
                const bool gamma = *pConsoleGamma != 0;
                // Off, nothing of the gamma pass is kept: its copy of the picture is released
                if (CPostFX::bConsoleGammaEnabled && !gamma && !CPostFX::bSmaaEnabled)
                    CPostFX::Shutdown();
                CPostFX::bConsoleGammaEnabled = gamma;
                if (CPostFX::bSmaaEnabled != (*pSmaa != 0))
                {
                    // The SMAA textures are made when it's on: start over
                    CPostFX::Shutdown();
                    CPostFX::bSmaaEnabled = *pSmaa != 0;
                }
                CPostFX::RenderSMAA(**Direct3DDevice);
                CPostFX::RenderGamma(**Direct3DDevice);
                if constexpr (WFP::DeveloperOverlay)
                    Overlay.Present(**Direct3DDevice, ThisModule());
            };

            WFP::onShutdownEvent() += []() { Overlay.ShutdownRenderer(); };

            WFP::onBeforeReset() += []()
            {
                Overlay.BeforeReset();
                CPostFX::Shutdown();
                CPostFX::OnDeviceReset();
            };
        };
    }
} PostFX;

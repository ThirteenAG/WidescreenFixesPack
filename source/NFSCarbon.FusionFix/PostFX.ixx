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
import AntiAliasing;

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
    std::atomic<bool> ResetRequested{ false };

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
            // The race clock controls the sun direction over part of a normalized day.
            static auto setTime = reinterpret_cast<int(__cdecl*)(float)>(injector::GetBranchDestination(
                hook::pattern("8B CE E8 ? ? ? ? 51 D9 1C 24 E8 ? ? ? ? 83 C4 04 32 C0 5E C3").get_first(11)).as_int());
            static auto lighting = *hook::pattern("A1 ? ? ? ? D9 58 08 C3 CC CC CC C7 01").get_first<float**>(1);
            static std::atomic<float> currentTime{ -1.0f };
            static std::atomic<float> requestedTime{ -1.0f };
            WFP::onGameProcessEvent() += []()
            {
                float requested = requestedTime.exchange(-1.0f);
                if (!*lighting || IsFrontEnd())
                {
                    currentTime = -1.0f;
                    return;
                }
                if (requested >= 0.0f)
                    setTime(requested);
                currentTime = (*lighting)[2];
            };

            asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
            {
                asi_debug::DrawMenu(ui);
                float time = currentTime.load();
                if (time >= 0.0f && ui.Section("Lighting") && ui.Slider("Time of day", time, 0.05f, 0.95f, "%.3f", "Position in the lighting cycle."))
                    requestedTime = time;
                if (ui.Section("Vehicle") && ui.Button("Reset car to road", "Uses the game's reset binding while driving.", "Reset"))
                    DeveloperOverlay::ResetRequested = true;
            }, -100);
#endif
            asi_overlay::Overlay::AddPage("Debug", "Info", [](asi_overlay::OverlayUI& ui)
            {
                static const auto buildTime = BuildTime();
                ui.Value("Version", rsc_ProductVersion);
                ui.Value("BuildTimeUtc", buildTime.c_str());
                IDirect3DSurface9* backbuffer = nullptr;
                if (auto device = Direct3DDevice.get(); device && SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer)))
                {
                    D3DSURFACE_DESC desc{};
                    backbuffer->GetDesc(&desc);
                    backbuffer->Release();
                    ui.Value("Resolution", std::to_string(desc.Width) + " x " + std::to_string(desc.Height));
                }
            });

            // Both can be switched in the game's video options
            static const int* pConsoleGamma = &FixSettings().Int("GRAPHICS.ConsoleGamma");
            CPostFX::bConsoleGammaEnabled = *pConsoleGamma != 0;
            CPostFX::bSmaaEnabled = AntiAliasing::IsSMAA();
            CPostFX::bRenderToBackBuffer = true;

            auto pattern = hook::pattern("89 3D ? ? ? ? 74 ? 6A");
            // Before the front end (the HUD): SMAA
            static auto SMAAHook = safetyhook::create_mid(pattern.get_first(), +[](SafetyHookContext& regs)
            {
                CPostFX::RenderSMAA(Direct3DDevice);
            });

            WFP::onEndScene() += []()
            {
#ifdef ASI_OVERLAY
                ++RenderFrame;
#endif
                CPostFX::bConsoleGammaEnabled = *pConsoleGamma != 0;
                if (CPostFX::bSmaaEnabled != AntiAliasing::IsSMAA())
                {
                    // The SMAA textures are made when it's on: start over
                    CPostFX::Shutdown();
                    CPostFX::bSmaaEnabled = AntiAliasing::IsSMAA();
                }
                CPostFX::RenderGamma(Direct3DDevice);
                if constexpr (WFP::DeveloperOverlay)
                    Overlay.Present(Direct3DDevice.get(), ThisModule());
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

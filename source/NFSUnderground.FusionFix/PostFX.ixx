module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include "overlay/OverlayD3D9.hpp"
#include "overlay/DebugPage.hpp"
#include "automation/asi_automation_frames.h"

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

    std::atomic<int> DriveRequest{ 0 };
    std::atomic<int> DriveMode{ 0 };

    void ResumeDriving(void* player, uintptr_t stop, uintptr_t setMode)
    {
        // Autopilot takes the player in edi. Input mode takes it in eax.
        __asm
        {
            mov edi, player
            call stop
            mov eax, player
            push 2
            call setMode
        }
    }

    void InitAutoDrive()
    {
        static auto players = *hook::pattern("8B 04 B5 ? ? ? ? 8B 80 34 05 00 00 85 C0 74 14").get_first<uint8_t**>(3);
        static auto start = reinterpret_cast<void(__stdcall*)(void*)>(injector::GetBranchDestination(
            hook::pattern("83 C4 24 56 E8 ? ? ? ? 6A 00 6A 12 56 E8").get_first(4)).as_int());
        static auto stop = injector::GetBranchDestination(
            hook::pattern("8B FE E8 ? ? ? ? EB 38 8B FE E8 ? ? ? ? EB 2F").get_first(2)).as_int();
        static auto setMode = injector::GetBranchDestination(
            hook::pattern("53 8B C6 E8 ? ? ? ? 8B 46 04 89 58 18 8B BE 90 01 00 00").get_first(3)).as_int();

        WFP::onGameProcessEvent() += []()
        {
            auto requested = DriveRequest.exchange(0);
            auto player = nGameState == GameStateRacing ? *players : nullptr;
            if (!player || GameFlowManager::IsPaused())
            {
                DriveMode = 0;
                return;
            }

            auto car = reinterpret_cast<uint8_t**>(player)[1];
            if (!car || *reinterpret_cast<int*>(player + 0x278) != 2)
            {
                DriveMode = 0;
                return;
            }

            auto mode = reinterpret_cast<int*>(car + 0x24);
            if (requested == 3 && *mode == 1)
                start(player);
            else if (requested == 1 && *mode == 3)
                ResumeDriving(player, stop, setMode);
            DriveMode = *mode;
        };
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
}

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
        WFP::onInitEvent() += []()
        {
#ifdef ASI_OVERLAY
            InitAutoDrive();
            asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
            {
                int mode = DriveMode.load();
                if ((mode == 1 || mode == 3) && ui.Section("Driving"))
                {
                    bool automatic = mode == 3;
                    if (ui.Toggle("Auto drive", automatic, "Hand the car to the game or resume manual control."))
                        DriveRequest = automatic ? 3 : 1;
                }
                asi_debug::DrawMenu(ui);
                if (ui.Section("Vehicle") && ui.Button("Reset car to road", "Uses the game's reset action while driving.", "Reset"))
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
            // Both can be switched in the game's options
            static const int* pConsoleGamma = &FixSettings().Int("GRAPHICS.ConsoleGamma");
            CPostFX::bConsoleGammaEnabled = *pConsoleGamma != 0;
            CPostFX::bSmaaEnabled = AntiAliasing::IsSMAA();
            CPostFX::bRenderToBackBuffer = true;

            auto pattern = hook::pattern("E8 ? ? ? ? ? ? ? ? ? ? ? 83 C4 ? 50 FF 91 ? ? ? ? EB ? 33 F6");
            static auto SMAAHook = safetyhook::create_mid(pattern.get_first(-1), [](SafetyHookContext& regs)
            {
                CPostFX::RenderSMAA(Direct3DDevice);
                asi_automation_frames::Fire(ASI_AUTOMATION_STAGE_BEFORE_UI, Direct3DDevice.get());
            });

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
                if (CPostFX::bSmaaEnabled != (AntiAliasing::IsSMAA()))
                {
                    // The SMAA textures are made when it's on: start over
                    CPostFX::Shutdown();
                    CPostFX::bSmaaEnabled = AntiAliasing::IsSMAA();
                }
                CPostFX::RenderGamma(Direct3DDevice);
                asi_automation_frames::Fire(ASI_AUTOMATION_STAGE_AFTER_UI, Direct3DDevice.get());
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

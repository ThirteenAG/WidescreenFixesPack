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
    std::atomic<bool> ForceRain{ false };
    std::atomic<float> RainAmount{ 1.0f };
    std::atomic<float> RainIntensity{ 0.7f };

    enum class PositionAction { None, Save, Load };
    std::atomic<PositionAction> PositionRequest{ PositionAction::None };
    std::atomic<bool> HasPosition{ false };

    void InitPosition()
    {
        static auto place = reinterpret_cast<char(__thiscall*)(void*, float*, float, int16_t, char)>(injector::GetBranchDestination(
            hook::pattern("6A 00 50 6A 00 68 ? ? ? ? E8 ? ? ? ? C6 05 ? ? ? ? 00 E8").get_first(10)).as_int());

        // Handle the request alongside the game's hot position check, without reading or writing a track file.
        static auto positionHook = safetyhook::create_mid(
            hook::pattern("81 EC E0 02 00 00 A0 ? ? ? ? 84 C0 56 8B F1 0F 84").get_first(6), +[](SafetyHookContext& regs)
        {
            static uint8_t* savedCar = nullptr;
            static float position[4];
            static int16_t heading;
            auto action = PositionRequest.exchange(PositionAction::None);
            auto car = nGameState == 6 ? reinterpret_cast<uint8_t**>(regs.ecx)[1] : nullptr;
            if (car != savedCar)
            {
                savedCar = nullptr;
                HasPosition = false;
            }
            if (!car || action == PositionAction::None)
                return;
            if (action == PositionAction::Save)
            {
                std::copy_n(reinterpret_cast<float*>(car + 0x60), 3, position);
                heading = *reinterpret_cast<int16_t*>(car + 0x40C);
                savedCar = car;
                HasPosition = true;
            }
            else if (car == savedCar)
                place(car, position, 0.0f, heading, 0);
        });

        WFP::onGameProcessEvent() += []()
        {
            if (nGameState != 6)
            {
                PositionRequest = PositionAction::None;
                HasPosition = false;
            }
        };
    }

    void InitWeather()
    {
        auto precipitation = hook::pattern("A1 ? ? ? ? 85 C0 56 8B F1 74 0D A1 ? ? ? ? 89 86 F0 01 00 00");
        static auto enabled = *precipitation.get_first<int*>(1);
        static auto amount = *precipitation.get_first<float*>(13);
        static auto intensity = *hook::pattern("D9 05 ? ? ? ? D9 05 ? ? ? ? 89 96 B0 4D 00 00 D9 C9").get_first<float*>(2);

        WFP::onGameProcessEvent() += []()
        {
            static bool active = false;
            static int oldEnabled;
            static float oldAmount, oldIntensity;
            if (ForceRain.load())
            {
                if (!active)
                {
                    oldEnabled = *enabled;
                    oldAmount = *amount;
                    oldIntensity = *intensity;
                    active = true;
                }
                *amount = RainAmount.load();
                *intensity = RainIntensity.load();
                *enabled = 1;
            }
            else if (active)
            {
                *enabled = oldEnabled;
                *amount = oldAmount;
                *intensity = oldIntensity;
                active = false;
            }
        };
    }

    void DrawWeather(asi_overlay::OverlayUI& ui)
    {
        if (!ui.Section("Weather"))
            return;
        bool rain = ForceRain.load();
        if (ui.Toggle("Force rain", rain, "Turn off to restore the previous weather settings."))
            ForceRain = rain;
        float amount = RainAmount.load();
        if (ui.Slider("Rain amount", amount, 0.0f, 1.0f, "%.2f", "Precipitation while Force rain is on."))
            RainAmount = amount;
        float intensity = RainIntensity.load();
        if (ui.Slider("Rain intensity", intensity, 0.01f, 1.0f, "%.2f", "Length of falling streaks while Force rain is on."))
            RainIntensity = intensity;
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
            InitPosition();
            InitWeather();
            asi_overlay::Overlay::AddPage("Debug", "Debug menu", [](asi_overlay::OverlayUI& ui)
            {
                DrawWeather(ui);
                if (ui.Section("Car position"))
                {
                    if (ui.Button("Save car position", "Remember this spot for the current car.", "Save"))
                        PositionRequest = PositionAction::Save;
                    if (HasPosition.load() && ui.Button("Load car position", "Return to the saved spot at rest.", "Load"))
                        PositionRequest = PositionAction::Load;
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

            auto pattern = hook::pattern("A1 ? ? ? ? 85 C0 0F 84 ? ? ? ? 6A 03");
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
                if (CPostFX::bSmaaEnabled != (AntiAliasing::IsSMAA()))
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

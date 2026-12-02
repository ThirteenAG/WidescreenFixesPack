module;

#include <stdafx.h>
#include "common.h"
#include "FixSettings.hpp"
#include <d3d9.h>
#include "automation/asi_automation_frames.h"

export module PostFX;

import Skeleton;
import Draw;
import PostFXCore;

injector::hook_back<void(__fastcall*)(void*, void*)> hbRenderMotionBlur;
void __fastcall RenderMotionBlur(void* camera, void* edx);

static SafetyHookInline SetupBackBuffer;
static GameRef<CScene> Scene;
static RwRaster* frontBufferSource = nullptr;
static int32_t frontBufferWidth = 0;
static int32_t frontBufferHeight = 0;

static RwRaster* GetSceneFrameBuffer()
{
    auto camera = Scene->m_pRwCamera;
    return camera ? camera->frameBuffer : nullptr;
}

// CreateCameraSubRaster: the screen copy the full-screen effects draw from, and its texture coordinates
static void __cdecl SetupBackBufferVertex()
{
    // SilentPatch can rebuild the buffer after our video-mode hook returns,
    // while the frontend still has its constrained canvas active.
    MenuCanvas::Suspend physicalViewport;
    SetupBackBuffer.unsafe_ccall();
    auto frameBuffer = GetSceneFrameBuffer();
    frontBufferSource = frameBuffer;
    frontBufferWidth = frameBuffer ? frameBuffer->width : 0;
    frontBufferHeight = frameBuffer ? frameBuffer->height : 0;
}

// The window procedure rebuilds the screen copy on a resize before the camera has its new size: the copy then keeps
// the old size and texture coordinates, and the speed blur and the other full-screen effects show a scaled, shifted
// picture. Build it again once the camera's size differs from the one it was made for.
static void UpdateFrontBuffer(SafetyHookContext& regs)
{
    auto frameBuffer = GetSceneFrameBuffer();
    if (frameBuffer && (frameBuffer != frontBufferSource || frameBuffer->width != frontBufferWidth || frameBuffer->height != frontBufferHeight))
        SetupBackBufferVertex();
}

// CPostEffects::SpeedFX, the speed overlay: skipped while Speed Blur is off
injector::hook_back<void(__cdecl*)(float)> hbSpeedFX;
static void __cdecl SpeedFX(float speed)
{
    static auto& bDisableSpeedBlur = FixSettings().Int("GRAPHICS.DisableSpeedBlur");
    if (!bDisableSpeedBlur)
        hbSpeedFX.fun(speed);
}

// Window resizing can replace the surface outside the native video-mode hooks.
static void RefreshPostFXSize(IDirect3DDevice9* device)
{
    static IDirect3DDevice9* previousDevice = nullptr;
    static D3DSURFACE_DESC previous{};
    IDirect3DSurface9* surface = nullptr;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
        return;
    D3DSURFACE_DESC current{};
    auto result = surface->GetDesc(&current);
    surface->Release();
    if (FAILED(result))
        return;
    if (previousDevice != device || previous.Width != current.Width || previous.Height != current.Height ||
        previous.Format != current.Format || previous.MultiSampleType != current.MultiSampleType ||
        previous.MultiSampleQuality != current.MultiSampleQuality)
    {
        if (previousDevice != device)
            CPostFX::ReleaseDevice();
        else
            CPostFX::Shutdown();
        CPostFX::OnDeviceReset();
        previousDevice = device;
        previous = current;
    }
}

static IDirect3DDevice9* GetDevice9()
{
    if (!pD3D9Device.is_initialized() || !*pD3D9Device) return nullptr;
    auto device = *pD3D9Device;
    RefreshPostFXSize(device);
    return device;
}

static std::atomic_bool consoleGammaEnabled = false;
static std::atomic_bool smaaEnabled = true;

static void InstallConsoleGamma()
{
    static bool installed = false;
    if (installed || !consoleGammaEnabled.load())
        return;
    installed = true;

    auto pattern = hook::pattern("E8 ? ? ? ? 8B 0D ? ? ? ? 51 E8 ? ? ? ? 8B 15 ? ? ? ? 52 E8 ? ? ? ? 83 C4 ? 83 C4");
    static auto ConsoleGammaHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        CPostFX::bConsoleGammaEnabled = consoleGammaEnabled.load();
        CPostFX::RenderGamma(GetDevice9());
    });
}

class PostFX
{
public:
    PostFX()
    {
        WFP::onInitEvent() += []()
        {
            consoleGammaEnabled = ReadFixSetting("GRAPHICS.ConsoleGamma", 0) != 0;
            const auto updateSmaa = []() { smaaEnabled = ReadFixSetting("GRAPHICS.AntiAliasing", 1) == 1; };
            updateSmaa();
            CPostFX::bConsoleGammaEnabled = consoleGammaEnabled.load();
            CPostFX::bSmaaEnabled = smaaEnabled.load();
            OnSettingChange("GRAPHICS.AntiAliasing", updateSmaa);

            // Resolve the buffer initializer from CPostEffects::Update; the
            // initial setup call itself can be redirected by SilentPatch.
            auto setup = hook::pattern("A1 ? ? ? ? 85 C0 75 05 E9 ? ? ? ? C3");

            // The game makes the copy while it sets the video mode, before the game init event
            auto scene = hook::pattern("8B 15 ? ? ? ? 52 E8 ? ? ? ? E8 ? ? ? ? A1");
            Scene.SetAddress(*scene.get_first<CScene*>(2));
            SetupBackBuffer = safetyhook::create_inline(injector::GetBranchDestination(setup.get_first(9)).as_int(), SetupBackBufferVertex);
            // CPostEffects::Update, each gameplay frame: makes the copy only when there's none
            static auto UpdateFrontBufferHook = safetyhook::create_mid(setup.get_first(), UpdateFrontBuffer);

            {
                // Skip only the speed overlay when it's off. Keep the caller's state reset
                // and all other post-processing, including SMAA, intact.
                auto speed = hook::pattern("A1 ? ? ? ? 50 E8 ? ? ? ? 83 C4 04 8A 0D ? ? ? ? 32 C0 84 C9");

                    hbSpeedFX.fun = injector::MakeCALL(speed.get_first(6), SpeedFX, true).get();
            }

            {
                auto pattern = hook::pattern("E8 ? ? ? ? E8 ? ? ? ? EB ? E8");
                hbRenderMotionBlur.fun = injector::MakeCALL(pattern.get_first(), RenderMotionBlur).get();
            }

            // The gamma hook sits on code that other mods (Project2DFX) look for: install it only once Console Gamma is
            // turned on
            InstallConsoleGamma();
            OnSettingChange("GRAPHICS.ConsoleGamma", []()
            {
                consoleGammaEnabled = ReadFixSetting("GRAPHICS.ConsoleGamma", 0) != 0;
                InstallConsoleGamma();
            });

            WFP::onBeforeReset() += []()
            {
                CPostFX::Shutdown();
                CPostFX::OnDeviceReset();
            };
        };
    }
} PostFX;

// After the 3D scene and its effects, before the HUD: SMAA
void __fastcall RenderMotionBlur(void* camera, void* edx)
{
    const bool enableSmaa = smaaEnabled.load();
    if (CPostFX::bSmaaEnabled != enableSmaa)
    {
        // The SMAA textures are made when it's on: start over
        CPostFX::Shutdown();
        CPostFX::bSmaaEnabled = enableSmaa;
    }
    auto device = GetDevice9();
    CPostFX::RenderSMAA(device);
    hbRenderMotionBlur.fun(camera, edx);
    if (device && asi_automation_frames::Wanted(ASI_AUTOMATION_STAGE_BEFORE_UI))
        asi_automation_frames::Fire(ASI_AUTOMATION_STAGE_BEFORE_UI, device);
}

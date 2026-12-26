module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>

export module PostFX;

import ComVars;
import DeveloperOverlay;
import Cinematics;
import PostFXCore;

namespace UD3DRenderDevice
{
    ptrdiff_t pDeviceOffset = 0;
    ptrdiff_t pGammaOffset = 0;
    void* (__fastcall* GetOuterUClient)(void* UViewport) = nullptr;

    struct GammaValues
    {
        float fGamma;
        float fBrightness;
        float fContrast;
    };

    // The level's own gamma, brightness and contrast come together with the player's. The console version's levels
    // have none, so only the player's stay with its gamma curve.
    SafetyHookInline shUpdateGamma = {};
    void __fastcall UpdateGamma(void* UD3DRenderDevice, void* edx, void* UViewport, float gamma, float brightness, float contrast)
    {
        shUpdateGamma.unsafe_fastcall(UD3DRenderDevice, edx, UViewport, gamma, brightness, contrast);

        if (CPostFX::bConsoleGammaEnabled && UViewport)
        {
            const auto client = reinterpret_cast<const float*>(GetOuterUClient(UViewport));
            *(GammaValues*)((uintptr_t)UD3DRenderDevice + pGammaOffset) = { 1.0f, 0.5f + client[25], 0.5f + client[26] };
        }
    }

    // Direct3D 9 only applies the game's gamma table in exclusive fullscreen
    void RenderWindowedGamma(IDirect3DDevice9* device, const GammaValues& values)
    {
        const bool bSet = values.fGamma != 0.0f;
        const bool bNeutral = values.fGamma == 1.0f && values.fBrightness == 0.5f && values.fContrast == 0.5f;
        if (!bSet || bNeutral)
            return;

        if (PresentParams->Windowed)
            CPostFX::RenderGammaRamp(device, 1.0f / values.fGamma, values.fContrast + 0.5f, (values.fBrightness - values.fContrast) * 0.5f);
    }

    SafetyHookInline shPresent = {};
    void __fastcall Present(void* UD3DRenderDevice, void* edx, void* UViewport, int a3)
    {
        auto device = *(IDirect3DDevice9**)((uintptr_t)UD3DRenderDevice + pDeviceOffset);
        CPostFX::RenderGamma(device);
        Cinematics::Present(device);
        RenderWindowedGamma(device, *(GammaValues*)((uintptr_t)UD3DRenderDevice + pGammaOffset));
        DeveloperOverlay::Present(device);
        return shPresent.unsafe_fastcall(UD3DRenderDevice, edx, UViewport, a3);
    }
}

export void InitPostFX()
{
    CPostFX::bConsoleGammaEnabled = FixSettings().Int("GRAPHICS.ConsoleGamma") != 0;
    CPostFX::bRenderToBackBuffer = true;

    auto pattern = find_module_pattern(GetModuleHandle(L"D3DDrv"), "8B 8F ? ? ? ? ? ? 53");
    UD3DRenderDevice::pDeviceOffset = *pattern.get_first<int32_t>(2);

    pattern = find_module_pattern(GetModuleHandle(L"D3DDrv"), "D9 05 ? ? ? ? 83 EC 10 D8 B7");
    UD3DRenderDevice::pGammaOffset = *pattern.get_first<int32_t>(11);
    UD3DRenderDevice::GetOuterUClient = reinterpret_cast<decltype(UD3DRenderDevice::GetOuterUClient)>(GetProcAddress(GetModuleHandle(L"Engine"), "?GetOuterUClient@UViewport@@QBEPAVUClient@@XZ"));
    UD3DRenderDevice::shUpdateGamma = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"D3DDrv"), "?UpdateGamma@UD3DRenderDevice@@UAEXPAVUViewport@@MMM@Z"), UD3DRenderDevice::UpdateGamma);

    UD3DRenderDevice::shPresent = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"D3DDrv"), "?Present@UD3DRenderDevice@@UAEXPAVUViewport@@H@Z"), UD3DRenderDevice::Present);

    static auto resetDeviceHook = safetyhook::create_mid(GetProcAddress(GetModuleHandle(L"D3DDrv"), "?resetDevice@UD3DRenderDevice@@QAEXAAU_D3DPRESENT_PARAMETERS_@@@Z"), [](SafetyHookContext& regs)
    {
        // The game makes a new device when the reset fails
        CPostFX::ReleaseDevice();
    });
}

namespace AntiAliasing
{
    constexpr size_t RendererDevice = 0x304;
    constexpr size_t DeviceSceneSurface = 0x59F4;
    constexpr size_t IsMultiSampled = 0x4B8;

    void Render(uint8_t* renderer)
    {
        const auto methods = *reinterpret_cast<uint8_t**>(renderer);
        if ((*reinterpret_cast<bool(__thiscall**)(uint8_t*)>(methods + IsMultiSampled))(renderer))
            return;

        const auto renderDevice = *reinterpret_cast<uint8_t**>(renderer + RendererDevice);
        const auto device = *reinterpret_cast<IDirect3DDevice9**>(renderDevice + UD3DRenderDevice::pDeviceOffset);

        IDirect3DSurface9* target = nullptr;
        device->GetRenderTarget(0, &target);
        const bool bScene = target == *reinterpret_cast<IDirect3DSurface9**>(renderDevice + DeviceSceneSurface);
        target->Release();
        if (!bScene)
            return;

        CPostFX::bRenderToBackBuffer = false;
        CPostFX::RenderSMAA(device);
        CPostFX::bRenderToBackBuffer = true;
    }
}

// The scene with its tones, glass and smoke is finished here; the vision modes, blur and the HUD follow
export void InitAntiAliasing()
{
    CPostFX::bSmaaEnabled = FixSettings().Int("GRAPHICS.AntiAliasing") != 0;
    if (!CPostFX::bSmaaEnabled)
        return;

    auto pattern = hook::module_pattern(GetModuleHandle(L"Engine"), "FF ? 44 03 00 00 C7 05 ? ? ? ? 00 00 00 00 8B ? 8B ? 04 83");
    static auto SceneEndHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
    {
        AntiAliasing::Render(reinterpret_cast<uint8_t*>(regs.esi));
    });
}

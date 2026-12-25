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
    SafetyHookInline shPresent = {};
    void __fastcall Present(void* UD3DRenderDevice, void* edx, void* UViewport, int a3)
    {
        auto device = *(IDirect3DDevice9**)((uintptr_t)UD3DRenderDevice + pDeviceOffset);
        CPostFX::RenderGamma(device);
        Cinematics::Present(device);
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

    UD3DRenderDevice::shPresent = safetyhook::create_inline(GetProcAddress(GetModuleHandle(L"D3DDrv"), "?Present@UD3DRenderDevice@@UAEXPAVUViewport@@H@Z"), UD3DRenderDevice::Present);

    static auto resetDeviceHook = safetyhook::create_mid(GetProcAddress(GetModuleHandle(L"D3DDrv"), "?resetDevice@UD3DRenderDevice@@QAEXAAU_D3DPRESENT_PARAMETERS_@@@Z"), [](SafetyHookContext& regs)
    {
        CPostFX::Shutdown();
        CPostFX::OnDeviceReset();
    });
}

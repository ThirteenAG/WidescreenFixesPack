module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include "postfx/dx11/SMAA11.hpp"

export module AntiAliasing;

import ComVars;

namespace
{
    // The renderer's own pointer: each change of the window's size replaces the swap chain
    IDXGISwapChain** ppSwapChain = nullptr;

    // A view with the game's own anti-aliasing draws into a texture, which FXAA then draws to the back buffer. Without
    // it the same picture goes straight to the back buffer.
    // view +0x154D0: FXAA, +0x154D1: the pass that can replace it (both in dx)
    SafetyHookMid ViewHook;
    void SkipGameAntiAliasing(SafetyHookContext& regs)
    {
        regs.edx = 0;
    }

    // Where the world draws FXAA: the picture is finished and the HUD isn't on it yet
    SafetyHookMid SMAAHook;
    void DrawSMAA(SafetyHookContext& regs)
    {
        if (!ppSwapChain)
            return;

        static SMAA11 smaa;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
        (*ppSwapChain)->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
        backBuffer->GetDevice(&device);
        device->GetImmediateContext(&context);
        smaa.Render(context.Get(), backBuffer.Get());
    }

    enum
    {
        FXAA,   // the game's own
        SMAA,
        Off
    };

    // The hooks are only in place while the setting needs them
    void Apply()
    {
        const auto mode = FixSettings().Int("GRAPHICS.AntiAliasing");
        (void)(mode != FXAA ? ViewHook.enable() : ViewHook.disable());
        (void)(mode == SMAA ? SMAAHook.enable() : SMAAHook.disable());
    }
}

export namespace AntiAliasing
{
    void Present(IDXGISwapChain** swapChain)
    {
        ppSwapChain = swapChain;
    }
}

class AntiAliasingSetting
{
public:
    AntiAliasingSetting()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("66 89 93 D0 54 01 00");
            ViewHook = safetyhook::create_mid(pattern.get_first(), SkipGameAntiAliasing, SafetyHookMid::StartDisabled);
            pattern = hook::pattern("80 BF D1 54 01 00 00 74");
            SMAAHook = safetyhook::create_mid(pattern.get_first(), DrawSMAA, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("GRAPHICS.AntiAliasing", []() { Apply(); });
        };
    }
} AntiAliasingSetting;

module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include <d3d9.h>
#include <D3dx9.h>

export module VisionGrain;

import ComVars;

namespace VisionGrain
{
    // The grain of thermal vision has one texel for each pixel, so it gets finer with every higher resolution.
    // It keeps the size it has on the console, whose picture is 720 lines high.
    constexpr float ConsoleHeight = 720.0f;

    void Scale(SafetyHookContext& regs)
    {
        regs.xmm0.f32[0] *= ConsoleHeight / static_cast<int>(regs.ebp);
    }

    constexpr DWORD GrainStage = 1;

    // {6E3B4C52-8A0D-4E57-9C1B-52D07A6F1E94}
    constexpr GUID SoftGrain = { 0x6E3B4C52, 0x8A0D, 0x4E57, { 0x9C, 0x1B, 0x52, 0xD0, 0x7A, 0x6F, 0x1E, 0x94 } };

    // The console averages neighboring pixels after it has drawn the grain, which makes the grain weaker.
    // Averaging the texels of the grain itself has the same effect and leaves the picture sharp.
    IDirect3DTexture9* CreateSoftGrain(IDirect3DDevice9* device, IDirect3DTexture9* grain)
    {
        D3DSURFACE_DESC desc{};
        grain->GetLevelDesc(0, &desc);

        IDirect3DTexture9* softGrain = nullptr;
        device->CreateTexture(desc.Width, desc.Height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &softGrain, nullptr);

        IDirect3DSurface9* from = nullptr;
        IDirect3DSurface9* to = nullptr;
        grain->GetSurfaceLevel(0, &from);
        softGrain->GetSurfaceLevel(0, &to);
        D3DXLoadSurfaceFromSurface(to, nullptr, nullptr, from, nullptr, nullptr, D3DX_FILTER_NONE, 0);
        from->Release();
        to->Release();

        D3DLOCKED_RECT locked{};
        softGrain->LockRect(0, &locked, nullptr, 0);
        const auto texels = static_cast<uint8_t*>(locked.pBits);
        const size_t pitch = locked.Pitch;
        const std::vector<uint8_t> source(texels, texels + pitch * desc.Height);

        for (size_t y = 0; y < desc.Height; ++y)
        {
            const size_t row = y * pitch;
            const size_t nextRow = (y + 1) % desc.Height * pitch;
            for (size_t x = 0; x < desc.Width; ++x)
            {
                const size_t column = x * 4;
                const size_t nextColumn = (x + 1) % desc.Width * 4;
                for (size_t channel = 0; channel < 4; ++channel)
                {
                    const int sum = source[row + column + channel] + source[row + nextColumn + channel]
                        + source[nextRow + column + channel] + source[nextRow + nextColumn + channel];
                    texels[row + column + channel] = static_cast<uint8_t>((sum + 2) / 4);
                }
            }
        }

        softGrain->UnlockRect(0);
        grain->SetPrivateData(SoftGrain, softGrain, sizeof(IUnknown*), D3DSPD_IUNKNOWN);
        return softGrain;
    }

    HRESULT __stdcall Draw(IDirect3DDevice9* device, D3DPRIMITIVETYPE type, UINT start, UINT count)
    {
        IDirect3DBaseTexture9* bound = nullptr;
        device->GetTexture(GrainStage, &bound);
        const auto grain = static_cast<IDirect3DTexture9*>(bound);

        IDirect3DTexture9* softGrain = nullptr;
        DWORD size = sizeof(softGrain);
        if (FAILED(grain->GetPrivateData(SoftGrain, &softGrain, &size)))
            softGrain = CreateSoftGrain(device, grain);

        device->SetTexture(GrainStage, softGrain);
        const HRESULT result = device->DrawPrimitive(type, start, count);
        device->SetTexture(GrainStage, grain);

        softGrain->Release();
        grain->Release();
        return result;
    }
}

export void InitVisionGrain()
{
    using namespace VisionGrain;

    auto d3ddrv = GetModuleHandle(L"D3DDrv");
    auto pattern = hook::module_pattern(d3ddrv, "F3 0F 5E C1 F3 0F 11 44 24 18 F3 0F 2A C5");
    static auto width = safetyhook::create_mid(pattern.get_first(4), Scale);
    pattern = hook::module_pattern(d3ddrv, "F3 0F 2A C8 F3 0F 5E C1 F3 0F 11 44 24 24 75 58");
    static auto height = safetyhook::create_mid(pattern.get_first(8), Scale);
    pattern = hook::module_pattern(d3ddrv, "8B 10 55 6A 00 6A 05 50 FF 92 44 01 00 00");
    injector::MakeNOP(pattern.get_first(8), 6, true);
    injector::MakeCALL(pattern.get_first(8), Draw, true);
}

namespace NightVision
{
    constexpr size_t RendererDevice = 0x304;

    struct RenderState
    {
        uint32_t value;
        RenderState* nextChanged;
    };

    // The combining pass adds three sizes of glow in the color of the first layer to the picture in the color of the second
    struct Layer
    {
        float color[3];
        float glowWeight;
    };

    // The same brightness with less glow and more of the picture itself
    constexpr float SharpGlow = 0.3f;
    constexpr float SharpPicture = 3.7f;

    std::atomic<bool> bSoft = false;
    size_t nAlphaBlendState = 0;
    size_t nChangedStates = 0;

    // The PC version favors the smallest glow, the console version the largest one
    void SetLayers(Layer* layers)
    {
        layers[0].glowWeight = 1.0f;
        layers[1].glowWeight = 1.0f;
        layers[2].glowWeight = 2.0f;

        if (bSoft)
            return;

        for (int i = 0; i < 3; i++)
        {
            layers[0].color[i] *= SharpGlow;
            layers[1].color[i] *= SharpPicture;
        }
    }

    void DisableBlending(SafetyHookContext& regs)
    {
        const auto device = *reinterpret_cast<uint8_t**>(regs.esi + RendererDevice);
        const auto alphaBlend = reinterpret_cast<RenderState*>(device + nAlphaBlendState);
        const auto changedStates = reinterpret_cast<RenderState**>(device + nChangedStates);

        alphaBlend->value = FALSE;
        if (!alphaBlend->nextChanged)
        {
            alphaBlend->nextChanged = *changedStates;
            *changedStates = alphaBlend;
        }
    }
}

export void InitNightVision()
{
    using namespace NightVision;

    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    auto d3ddrv = GetModuleHandle(L"D3DDrv");

    auto pattern = hook::module_pattern(d3ddrv, "F3 0F 11 44 24 70 F3 0F 10 44 24 40 8D 9F");
    static auto noise = safetyhook::create_mid(pattern.get_first(12), [](SafetyHookContext& regs)
    {
        if (!bSoft)
            regs.xmm0.f32[0] /= SharpPicture;
    });

    pattern = hook::module_pattern(d3ddrv, "8B 15 ? ? ? ? 8B 84 24 D0 00 00 00 8B 8C 24 CC 00");
    static auto layers = safetyhook::create_mid(pattern.get_first(0x71), [](SafetyHookContext& regs)
    {
        SetLayers(reinterpret_cast<Layer*>(regs.eax));
    });

    // The PC version leaves the additive blending of the noise enabled, so the finished picture is added
    // to the gray one it was made from
    pattern = hook::module_pattern(d3ddrv, "C7 00 01 00 00 00 75 0F 8B 91 ? ? 00 00 89 50 04 89 81 ? ? 00 00 8B 8E 04 03 00 00 83 B9 ? ? 00 00 00 8D 81 ? 5F 00 00 BD 02 00 00 00");
    nAlphaBlendState = *pattern.get_first<uint32_t>(-4);
    nChangedStates = *pattern.get_first<uint32_t>(10);
    static auto combine = safetyhook::create_mid(pattern.get_first(0x11D), DisableBlending);

    ObserveFixSetting("GRAPHICS.SoftNightVision", asi_settings::detail::ParseBool, [](int value) { bSoft = value != 0; });
}

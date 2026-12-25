module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include <wrl/client.h>

export module VisionTransition;

import ComVars;

using Microsoft::WRL::ComPtr;

namespace VisionTransition
{
    enum RenderMode
    {
        ThermalVision = 10,
        NightVision = 11,
        ElectronicVision = 42,
        SoundVision = 46,
    };

    enum FallbackTexture
    {
        White = 1,
        InterlacedVision = 27,
        GoggleTransition = 37,
    };

    // The game's own pixel shaders: a texture times c0, and one texture's colour with another one's alpha
    constexpr int TextureTimesColor = 45;
    constexpr int TextureWithMask = 84;

    constexpr uint8_t ElectronicViewCamera = 14;

    // Seconds
    constexpr float WipeTime = 0.5f;
    constexpr float LiftTime = 0.3f;
    constexpr float DarkenTime = 0.18f;
    constexpr float NoiseTime = 0.1f;
    constexpr float WidenTime = 0.12f;
    constexpr float OpenTime = 0.12f;
    constexpr float BarSize = 0.02f;
    constexpr float FlashBrightness = 5.0f;

    struct Vertex
    {
        float x, y, z, rhw;
        float u0, v0;
        float u1, v1;
    };

    std::atomic<bool> enabled = false;
    bool rendering = false;

    ptrdiff_t pixelShadersOffset = 0;
    ptrdiff_t deviceOffset = 0;
    uintptr_t (__fastcall* CacheTexture)(void* renderInterface, void* edx, void* texture) = nullptr;

    // The mode the game wants, the last one drawn and the one that stays on screen until it is dark
    int* renderMode = nullptr;
    int wantedMode = 0;
    int lastMode = 0;
    int previousMode = 0;
    bool wasVision = false;
    bool electronicView = false;
    bool wasElectronicView = false;
    float wipe = 0.0f;
    float putOn = 0.0f;
    float lift = 0.0f;
    std::chrono::steady_clock::time_point lastTime;

    ComPtr<IDirect3DTexture9> picture;
    ComPtr<IDirect3DStateBlock9> states;

    // The view through the goggles, any mode in it is a vision mode
    bool IsElectronicView(uintptr_t controller)
    {
        if (UObject::controllerState.controller != (void*)controller)
            return false;
        auto camera = *(uintptr_t*)(controller + 0x12B8);
        auto hasGoggles = (*(uint32_t*)(controller + 0x9C0) & 0x20) != 0;
        return camera && hasGoggles && *(uint8_t*)(camera + 0x618) == ElectronicViewCamera;
    }

    bool IsVision(int mode)
    {
        return electronicView || mode == ThermalVision || mode == NightVision || mode == ElectronicVision || mode == SoundVision;
    }

    void Update(int mode)
    {
        auto vision = IsVision(mode);
        if (vision && !wasVision)
        {
            wipe = lift = 0.0f;
            putOn = DarkenTime + NoiseTime + WidenTime + OpenTime;
            previousMode = lastMode;
        }
        else if (vision && (mode != lastMode || electronicView != wasElectronicView))
        {
            putOn = lift = 0.0f;
            wipe = WipeTime;
        }
        else if (!vision && wasVision)
        {
            wipe = putOn = 0.0f;
            lift = LiftTime;
        }
    }

    IDirect3DTexture9* GetTexture(void* renderInterface, int index)
    {
        auto GetFallbackTexture = (*(void* (__thiscall***)(void*, int))renderInterface)[0x284 / 4];
        auto resource = CacheTexture(renderInterface, nullptr, GetFallbackTexture(renderInterface, index));
        return *(IDirect3DTexture9**)(resource + 0x2C);
    }

    void SetBlend(IDirect3DDevice9* device, bool blend, D3DBLEND source = D3DBLEND_ONE, D3DBLEND destination = D3DBLEND_ZERO)
    {
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, blend);
        device->SetRenderState(D3DRS_SRCBLEND, source);
        device->SetRenderState(D3DRS_DESTBLEND, destination);
    }

    void SetTexture(IDirect3DDevice9* device, DWORD stage, IDirect3DBaseTexture9* texture, D3DTEXTUREADDRESS address)
    {
        device->SetTexture(stage, texture);
        device->SetSamplerState(stage, D3DSAMP_ADDRESSU, address);
        device->SetSamplerState(stage, D3DSAMP_ADDRESSV, address);
        device->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    }

    void SetColor(IDirect3DDevice9* device, float rgb, float alpha)
    {
        const float color[4]{ rgb, rgb, rgb, alpha };
        device->SetPixelShaderConstantF(0, color, 1);
    }

    // A centred quad, its size as a part of the picture
    void Draw(IDirect3DDevice9* device, const D3DSURFACE_DESC& target, float width, float height, float top0, float bottom0, float top1 = 0.0f, float bottom1 = 0.0f)
    {
        auto left = target.Width * (1.0f - width) * 0.5f - 0.5f;
        auto right = target.Width * (1.0f + width) * 0.5f - 0.5f;
        auto top = target.Height * (1.0f - height) * 0.5f - 0.5f;
        auto bottom = target.Height * (1.0f + height) * 0.5f - 0.5f;
        const Vertex quad[4]
        {
            { left,  top,    0.0f, 1.0f, 0.0f, top0,    0.0f, top1 },
            { right, top,    0.0f, 1.0f, 1.0f, top0,    1.0f, top1 },
            { left,  bottom, 0.0f, 1.0f, 0.0f, bottom0, 0.0f, bottom1 },
            { right, bottom, 0.0f, 1.0f, 1.0f, bottom0, 1.0f, bottom1 },
        };
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
    }

    void SavePicture(IDirect3DDevice9* device, IDirect3DSurface9* target, const D3DSURFACE_DESC& desc)
    {
        D3DSURFACE_DESC saved{};
        if (picture)
            picture->GetLevelDesc(0, &saved);
        if (saved.Width != desc.Width || saved.Height != desc.Height || saved.Format != desc.Format)
        {
            picture.Reset();
            if (FAILED(device->CreateTexture(desc.Width, desc.Height, 1, D3DUSAGE_RENDERTARGET, desc.Format, D3DPOOL_DEFAULT, &picture, nullptr)))
                return;
        }
        ComPtr<IDirect3DSurface9> surface;
        picture->GetSurfaceLevel(0, &surface);
        device->StretchRect(target, nullptr, surface.Get(), nullptr, D3DTEXF_NONE);
    }

    void DrawTransition(void* renderInterface, IDirect3DDevice9* device, uintptr_t renderDevice)
    {
        ComPtr<IDirect3DSurface9> target;
        if (FAILED(device->GetRenderTarget(0, &target)))
            return;
        D3DSURFACE_DESC desc{};
        target->GetDesc(&desc);

        constexpr auto Bar = WidenTime + OpenTime;
        if (IsVision(wantedMode) && wipe <= 0.0f && putOn < Bar)
            SavePicture(device, target.Get(), desc);

        if (wipe <= 0.0f && putOn <= 0.0f && lift <= 0.0f)
            return;
        if (!picture && (wipe > 0.0f || (putOn > 0.0f && putOn < Bar)))
            return;

        // Uploading a texture uses the device, so all of them come before the states are saved
        auto white = GetTexture(renderInterface, White);
        auto noise = GetTexture(renderInterface, InterlacedVision);
        auto mask = GetTexture(renderInterface, GoggleTransition);
        auto shaders = (IDirect3DPixelShader9**)(renderDevice + pixelShadersOffset);

        if (!states && FAILED(device->CreateStateBlock(D3DSBT_ALL, &states)))
            return;
        states->Capture();

        const D3DVIEWPORT9 viewport{ 0, 0, desc.Width, desc.Height, 0.0f, 1.0f };
        device->SetViewport(&viewport);
        device->SetVertexShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX2);
        device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
        device->SetPixelShader(shaders[TextureTimesColor]);

        if (wipe > 0.0f)
        {
            auto shift = wipe / WipeTime * 2.0f;
            device->SetPixelShader(shaders[TextureWithMask]);
            SetTexture(device, 0, picture.Get(), D3DTADDRESS_CLAMP);
            SetTexture(device, 1, mask, D3DTADDRESS_CLAMP);
            SetBlend(device, true, D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
            Draw(device, desc, 1.0f, 1.0f, 0.0f, 1.0f, shift - 1.0f, shift);
        }
        else if (putOn >= Bar + NoiseTime)
        {
            auto shift = (putOn - Bar - NoiseTime) / DarkenTime * 2.0f;
            SetTexture(device, 0, mask, D3DTADDRESS_CLAMP);
            SetColor(device, 0.0f, 1.0f);
            SetBlend(device, true, D3DBLEND_INVSRCALPHA, D3DBLEND_SRCALPHA);
            Draw(device, desc, 1.0f, 1.0f, shift - 1.0f, shift);
        }
        else if (putOn >= Bar)
        {
            SetTexture(device, 0, noise, D3DTADDRESS_WRAP);
            SetColor(device, 1.0f, 1.0f - (putOn - Bar) / NoiseTime);
            SetBlend(device, true, D3DBLEND_SRCALPHA, D3DBLEND_ZERO);
            Draw(device, desc, 1.0f, 1.0f, 0.0f, 4.0f);
        }
        else if (putOn > 0.0f)
        {
            SetTexture(device, 0, noise, D3DTADDRESS_WRAP);
            SetColor(device, 1.0f, 1.0f);
            SetBlend(device, false);
            Draw(device, desc, 1.0f, 1.0f, 0.0f, 4.0f);

            auto width = 1.0f;
            auto height = BarSize;
            auto glow = 0.0f;
            auto flash = FlashBrightness;
            if (putOn >= OpenTime)
            {
                auto widened = 1.0f - (putOn - OpenTime) / WidenTime;
                width = std::lerp(BarSize, 1.0f, widened);
                glow = 0.5f - widened * 0.5f;
            }
            else
            {
                auto opened = 1.0f - putOn / OpenTime;
                height = std::lerp(BarSize, 1.0f, opened);
                flash = std::lerp(FlashBrightness, 1.0f, opened);
            }
            SetTexture(device, 0, white, D3DTADDRESS_CLAMP);
            SetColor(device, glow, 1.0f);
            Draw(device, desc, width, height, 0.0f, 1.0f);
            SetTexture(device, 0, picture.Get(), D3DTADDRESS_CLAMP);
            SetColor(device, flash, 1.0f);
            SetBlend(device, true, D3DBLEND_ONE, D3DBLEND_ONE);
            Draw(device, desc, width, height, 0.0f, 1.0f);
        }
        else
        {
            auto shift = (LiftTime - lift) / LiftTime * 2.0f;
            SetTexture(device, 0, mask, D3DTADDRESS_CLAMP);
            SetColor(device, 0.0f, 1.0f);
            SetBlend(device, true, D3DBLEND_INVSRCALPHA, D3DBLEND_SRCALPHA);
            Draw(device, desc, 1.0f, 1.0f, shift - 1.0f, shift);
        }

        states->Apply();
    }

    // The old picture is drawn until it is dark
    void Begin(uintptr_t controller)
    {
        rendering = enabled;
        if (!rendering)
        {
            wasVision = false;
            wipe = putOn = lift = 0.0f;
            return;
        }
        renderMode = (int*)(controller + 0x744);
        wantedMode = *renderMode;
        electronicView = IsElectronicView(controller);
        Update(wantedMode);
        if (putOn > NoiseTime + WidenTime + OpenTime)
            *renderMode = previousMode;
    }

    void End(void* renderInterface)
    {
        if (!rendering)
            return;
        *renderMode = wantedMode;

        auto renderDevice = *(uintptr_t*)((uintptr_t)renderInterface + 0x304);
        DrawTransition(renderInterface, *(IDirect3DDevice9**)(renderDevice + deviceOffset), renderDevice);

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration<float>(now - lastTime).count();
        lastTime = now;
        for (auto timer : { &wipe, &putOn, &lift })
            *timer = std::max(*timer - elapsed, 0.0f);
        lastMode = wantedMode;
        wasVision = IsVision(wantedMode);
        wasElectronicView = electronicView;
        rendering = false;
    }
}

export void ReleaseVisionTransition()
{
    VisionTransition::picture.Reset();
    VisionTransition::states.Reset();
}

export void InitVisionTransitionRenderer()
{
    using namespace VisionTransition;

    auto module = GetModuleHandle(L"D3DDrv");
    auto pattern = find_module_pattern(module, "8B 8F ? ? ? ? ? ? 53");
    deviceOffset = *pattern.get_first<int32_t>(2);

    pattern = find_module_pattern(module, "8B 9C 86 ? ? ? ? 3B 9E ? ? ? ? 74 30");
    pixelShadersOffset = *pattern.get_first<int32_t>(3);

    pattern = find_module_pattern(module, "56 57 8B 7C 24 0C 8B 17 8B F1 8B 86 08 03 00 00 DD 80 B8 01 00 00");
    CacheTexture = (decltype(CacheTexture))pattern.get_first();
}

export void InitVisionTransition()
{
    auto module = GetModuleHandle(L"Engine");
    auto pattern = find_module_pattern(module, "81 EC 8C 02 00 00 53 8B 5D 08 8B 03 56 57 8B F1");
    static auto BeginRender = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        auto viewport = *(uintptr_t*)(regs.ecx + 4);
        auto controller = *(uintptr_t*)(viewport + 0x34);
        VisionTransition::Begin(controller);
    });

    pattern = find_module_pattern(module, "89 3D ? ? ? ? 8B 8E 28 02 00 00 F3 0F 10 81 70 3C 00 00");
    static auto LevelRendered = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        VisionTransition::End((void*)regs.ebx);
    });

    ObserveFixSetting("GRAPHICS.VisionTransitions", asi_settings::detail::ParseBool, [](int value) { VisionTransition::enabled = value != 0; });
}

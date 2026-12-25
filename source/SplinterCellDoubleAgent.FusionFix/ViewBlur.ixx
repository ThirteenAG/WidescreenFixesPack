module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include <wrl/client.h>

export module ViewBlur;

import ComVars;

using Microsoft::WRL::ComPtr;

export int nGlowResolutionMultiplier = 0;

// The blur behind close-ups (lock picking, keypads, computers) and in cutscenes is the picture made smaller step by step,
// 256 to 16 pixels, and four of the steps mixed over the screen. The glow uses the same textures. With a higher glow
// resolution the steps would be larger and the blur as much weaker, so the blurs get textures of the original sizes.
namespace ViewBlur
{
    constexpr int Steps = 5;
    constexpr int LargestStep = 256;

    enum BlurType
    {
        FullBlur = 0,
        DepthOfFieldSource = 1,
        CloseUpBlur = 2,
    };

    // The renderer's texture object
    struct RenderTexture
    {
        void* vtable;
        IDirect3DTexture9* texture;
        IDirect3DSurface9* surface;
    };

    struct Step
    {
        ComPtr<IDirect3DTexture9> texture;
        ComPtr<IDirect3DSurface9> surface;
    };

    bool enabled = true;
    uintptr_t texturesOffset = 0;
    uintptr_t surfacesOffset = 0;
    Step steps[Steps];

    SafetyHookInline shRenderBlur{};
    SafetyHookInline shRenderDepthOfField{};

    bool CreateSteps(RenderTexture** textures)
    {
        for (int i = 0; i < Steps; i++)
        {
            auto& step = steps[i];
            if (step.surface)
                continue;
            ComPtr<IDirect3DDevice9> device;
            D3DSURFACE_DESC desc{};
            textures[i]->texture->GetDevice(&device);
            textures[i]->texture->GetLevelDesc(0, &desc);
            if (FAILED(device->CreateTexture(LargestStep >> i, LargestStep >> i, 1, D3DUSAGE_RENDERTARGET, desc.Format, D3DPOOL_DEFAULT, &step.texture, nullptr)))
                return false;
            step.texture->GetSurfaceLevel(0, &step.surface);
        }
        return true;
    }

    int WithOriginalSizes(SafetyHookInline& render, uint8_t* renderInterface, void* edx, int argument)
    {
        const auto renderDevice = *(uint8_t**)(renderInterface + 0x304);
        const auto textures = (RenderTexture**)(renderDevice + texturesOffset);
        const auto surfaces = (IDirect3DSurface9**)(renderDevice + surfacesOffset);
        if (nGlowResolutionMultiplier <= 1 || !textures[0]->texture || !CreateSteps(textures))
            return render.unsafe_fastcall<int>(renderInterface, edx, argument);

        RenderTexture* gameTextures[Steps];
        IDirect3DSurface9* gameSurfaces[Steps];
        RenderTexture ownTextures[Steps];
        for (int i = 0; i < Steps; i++)
        {
            gameTextures[i] = textures[i];
            gameSurfaces[i] = surfaces[i];
            ownTextures[i] = { textures[i]->vtable, steps[i].texture.Get(), steps[i].surface.Get() };
            textures[i] = &ownTextures[i];
            surfaces[i] = steps[i].surface.Get();
        }
        const auto multiplier = std::exchange(nGlowResolutionMultiplier, 1);

        const int result = render.unsafe_fastcall<int>(renderInterface, edx, argument);

        nGlowResolutionMultiplier = multiplier;
        std::copy_n(gameTextures, Steps, textures);
        std::copy_n(gameSurfaces, Steps, surfaces);
        return result;
    }

    int __fastcall RenderBlur(uint8_t* renderInterface, void* edx, int type)
    {
        if (type == DepthOfFieldSource)
            return shRenderBlur.unsafe_fastcall<int>(renderInterface, edx, type);
        if (!enabled)
            return 0;
        return WithOriginalSizes(shRenderBlur, renderInterface, edx, type);
    }

    int __fastcall RenderDepthOfField(uint8_t* renderInterface, void* edx, int scene)
    {
        return WithOriginalSizes(shRenderDepthOfField, renderInterface, edx, scene);
    }
}

export void ReleaseViewBlur()
{
    for (auto& step : ViewBlur::steps)
        step = {};
}

export void InitViewBlur()
{
    using namespace ViewBlur;

    ObserveFixSetting("GRAPHICS.BlurEnabled", asi_settings::detail::ParseBool, [](int value) { enabled = value != 0; });

    auto renderer = GetModuleHandle(L"D3DDrv");
    auto pattern = hook::module_pattern(renderer, "8B 90 ? ? ? ? 89 4C 24 ? 8B 88 ? ? ? ? F3 0F 5E C1");
    surfacesOffset = *pattern.get_first<uint32_t>(2) - sizeof(void*); // of the second step
    texturesOffset = *pattern.get_first<uint32_t>(12);

    pattern = hook::module_pattern(renderer, "6A FF 64 A1 00 00 00 00 68 ? ? ? ? 50 8B 44 24 10 64 89 25 00 00 00 00 81 EC 80 00 00 00 83 F8 01");
    shRenderBlur = safetyhook::create_inline(pattern.get_first(), RenderBlur);

    pattern = hook::module_pattern(renderer, "64 A1 00 00 00 00 6A FF 68 ? ? ? ? 50 64 89 25 00 00 00 00 81 EC 90 00 00 00 53");
    shRenderDepthOfField = safetyhook::create_inline(pattern.get_first(), RenderDepthOfField);
}

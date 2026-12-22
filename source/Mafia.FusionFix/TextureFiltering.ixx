module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <minidx8/d3d8.h>

export module TextureFiltering;

import ComVars;

// Anisotropic filtering. The engine sets its filters once, for the scene and the HUD alike, so the choice is made for
// every texture: those with mipmaps get it where the engine filters linearly, while the HUD, the fonts and everything
// point filtered stay as they are.
namespace TextureFiltering
{
    constexpr DWORD StageCount = 8;
    struct Stage
    {
        DWORD minFilter = D3DTEXF_POINT; // what the engine asked for
        DWORD mipFilter = D3DTEXF_NONE;
        bool mipmaps = false;
        bool anisotropic = false;
    };
    std::array<Stage, StageCount> stages;
    IDirect3DDevice8* device = nullptr;
    DWORD level = 0;
    int applied = 0;

    // The device's methods can be swapped by the runtime (a Direct3D 8 reset does), so every implementation the
    // device used gets its own hook
    std::array<SafetyHookInline, 4> textureHooks, stateHooks;
    std::array<void*, 4> textureTargets{}, stateTargets{};
    size_t currentState = 0;

    void SetState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
    {
        stateHooks[currentState].unsafe_stdcall<HRESULT>(device, stage, type, value);
    }

    void Update(DWORD index)
    {
        auto& stage = stages[index];
        const bool anisotropic = level > 1 && stage.mipmaps && stage.minFilter == D3DTEXF_LINEAR && stage.mipFilter != D3DTEXF_NONE;
        if (anisotropic == stage.anisotropic)
            return;
        stage.anisotropic = anisotropic;
        if (anisotropic)
            SetState(index, D3DTSS_MAXANISOTROPY, level);
        SetState(index, D3DTSS_MINFILTER, anisotropic ? D3DTEXF_ANISOTROPIC : stage.minFilter);
    }

    template<size_t I> HRESULT __stdcall SetTexture(IDirect3DDevice8* d, DWORD index, IDirect3DBaseTexture8* texture)
    {
        const auto result = textureHooks[I].unsafe_stdcall<HRESULT>(d, index, texture);
        if (level && d == device && index < StageCount && texture)
        {
            stages[index].mipmaps = texture->GetLevelCount() > 1;
            Update(index);
        }
        return result;
    }

    template<size_t I> HRESULT __stdcall SetTextureStageState(IDirect3DDevice8* d, DWORD index, D3DTEXTURESTAGESTATETYPE type, DWORD value)
    {
        if (level && d == device && index < StageCount)
        {
            auto& stage = stages[index];
            if (type == D3DTSS_MINFILTER)
            {
                // Code that saves and restores the filter gets the anisotropic one back
                stage.minFilter = value == D3DTEXF_ANISOTROPIC ? D3DTEXF_LINEAR : value;
                stage.anisotropic = false;
                const auto result = stateHooks[I].unsafe_stdcall<HRESULT>(d, index, type, stage.minFilter);
                Update(index);
                return result;
            }
            if (type == D3DTSS_MIPFILTER)
            {
                stage.mipFilter = value;
                Update(index);
            }
        }
        return stateHooks[I].unsafe_stdcall<HRESULT>(d, index, type, value);
    }

    template<class F> size_t Attach(void* target, std::array<void*, 4>& targets, std::array<SafetyHookInline, 4>& hooks, const std::array<F, 4>& functions)
    {
        size_t i = 0;
        while (targets[i] && targets[i] != target)
            ++i;
        if (!targets[i])
        {
            targets[i] = target;
            hooks[i] = safetyhook::create_inline(target, functions[i]);
        }
        return i;
    }

    // Takes over the filters and textures the device has now
    void Start(IDirect3DDevice8* current, int requested)
    {
        D3DCAPS8 caps{};
        current->GetDeviceCaps(&caps);
        if (!(caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC))
            return;
        device = current;
        static constexpr std::array textureFunctions{ &SetTexture<0>, &SetTexture<1>, &SetTexture<2>, &SetTexture<3> };
        static constexpr std::array stateFunctions{ &SetTextureStageState<0>, &SetTextureStageState<1>, &SetTextureStageState<2>, &SetTextureStageState<3> };
        const auto table = *reinterpret_cast<void***>(device);
        Attach(table[61], textureTargets, textureHooks, textureFunctions);
        currentState = Attach(table[63], stateTargets, stateHooks, stateFunctions);
        level = std::min<DWORD>(requested, caps.MaxAnisotropy);
        for (DWORD i = 0; i < StageCount; ++i)
        {
            auto& stage = stages[i];
            stage = {};
            device->GetTextureStageState(i, D3DTSS_MINFILTER, &stage.minFilter);
            device->GetTextureStageState(i, D3DTSS_MIPFILTER, &stage.mipFilter);
            IDirect3DBaseTexture8* texture = nullptr;
            if (SUCCEEDED(device->GetTexture(i, &texture)) && texture)
            {
                stage.mipmaps = texture->GetLevelCount() > 1;
                texture->Release();
            }
            Update(i);
        }
    }

    // Back to the engine's own filters
    void Stop()
    {
        level = 0;
        for (DWORD i = 0; i < StageCount; ++i)
            Update(i);
    }
}

export void InitTextureFiltering()
{
    // The device forgets its states in a reset; the next frame takes over the new ones
    WFP::onBeforeReset() += []()
    {
        TextureFiltering::level = 0;
        TextureFiltering::applied = 0;
    };

    WFP::onGameProcessEvent() += []()
    {
        using namespace TextureFiltering;
        static auto& requested = FixSettings().Int("GRAPHICS.AnisotropicFiltering");
        if (requested == applied)
            return;
        auto current = static_cast<IDirect3DDevice8*>(pEngineDevice.get());
        if (level)
            Stop();
        applied = requested;
        if (requested > 1)
            Start(current, requested);
    };
}

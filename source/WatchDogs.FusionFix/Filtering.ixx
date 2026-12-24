module;

#include "stdafx.h"
#include "FixSettings.hpp"
#include <d3d11.h>

export module Filtering;

// Anisotropic filtering: the game has its own degree for each kind of surface, from 16x down to 2x, and many surfaces
// have none. The degree is part of the samplers the game makes at start.
namespace Filtering
{
    // ID3D11Device::CreateSamplerState
    constexpr size_t CreateSamplerStateIndex = 23;

    using CreateSamplerStateFn = HRESULT(__stdcall*)(ID3D11Device* device, const D3D11_SAMPLER_DESC* desc, ID3D11SamplerState** sampler);
    CreateSamplerStateFn CreateSamplerState = nullptr;
    void** pHookedTable = nullptr;
    UINT nAnisotropy = 0;

    // Surfaces are drawn with anisotropic samplers, or with trilinear ones that repeat the texture. Point, shadow and
    // comparison samplers have other filters. Trilinear samplers that clamp belong to the post-processing too, and a
    // bias of the mip level blurs on purpose.
    bool IsForSurfaces(const D3D11_SAMPLER_DESC& desc)
    {
        if (desc.MipLODBias != 0.0f)
            return false;
        if (desc.Filter == D3D11_FILTER_ANISOTROPIC)
            return true;
        return desc.Filter == D3D11_FILTER_MIN_MAG_MIP_LINEAR && desc.AddressU == D3D11_TEXTURE_ADDRESS_WRAP && desc.AddressV == D3D11_TEXTURE_ADDRESS_WRAP;
    }

    HRESULT __stdcall OnCreateSamplerState(ID3D11Device* device, const D3D11_SAMPLER_DESC* desc, ID3D11SamplerState** sampler)
    {
        if (!desc || !IsForSurfaces(*desc))
            return CreateSamplerState(device, desc, sampler);
        auto filtered = *desc;
        filtered.Filter = D3D11_FILTER_ANISOTROPIC;
        filtered.MaxAnisotropy = std::max(desc->MaxAnisotropy, nAnisotropy);
        return CreateSamplerState(device, &filtered, sampler);
    }

    // The game makes its samplers after its swap chain
    export void Attach(IUnknown* object)
    {
        static const auto anisotropy = FixSettings().Int("GRAPHICS.AnisotropicFiltering");
        if (!anisotropy)
            return;
        ID3D11Device* device = nullptr;
        if (FAILED(object->QueryInterface(__uuidof(ID3D11Device), reinterpret_cast<void**>(&device))))
            return;
        auto table = *reinterpret_cast<void***>(device);
        if (table != pHookedTable)
        {
            pHookedTable = table;
            nAnisotropy = static_cast<UINT>(anisotropy);
            CreateSamplerState = reinterpret_cast<CreateSamplerStateFn>(table[CreateSamplerStateIndex]);
            injector::WriteMemory(&table[CreateSamplerStateIndex], reinterpret_cast<void*>(OnCreateSamplerState), true);
        }
        device->Release();
    }
}

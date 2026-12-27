#include "stdafx.h"
#include "FixSettings.hpp"
#include <d3d11.h>

import Engine;

namespace Filtering
{
    UINT anisotropy{};

    void CreateSamplerState(SafetyHookContext& ctx)
    {
        auto& desc = *reinterpret_cast<D3D11_SAMPLER_DESC*>(ctx.rdx);
        if (desc.MipLODBias != 0.0f)
            return;

        if (desc.Filter == D3D11_FILTER_ANISOTROPIC)
            desc.MaxAnisotropy = std::max(desc.MaxAnisotropy, anisotropy);
    }
}

class FilteringInit
{
public:
    FilteringInit()
    {
        WFP::onInitEventAsync() += []()
        {
            Filtering::anisotropy = FixSettings().Int("GRAPHICS.AnisotropicFiltering");
            if (!Filtering::anisotropy)
                return;

            auto create = Engine::Pattern("FF 90 B8 00 00 00 89 C1 89 C3 E8 ? ? ? ? 4C 8D 05");
            static auto hook = safetyhook::create_mid(create.get_first(), Filtering::CreateSamplerState);
        };
    }
} FilteringInit;

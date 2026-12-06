module;

#include <stdafx.h>
#include "common.h"
#include "Shared/RWGTA/SkyDither.hpp"

export module Sky;

import Skeleton;

// The gradient of CClouds::RenderBackground
static injector::hook_back<void(__cdecl*)(const CRect*, const CRGBA*, const CRGBA*, const CRGBA*, const CRGBA*)> hbDrawGradient;
static void __cdecl DrawGradient(const CRect* rect, const CRGBA* bottomLeft, const CRGBA* bottomRight, const CRGBA* topLeft, const CRGBA* topRight)
{
    IDirect3DDevice9* device = nullptr;
    if (SUCCEEDED((*pD3D8Device)->QueryInterface(__uuidof(IDirect3DDevice9), reinterpret_cast<void**>(&device))))
    {
        const auto vertex = [](float x, float y, const CRGBA* c)
        {
            return RWGTA::SkyDither::Vertex{ x, y, 0.0f, D3DCOLOR_XRGB(c->r, c->g, c->b) };
        };
        const bool drawn = RWGTA::SkyDither::DrawScreenQuad(device,
        { {
            vertex(rect->left, rect->top, topLeft), vertex(rect->right, rect->top, topRight),
            vertex(rect->left, rect->bottom, bottomLeft), vertex(rect->right, rect->bottom, bottomRight)
        } });
        device->Release();
        if (drawn)
            return;
    }
    hbDrawGradient.fun(rect, bottomLeft, bottomRight, topLeft, topRight);
}

class Sky
{
public:
    Sky()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("E8 ? ? ? ? 83 C4 14 D9 05 ? ? ? ? D8 1D");
            hbDrawGradient.fun = injector::MakeCALL(pattern.get_first(), DrawGradient, true).get();

            WFP::onBeforeReset() += []()
            {
                RWGTA::SkyDither::Release();
            };
        };
    }
} Sky;

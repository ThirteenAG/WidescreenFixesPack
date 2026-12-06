module;

#include <stdafx.h>
#include "common.h"
#include "Shared/RWGTA/SkyDither.hpp"

export module Sky;

import Skeleton;

// The gradient of CClouds::RenderBackground, tilted with the camera
static injector::hook_back<void(__cdecl*)(float, float, float, float, float, float, float, float, const CRGBA*, const CRGBA*, const CRGBA*, const CRGBA*)> hbDrawGradient;
static void __cdecl DrawGradient(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
    const CRGBA* topLeft, const CRGBA* topRight, const CRGBA* bottomLeft, const CRGBA* bottomRight)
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
            vertex(x1, y1, topLeft), vertex(x2, y2, topRight), vertex(x3, y3, bottomLeft), vertex(x4, y4, bottomRight)
        } });
        device->Release();
        if (drawn)
            return;
    }
    hbDrawGradient.fun(x1, y1, x2, y2, x3, y3, x4, y4, topLeft, topRight, bottomLeft, bottomRight);
}

class Sky
{
public:
    Sky()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("E8 ? ? ? ? D9 EE D9 EE D9 05 ? ? ? ? D8 25 ? ? ? ? 8A 44 24 30");
            hbDrawGradient.fun = injector::MakeCALL(pattern.get_first(), DrawGradient, true).get();

            WFP::onBeforeReset() += []()
            {
                RWGTA::SkyDither::Release();
            };
        };
    }
} Sky;

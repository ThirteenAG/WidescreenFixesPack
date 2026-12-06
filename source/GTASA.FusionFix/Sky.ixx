module;

#include <stdafx.h>
#include "common.h"
#include "Shared/RWGTA/SkyDither.hpp"

export module Sky;

import Skeleton;

// RwIm3DVertex
struct SkyVertex
{
    float position[3];
    float normal[3];
    D3DCOLOR colour;
    float u, v;
};

static GameRef<uint32_t> vertexCount;
static GameRef<uint32_t> indexCount;
static SkyVertex* vertices = nullptr;
static uint16_t* indices = nullptr;

static D3DMATRIX Multiply(const D3DMATRIX& a, const D3DMATRIX& b)
{
    D3DMATRIX result{};
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            for (int i = 0; i < 4; ++i)
                result.m[row][column] += a.m[row][i] * b.m[i][column];
    return result;
}

// CBrightLights::RenderOutGeometryBuffer at the end of CClouds::RenderSkyPolys: the sky's quads are in the buffer
static injector::hook_back<void(__cdecl*)()> hbRenderSkyBuffer;
static void __cdecl RenderSkyBuffer()
{
    static std::vector<RWGTA::SkyDither::Vertex> triangles;
    triangles.clear();
    for (uint32_t i = 0; i < *indexCount; ++i)
    {
        const auto& v = vertices[indices[i]];
        triangles.push_back({ v.position[0], v.position[1], v.position[2], v.colour });
    }

    D3DMATRIX view{}, projection{};
    auto device = *pD3D9Device;
    device->GetTransform(D3DTS_VIEW, &view);
    device->GetTransform(D3DTS_PROJECTION, &projection);
    if (!RWGTA::SkyDither::Draw(device, triangles, Multiply(view, projection)))
        return hbRenderSkyBuffer.fun();

    vertexCount = 0;
    indexCount = 0;
}

class Sky
{
public:
    Sky()
    {
        WFP::onGameInitEvent() += []()
        {
            auto pattern = hook::pattern("83 C4 48 5F 5E 5D 5B 83 C4 64 E9");
            auto render = injector::GetBranchDestination(pattern.get_first(10)).as_int();
            hbRenderSkyBuffer.fun = injector::MakeJMP(pattern.get_first(10), RenderSkyBuffer, true).get();

            indexCount.SetAddress(*reinterpret_cast<uint32_t**>(render + 0x01));
            vertexCount.SetAddress(*reinterpret_cast<uint32_t**>(render + 0x0F));
            vertices = *reinterpret_cast<SkyVertex**>(render + 0x19);
            indices = *reinterpret_cast<uint16_t**>(render + 0x31);

            WFP::onBeforeReset() += []()
            {
                RWGTA::SkyDither::Release();
            };
        };
    }
} Sky;

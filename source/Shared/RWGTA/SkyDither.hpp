#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <utility>
#include <d3d9.h>

// The sky's gradient spans few 8-bit steps over half the screen, which shows as wide bands. This draws the same
// polygons with a pixel shader that spreads each step over the pixels around it.
namespace RWGTA::SkyDither
{
    struct Vertex
    {
        float x, y, z;
        D3DCOLOR colour;
    };

    struct State
    {
        IDirect3DDevice9* device = nullptr;
        IDirect3DVertexShader9* vertexShader = nullptr;
        IDirect3DPixelShader9* pixelShader = nullptr;
    };

    inline State& Get()
    {
        static State state;
        return state;
    }

    inline const DWORD* ShaderCode(int id)
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ShaderCode), &module);
        return static_cast<const DWORD*>(LockResource(LoadResource(module, FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA))));
    }

    // Before a device reset: the shaders would keep the device alive when the game makes a new one
    inline void Release()
    {
        auto& s = Get();
        if (s.vertexShader)
            s.vertexShader->Release();
        if (s.pixelShader)
            s.pixelShader->Release();
        s = {};
    }

    // Shader model 3 is missing on the oldest cards: the caller then draws the game's own gradient
    inline bool Prepare(IDirect3DDevice9* device)
    {
        auto& s = Get();
        if (s.device != device)
        {
            Release();
            s.device = device;
            if (FAILED(device->CreateVertexShader(ShaderCode(IDR_SKYDITHER_VS), &s.vertexShader)) ||
                FAILED(device->CreatePixelShader(ShaderCode(IDR_SKYDITHER_PS), &s.pixelShader)))
            {
                Release();
                s.device = device;
            }
        }
        return s.pixelShader != nullptr;
    }

    // Opaque triangles behind everything else, without depth. The transform goes from the vertices to clip space.
    inline bool Draw(IDirect3DDevice9* device, std::span<const Vertex> triangles, const D3DMATRIX& transform)
    {
        if (!Prepare(device))
            return false;

        static constexpr std::pair<D3DRENDERSTATETYPE, DWORD> states[] =
        {
            { D3DRS_ZENABLE, D3DZB_FALSE },
            { D3DRS_ZWRITEENABLE, FALSE },
            { D3DRS_ALPHABLENDENABLE, FALSE },
            { D3DRS_ALPHATESTENABLE, FALSE },
            { D3DRS_FOGENABLE, FALSE },
            { D3DRS_STENCILENABLE, FALSE },
            { D3DRS_CULLMODE, D3DCULL_NONE },
            { D3DRS_SHADEMODE, D3DSHADE_GOURAUD },
        };
        std::array<DWORD, std::size(states)> oldStates{};
        for (size_t i = 0; i < std::size(states); ++i)
        {
            device->GetRenderState(states[i].first, &oldStates[i]);
            device->SetRenderState(states[i].first, states[i].second);
        }

        IDirect3DVertexShader9* oldVertexShader = nullptr;
        IDirect3DPixelShader9* oldPixelShader = nullptr;
        IDirect3DVertexDeclaration9* oldDeclaration = nullptr;
        IDirect3DVertexBuffer9* oldStream = nullptr;
        UINT oldOffset = 0, oldStride = 0;
        DWORD oldFVF = 0;
        std::array<float, 16> oldConstants{};
        device->GetVertexShader(&oldVertexShader);
        device->GetPixelShader(&oldPixelShader);
        device->GetVertexDeclaration(&oldDeclaration);
        device->GetFVF(&oldFVF);
        device->GetStreamSource(0, &oldStream, &oldOffset, &oldStride);
        device->GetVertexShaderConstantF(0, oldConstants.data(), 4);

        // The shader's matrix registers hold columns
        std::array<float, 16> constants{};
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < 4; ++column)
                constants[column * 4 + row] = transform.m[row][column];

        device->SetFVF(D3DFVF_XYZ | D3DFVF_DIFFUSE);
        device->SetVertexShader(Get().vertexShader);
        device->SetPixelShader(Get().pixelShader);
        device->SetVertexShaderConstantF(0, constants.data(), 4);
        device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, static_cast<UINT>(triangles.size() / 3), triangles.data(), sizeof(Vertex));

        device->SetVertexShaderConstantF(0, oldConstants.data(), 4);
        device->SetStreamSource(0, oldStream, oldOffset, oldStride);
        if (oldFVF)
            device->SetFVF(oldFVF);
        else
            device->SetVertexDeclaration(oldDeclaration);
        device->SetVertexShader(oldVertexShader);
        device->SetPixelShader(oldPixelShader);
        for (size_t i = 0; i < std::size(states); ++i)
            device->SetRenderState(states[i].first, oldStates[i]);

        if (oldVertexShader)
            oldVertexShader->Release();
        if (oldPixelShader)
            oldPixelShader->Release();
        if (oldDeclaration)
            oldDeclaration->Release();
        if (oldStream)
            oldStream->Release();
        return true;
    }

    // A quad in screen pixels: top left, top right, bottom left, bottom right
    inline bool DrawScreenQuad(IDirect3DDevice9* device, const std::array<Vertex, 4>& quad)
    {
        D3DVIEWPORT9 viewport{};
        if (FAILED(device->GetViewport(&viewport)) || !viewport.Width || !viewport.Height)
            return false;

        D3DMATRIX transform{};
        transform._11 = 2.0f / viewport.Width;
        transform._22 = -2.0f / viewport.Height;
        transform._33 = 1.0f;
        transform._41 = -1.0f - viewport.X * transform._11;
        transform._42 = 1.0f - viewport.Y * transform._22;
        transform._44 = 1.0f;
        const std::array<Vertex, 6> triangles{ quad[0], quad[1], quad[2], quad[2], quad[1], quad[3] };
        return Draw(device, triangles, transform);
    }
}

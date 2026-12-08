module;

#include <stdafx.h>
#include <d3d9.h>
#include <wrl/client.h>

export module SunShaftsPass;

using Microsoft::WRL::ComPtr;

// What the pass needs to know about a frame. Nothing here depends on the game.
export struct SunShaftsFrame
{
    IDirect3DTexture9* scene;       // a render target with colours stored as x / (1 + x); the shafts are added to it
    IDirect3DTexture9* depth;       // the sky is 1
    float sun[3];                   // unit vector to the sun, in the world
    const float* viewProjection;    // row vectors: clip = world * matrix
    float colour[3];                // of the shafts, with their strength
};

// Direct3D 9 sun shafts in four draws: the bright sky around the sun, two passes that spread it away from the sun and
// the blend over the scene. The first three are at half the resolution.
export class SunShaftsPass
{
    static constexpr int Samples = 24;              // the same as in SunShaftsRaysPS.hlsl
    static constexpr float Length = 0.95f;          // how far towards the sun a pixel gathers light
    static constexpr float Decay = 0.96f;
    static constexpr float InnerAngle = 1.0f;       // degrees around the sun with full light
    static constexpr float OuterAngle = 5.0f;       // and where it ends

    struct Target
    {
        ComPtr<IDirect3DTexture9> texture;
        ComPtr<IDirect3DSurface9> surface;
    };

    ComPtr<IDirect3DVertexShader9> vertexShader;
    ComPtr<IDirect3DPixelShader9> maskShader;
    ComPtr<IDirect3DPixelShader9> raysShader;
    ComPtr<IDirect3DPixelShader9> compositeShader;
    ComPtr<IDirect3DStateBlock9> states;
    Target targets[2];
    UINT width = 0;
    UINT height = 0;
    bool created = false;

    static const DWORD* ShaderCode(int id)
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ShaderCode), &module);
        return static_cast<const DWORD*>(LockResource(LoadResource(module, FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA))));
    }

    bool Create(IDirect3DDevice9* device)
    {
        if (FAILED(device->CreateVertexShader(ShaderCode(IDR_SUNSHAFTS_VS), &vertexShader)) ||
            FAILED(device->CreatePixelShader(ShaderCode(IDR_SUNSHAFTS_MASK_PS), &maskShader)) ||
            FAILED(device->CreatePixelShader(ShaderCode(IDR_SUNSHAFTS_RAYS_PS), &raysShader)) ||
            FAILED(device->CreatePixelShader(ShaderCode(IDR_SUNSHAFTS_COMPOSITE_PS), &compositeShader)) ||
            FAILED(device->CreateStateBlock(D3DSBT_ALL, &states)))
            return false;
        for (auto& target : targets)
        {
            if (FAILED(device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, &target.texture, nullptr)) ||
                FAILED(target.texture->GetSurfaceLevel(0, &target.surface)))
                return false;
        }
        return true;
    }

    static void Draw(IDirect3DDevice9* device, IDirect3DSurface9* surface, IDirect3DPixelShader9* shader, UINT targetWidth, UINT targetHeight)
    {
        device->SetRenderTarget(0, surface);
        device->SetPixelShader(shader);
        // Direct3D 9 pixels are half a pixel off the texels
        const float x = 1.0f / targetWidth;
        const float y = 1.0f / targetHeight;
        const float quad[4][5] =
        {
            { -1.0f - x,  1.0f + y, 0.5f, 0.0f, 0.0f },
            {  1.0f - x,  1.0f + y, 0.5f, 1.0f, 0.0f },
            { -1.0f - x, -1.0f + y, 0.5f, 0.0f, 1.0f },
            {  1.0f - x, -1.0f + y, 0.5f, 1.0f, 1.0f },
        };
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
    }

public:
    // Before a device reset, and when the shafts are switched off
    void Release()
    {
        if (created)
            *this = {};
    }

    void Render(IDirect3DDevice9* device, const SunShaftsFrame& frame)
    {
        // The sun in clip space, and how much the projection scales each axis
        const float* m = frame.viewProjection;
        auto column = [&](int i) { return frame.sun[0] * m[i] + frame.sun[1] * m[4 + i] + frame.sun[2] * m[8 + i]; };
        auto scale = [&](int i) { return std::sqrt(m[i] * m[i] + m[4 + i] * m[4 + i] + m[8 + i] * m[8 + i]); };
        const float clipX = column(0), clipY = column(1), clipW = column(3);
        const float scaleX = scale(0), scaleY = scale(1);

        // Nothing to draw when no light around the sun is on the picture
        constexpr float radians = 3.14159265f / 180.0f;
        static const float reach = 2.0f * std::tan(OuterAngle * radians);
        if (clipW < 0.1f || std::abs(clipX) > clipW + reach * scaleX || std::abs(clipY) > clipW + reach * scaleY)
            return;

        D3DSURFACE_DESC scene{};
        frame.scene->GetLevelDesc(0, &scene);
        const UINT halfWidth = (std::max)(scene.Width / 2, 1u);
        const UINT halfHeight = (std::max)(scene.Height / 2, 1u);
        if (!created || width != halfWidth || height != halfHeight)
        {
            Release();
            width = halfWidth;
            height = halfHeight;
            created = true;
            if (!Create(device))
                states.Reset();
        }
        // Cards without shader model 3 or floating point targets
        if (!states)
            return;

        ComPtr<IDirect3DSurface9> oldTarget;
        ComPtr<IDirect3DSurface9> oldDepth;
        ComPtr<IDirect3DSurface9> sceneSurface;
        device->GetRenderTarget(0, &oldTarget);
        device->GetDepthStencilSurface(&oldDepth);
        frame.scene->GetSurfaceLevel(0, &sceneSurface);
        states->Capture();

        device->SetDepthStencilSurface(nullptr);
        device->SetVertexShader(vertexShader.Get());
        device->SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);
        static constexpr std::pair<D3DRENDERSTATETYPE, DWORD> renderStates[] =
        {
            { D3DRS_ZENABLE, D3DZB_FALSE },
            { D3DRS_ZWRITEENABLE, FALSE },
            { D3DRS_ALPHABLENDENABLE, FALSE },
            { D3DRS_SEPARATEALPHABLENDENABLE, FALSE },
            { D3DRS_ALPHATESTENABLE, FALSE },
            { D3DRS_STENCILENABLE, FALSE },
            { D3DRS_SCISSORTESTENABLE, FALSE },
            { D3DRS_FOGENABLE, FALSE },
            { D3DRS_CULLMODE, D3DCULL_NONE },
            { D3DRS_FILLMODE, D3DFILL_SOLID },
            { D3DRS_CLIPPLANEENABLE, 0 },
            { D3DRS_SRGBWRITEENABLE, FALSE },
            { D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA },
            { D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR },
            { D3DRS_DESTBLEND, D3DBLEND_ONE },
            { D3DRS_BLENDOP, D3DBLENDOP_ADD },
        };
        for (auto& [state, value] : renderStates)
            device->SetRenderState(state, value);
        for (DWORD sampler = 0; sampler < 2; ++sampler)
        {
            const D3DTEXTUREFILTERTYPE filter = sampler == 0 ? D3DTEXF_LINEAR : D3DTEXF_POINT;
            device->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetSamplerState(sampler, D3DSAMP_MINFILTER, filter);
            device->SetSamplerState(sampler, D3DSAMP_MAGFILTER, filter);
            device->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            device->SetSamplerState(sampler, D3DSAMP_SRGBTEXTURE, FALSE);
        }

        const float mask[3][4] =
        {
            { clipX / scaleX, clipY / scaleY, clipW, std::cos(OuterAngle * radians) },
            { 1.0f / scaleX, 1.0f / scaleY, std::cos(InnerAngle * radians), scaleY / scaleX },
            { 0.5f / scene.Width, 0.5f / scene.Height, 0.0f, 0.0f },
        };
        device->SetPixelShaderConstantF(0, mask[0], 3);
        device->SetTexture(0, frame.scene);
        device->SetTexture(1, frame.depth);
        Draw(device, targets[0].surface.Get(), maskShader.Get(), width, height);

        // The first pass fills the gaps between the samples of the second
        float rays[4] = { clipX / clipW * 0.5f + 0.5f, 0.5f - clipY / clipW * 0.5f, Length / (Samples * Samples), 1.0f };
        device->SetPixelShaderConstantF(0, rays, 1);
        device->SetTexture(0, targets[0].texture.Get());
        Draw(device, targets[1].surface.Get(), raysShader.Get(), width, height);

        rays[2] = Length / Samples;
        rays[3] = Decay;
        device->SetPixelShaderConstantF(0, rays, 1);
        device->SetTexture(0, targets[1].texture.Get());
        Draw(device, targets[0].surface.Get(), raysShader.Get(), width, height);

        const float colour[4] = { frame.colour[0], frame.colour[1], frame.colour[2] };
        device->SetPixelShaderConstantF(0, colour, 1);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        device->SetTexture(0, targets[0].texture.Get());
        Draw(device, sceneSurface.Get(), compositeShader.Get(), scene.Width, scene.Height);

        device->SetRenderTarget(0, oldTarget.Get());
        device->SetDepthStencilSurface(oldDepth.Get());
        states->Apply();
    }
};

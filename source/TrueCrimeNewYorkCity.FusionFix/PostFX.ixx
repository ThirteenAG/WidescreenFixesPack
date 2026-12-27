module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>
#include <d3dx9effect.h>
#pragma comment(lib, "D3dx9.lib")

export module PostFX;

import ComVars;
import ModelSprites;

enum PostEffect : uint32_t
{
    DistanceBlurEffect = 1u << 0,
    BloomEffect = 1u << 1,
    SMAAEffect = 1u << 2,
    ConsoleGammaEffect = 1u << 3,
};

std::atomic<uint32_t> enabledEffects{ 0 };

inline void SAFE_RELEASE(auto*& ptr)
{
    if (ptr) { ptr->Release(); ptr = nullptr; }
}

class CPostFX
{
public:
    static inline bool bInitialized = false;

    static inline IDirect3DTexture9* pBackBufferTex = nullptr;
    static inline IDirect3DSurface9* pBackBufferSurf = nullptr;

    static inline UINT nScreenWidth = 0;
    static inline UINT nScreenHeight = 0;

    static inline ID3DXEffect* pEffect = nullptr;
    struct
    {
        D3DXHANDLE InputTex2D;
        D3DXHANDLE DepthTex2D;

        D3DXHANDLE vec2ViewportSize;
        D3DXHANDLE vec4SMAARTMetrics;

        // distance blur
        D3DXHANDLE fNearPlane;
        D3DXHANDLE fFarPlane;
        D3DXHANDLE vec4Focus;
        D3DXHANDLE fBlurRadius;

        // bloom
        D3DXHANDLE fBloomIntensity;
        D3DXHANDLE fBloomThreshold;
        D3DXHANDLE fBloomSoftThreshold;
        D3DXHANDLE vec2BloomTexelSize;

        // SMAA
        D3DXHANDLE colorTex2D;
        D3DXHANDLE edgesTex2D;
        D3DXHANDLE blendTex2D;
        D3DXHANDLE areaTex2D;
        D3DXHANDLE searchTex2D;

        // techniques
        D3DXHANDLE DistanceBlurTechnique;
        D3DXHANDLE ConsoleGammaTechnique;
        D3DXHANDLE BloomTechnique;

        D3DXHANDLE SMAAEdgeDetectionTechnique;
        D3DXHANDLE SMAABlendWeightCalculationTechnique;
        D3DXHANDLE SMAAOutputPassTechnique;

        inline void GetHandles(ID3DXEffect* effect)
        {
            InputTex2D = effect->GetParameterByName(nullptr, "InputTex2D");
            DepthTex2D = effect->GetParameterByName(nullptr, "DepthTex2D");
            vec2ViewportSize = effect->GetParameterByName(nullptr, "vec2ViewportSize");
            fNearPlane = effect->GetParameterByName(nullptr, "fNearPlane");
            fFarPlane = effect->GetParameterByName(nullptr, "fFarPlane");
            vec4Focus = effect->GetParameterByName(nullptr, "vec4Focus");
            fBlurRadius = effect->GetParameterByName(nullptr, "fBlurRadius");
            fBloomIntensity = effect->GetParameterByName(nullptr, "fBloomIntensity");
            fBloomThreshold = effect->GetParameterByName(nullptr, "fBloomThreshold");
            fBloomSoftThreshold = effect->GetParameterByName(nullptr, "fBloomSoftThreshold");
            vec2BloomTexelSize = effect->GetParameterByName(nullptr, "vec2BloomTexelSize");
            colorTex2D = effect->GetParameterByName(nullptr, "colorTex2D");
            edgesTex2D = effect->GetParameterByName(nullptr, "edgesTex2D");
            blendTex2D = effect->GetParameterByName(nullptr, "blendTex2D");
            areaTex2D = effect->GetParameterByName(nullptr, "areaTex2D");
            searchTex2D = effect->GetParameterByName(nullptr, "searchTex2D");
            vec4SMAARTMetrics = effect->GetParameterByName(nullptr, "vec4SMAARTMetrics");

            DistanceBlurTechnique = effect->GetTechniqueByName("DistanceBlur");
            ConsoleGammaTechnique = effect->GetTechniqueByName("ConsoleGamma");
            BloomTechnique = effect->GetTechniqueByName("Bloom");

            SMAAEdgeDetectionTechnique = effect->GetTechniqueByName("SMAAEdgeDetection");
            SMAABlendWeightCalculationTechnique = effect->GetTechniqueByName("SMAABlendWeightCalculation");
            SMAAOutputPassTechnique = effect->GetTechniqueByName("SMAAOutputPass");
        }

    } static inline EffectHandles = {};

    static inline bool Initialize(IDirect3DDevice9* device, IDirect3DSurface9* backBuffer)
    {
        if (bInitialized)
            return true;

        D3DSURFACE_DESC desc;
        if (FAILED(backBuffer->GetDesc(&desc)))
            return false;
        nScreenWidth = desc.Width;
        nScreenHeight = desc.Height;

        if (FAILED(device->CreateTexture(desc.Width, desc.Height, 1, desc.Usage, desc.Format, desc.Pool, &pBackBufferTex, nullptr)))
            return false;
        if (FAILED(pBackBufferTex->GetSurfaceLevel(0, &pBackBufferSurf)))
        {
            SAFE_RELEASE(pBackBufferTex);
            return false;
        }

        HMODULE hModule = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&Initialize, &hModule))
        {
            SAFE_RELEASE(pBackBufferSurf);
            SAFE_RELEASE(pBackBufferTex);
            return false;
        }
        ID3DXBuffer* error = nullptr;
        HRESULT hr = D3DXCreateEffectFromResource(device, hModule, MAKEINTRESOURCE(IDR_POSTFX), nullptr, nullptr, 0, nullptr, &pEffect, &error);

        if (FAILED(hr))
        {
            if (error)
            {
                OutputDebugStringA((LPCSTR)error->GetBufferPointer());
                error->Release();
            }
            SAFE_RELEASE(pBackBufferSurf);
            SAFE_RELEASE(pBackBufferTex);
            return false;
        }
        SAFE_RELEASE(error);

        EffectHandles.GetHandles(pEffect);
        bInitialized = true;
        return true;
    }

    static inline bool UpdateBackBuffer(IDirect3DDevice9* device, IDirect3DSurface9* rt0)
    {
        return SUCCEEDED(device->StretchRect(rt0, nullptr, pBackBufferSurf, nullptr, D3DTEXF_NONE));
    }

    static inline void DrawScreenQuad(IDirect3DDevice9* device, UINT width, UINT height)
    {
        struct ScreenVertex { float x, y, z, rhw; float u, v; };
        ScreenVertex screenVertices[4] =
        {
            { -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
            { -0.5f, (float)height - 0.5f, 0.0f, 1.0f, 0.0f, 1.0f },
            { (float)width - 0.5f, -0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
            { (float)width - 0.5f, (float)height - 0.5f, 0.0f, 1.0f, 1.0f, 1.0f }
        };
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, screenVertices, sizeof(ScreenVertex));
    }

    static inline void RenderSafe(std::function<void(IDirect3DDevice9* device, IDirect3DSurface9* rt0, IDirect3DTexture9* depthTex)> cb)
    {
        IDirect3DDevice9* d3d9device = nullptr;
        if (FAILED(pD3DDevice->QueryInterface(__uuidof(IDirect3DDevice9), (void**)&d3d9device)))
            return;

        D3DVIEWPORT9 viewport{};
        if (FAILED(d3d9device->GetViewport(&viewport)))
        {
            d3d9device->Release();
            return;
        }

        IDirect3DSurface9* depthSurf = nullptr;
        IDirect3DTexture9* depthTex = nullptr;
        IDirect3DSurface9* rt0 = nullptr;
        IDirect3DVertexDeclaration9* oldDecl = nullptr;
        IDirect3DVertexBuffer9* oldVB = nullptr;
        UINT oldOffset = 0;
        UINT oldStride = 0;
        DWORD oldFVF = 0;

        d3d9device->GetFVF(&oldFVF);
        d3d9device->GetVertexDeclaration(&oldDecl);
        d3d9device->GetStreamSource(0, &oldVB, &oldOffset, &oldStride);

        d3d9device->GetDepthStencilSurface(&depthSurf);

        d3d9device->GetRenderTarget(0, &rt0);
        if (depthSurf)
            depthSurf->GetContainer(__uuidof(IDirect3DTexture9*), (void**)&depthTex);

        if (!rt0 || !Initialize(d3d9device, rt0))
        {
            SAFE_RELEASE(depthSurf);
            SAFE_RELEASE(depthTex);
            SAFE_RELEASE(d3d9device);
            SAFE_RELEASE(rt0);
            SAFE_RELEASE(oldDecl);
            SAFE_RELEASE(oldVB);
            return;
        }

        d3d9device->SetDepthStencilSurface(nullptr);
        d3d9device->SetStreamSource(0, nullptr, 0, 0);
        d3d9device->SetVertexDeclaration(nullptr);
        d3d9device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1); // fullscreen fvf

        cb(d3d9device, rt0, depthTex);

        d3d9device->SetRenderTarget(0, rt0);
        d3d9device->SetDepthStencilSurface(depthSurf);
        d3d9device->SetViewport(&viewport);

        d3d9device->SetFVF(oldFVF);
        d3d9device->SetVertexDeclaration(oldDecl);
        d3d9device->SetStreamSource(0, oldVB, oldOffset, oldStride);

        SAFE_RELEASE(depthSurf);
        SAFE_RELEASE(depthTex);
        SAFE_RELEASE(d3d9device);
        SAFE_RELEASE(rt0);
        SAFE_RELEASE(oldDecl);
        SAFE_RELEASE(oldVB);
    }

    // The console loads its brightness curve into the display, so it covers the whole picture: menus, HUD and movies too.
    // The PC version works out the same curve at startup but never uses it.
    class ConsoleGamma
    {
    public:
        static inline void Render()
        {
            RenderSafe([](IDirect3DDevice9* device, IDirect3DSurface9*, IDirect3DTexture9*)
            {
                // The game has copied its finished picture here, but its own surface is still the render target
                IDirect3DSurface9* backBuffer = nullptr;
                if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)))
                    return;
                const bool ready = UpdateBackBuffer(device, backBuffer) && SUCCEEDED(device->SetRenderTarget(0, backBuffer));
                backBuffer->Release();
                if (!ready)
                    return;

                // The game has already ended its scene
                const bool scene = SUCCEEDED(device->BeginScene());
                pEffect->SetTexture(EffectHandles.InputTex2D, pBackBufferTex);
                pEffect->SetTechnique(EffectHandles.ConsoleGammaTechnique);
                pEffect->CommitChanges();

                UINT passes;
                pEffect->Begin(&passes, 0);
                pEffect->BeginPass(0);
                DrawScreenQuad(device, nScreenWidth, nScreenHeight);
                pEffect->EndPass();
                pEffect->End();
                if (scene)
                    device->EndScene();
            });
        }
    };

    class Bloom
    {
    public:
        static inline bool bBloomInitialized = false;

        static inline UINT BloomWidth = 0;
        static inline UINT BloomHeight = 0;

        static inline IDirect3DTexture9* pBloomTex = nullptr;
        static inline IDirect3DTexture9* pBloomBlurTex = nullptr;

        static inline IDirect3DSurface9* pBloomSurface = nullptr;
        static inline IDirect3DSurface9* pBloomBlurSurface = nullptr;

        static inline float fBloomIntensity = 2.0f;
        static inline float fBloomThreshold = 0.8f;
        static inline float fBloomSoftThreshold = 0.75f;

        static bool Initialize(IDirect3DDevice9* device)
        {
            if (bBloomInitialized)
                return true;

            BloomWidth = nScreenWidth / 2;
            BloomHeight = nScreenHeight / 2;
            if (FAILED(device->CreateTexture(BloomWidth, BloomHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, &pBloomTex, nullptr)) ||
                FAILED(device->CreateTexture(BloomWidth, BloomHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, D3DPOOL_DEFAULT, &pBloomBlurTex, nullptr)) ||
                FAILED(pBloomTex->GetSurfaceLevel(0, &pBloomSurface)) ||
                FAILED(pBloomBlurTex->GetSurfaceLevel(0, &pBloomBlurSurface)))
            {
                SAFE_RELEASE(pBloomSurface);
                SAFE_RELEASE(pBloomBlurSurface);
                SAFE_RELEASE(pBloomTex);
                SAFE_RELEASE(pBloomBlurTex);
                return false;
            }
            bBloomInitialized = true;
            return true;
        }
        static void Render(bool enabled)
        {
            if (enabled)
            {
                RenderSafe([](IDirect3DDevice9* device, IDirect3DSurface9* rt0, IDirect3DTexture9* depthTex)
                {
                    if (!Initialize(device))
                        return;

                    if (!UpdateBackBuffer(device, rt0))
                        return;

                    UINT passes;
                    pEffect->SetTechnique(EffectHandles.BloomTechnique);
                    pEffect->CommitChanges();

                    pEffect->Begin(&passes, 0);
                    assert(passes == 3);
                    {
                        pEffect->BeginPass(0); // extract highlights
                        {
                            device->SetRenderTarget(0, pBloomSurface);

                            float ViewportSize[] = { (float)nScreenWidth, (float)nScreenHeight };

                            pEffect->SetFloatArray(EffectHandles.vec2ViewportSize, ViewportSize, 2);
                            pEffect->SetTexture(EffectHandles.InputTex2D, pBackBufferTex);
                            pEffect->SetFloat(EffectHandles.fBloomIntensity, fBloomIntensity);
                            pEffect->SetFloat(EffectHandles.fBloomThreshold, fBloomThreshold);
                            pEffect->SetFloat(EffectHandles.fBloomSoftThreshold, fBloomSoftThreshold);

                            pEffect->CommitChanges();

                            DrawScreenQuad(device, BloomWidth, BloomHeight);
                        }
                        pEffect->EndPass();

                        pEffect->BeginPass(1); // blur
                        {
                            constexpr size_t numBlurPasses = 4;

                            for (size_t i = 0; i < numBlurPasses; ++i)
                            {
                                device->SetRenderTarget(0, pBloomBlurSurface);

                                float blurParamsH[2] = { 1.0f / (float)BloomWidth, 0.0 };
                                pEffect->SetTexture(EffectHandles.InputTex2D, pBloomTex);
                                pEffect->SetFloatArray(EffectHandles.vec2BloomTexelSize, blurParamsH, 2);
                                pEffect->CommitChanges();

                                DrawScreenQuad(device, BloomWidth, BloomHeight);

                                device->SetRenderTarget(0, pBloomSurface);
                                float blurParamsV[2] = { 0.0f, 1.0f / (float)BloomHeight };
                                pEffect->SetTexture(EffectHandles.InputTex2D, pBloomBlurTex);
                                pEffect->SetFloatArray(EffectHandles.vec2BloomTexelSize, blurParamsV, 2);
                                pEffect->CommitChanges();


                                DrawScreenQuad(device, BloomWidth, BloomHeight);
                            }
                        }
                        pEffect->EndPass();

                        pEffect->BeginPass(2); // output
                        {
                            device->SetRenderTarget(0, rt0);
                            pEffect->SetTexture(EffectHandles.InputTex2D, pBloomTex);
                            pEffect->CommitChanges();

                            DrawScreenQuad(device, nScreenWidth, nScreenHeight);
                        }
                        pEffect->EndPass();
                    }
                    pEffect->End();
                });
            }
        }
    };

    class DistanceBlur
    {
    public:
        // The picture before the focus zone and beyond it blends into a copy at half the console's resolution
        static constexpr float ConsoleHeight = 448.0f;
        static constexpr float ConsoleRadius = 1.2f;

        static void Render(float nearZ, float farZ, float focusStart, float focusEnd, float rangeBefore, float rangeBeyond)
        {
            RenderSafe([=](IDirect3DDevice9* device, IDirect3DSurface9* rt0, IDirect3DTexture9* depthTex)
            {
                if (!depthTex)
                    return;
                if (!UpdateBackBuffer(device, rt0))
                    return;

                const float viewportSize[] = { (float)nScreenWidth, (float)nScreenHeight };
                const float focus[] = { focusStart, focusEnd, 1.0f / (std::max)(rangeBefore, 0.01f), 1.0f / (std::max)(rangeBeyond, 0.01f) };

                pEffect->SetTexture(EffectHandles.InputTex2D, pBackBufferTex);
                pEffect->SetTexture(EffectHandles.DepthTex2D, depthTex);
                pEffect->SetFloatArray(EffectHandles.vec2ViewportSize, viewportSize, 2);
                pEffect->SetFloat(EffectHandles.fNearPlane, nearZ);
                pEffect->SetFloat(EffectHandles.fFarPlane, farZ);
                pEffect->SetFloatArray(EffectHandles.vec4Focus, focus, 4);
                pEffect->SetFloat(EffectHandles.fBlurRadius, ConsoleRadius * (float)nScreenHeight / ConsoleHeight);
                pEffect->SetTechnique(EffectHandles.DistanceBlurTechnique);
                pEffect->CommitChanges();

                UINT passes;
                pEffect->Begin(&passes, 0);
                pEffect->BeginPass(0);
                DrawScreenQuad(device, nScreenWidth, nScreenHeight);
                pEffect->EndPass();
                pEffect->End();
            });
        }
    };

    class SMAA
    {
    public:
        static inline bool bAAInitialized = false;

        static inline IDirect3DTexture9* pAreaTex = {};
        static inline IDirect3DTexture9* pSearchTex = {};
        // these are to be rendered into
        static inline IDirect3DTexture9* pEdgeTex = {};
        static inline IDirect3DTexture9* pBlendTex = {};

        static inline IDirect3DSurface9* pEdgeSurface = {};
        static inline IDirect3DSurface9* pBlendSurface = {};

        static bool Initialize(IDirect3DDevice9* device)
        {
            if (bAAInitialized)
                return true;

            HMODULE module = nullptr;
            D3DXIMAGE_INFO area{}, search{};
            if (FAILED(device->CreateTexture(nScreenWidth, nScreenHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &pEdgeTex, nullptr)) ||
                FAILED(device->CreateTexture(nScreenWidth, nScreenHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &pBlendTex, nullptr)) ||
                FAILED(pEdgeTex->GetSurfaceLevel(0, &pEdgeSurface)) ||
                FAILED(pBlendTex->GetSurfaceLevel(0, &pBlendSurface)) ||
                !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&Initialize, &module) ||
                FAILED(D3DXGetImageInfoFromResource(module, MAKEINTRESOURCE(IDR_AREATEX), &area)) ||
                FAILED(D3DXGetImageInfoFromResource(module, MAKEINTRESOURCE(IDR_SEARCHTEX), &search)) ||
                FAILED(D3DXCreateTextureFromResourceEx(device, module, MAKEINTRESOURCE(IDR_AREATEX), area.Width, area.Height, 1, 0, D3DFMT_A8L8, D3DPOOL_DEFAULT, D3DX_FILTER_NONE, D3DX_FILTER_NONE, 0, &area, nullptr, &pAreaTex)) ||
                FAILED(D3DXCreateTextureFromResourceEx(device, module, MAKEINTRESOURCE(IDR_SEARCHTEX), search.Width, search.Height, 1, 0, D3DFMT_L8, D3DPOOL_DEFAULT, D3DX_FILTER_NONE, D3DX_FILTER_NONE, 0, &search, nullptr, &pSearchTex)))
            {
                SAFE_RELEASE(pEdgeSurface);
                SAFE_RELEASE(pBlendSurface);
                SAFE_RELEASE(pEdgeTex);
                SAFE_RELEASE(pBlendTex);
                SAFE_RELEASE(pAreaTex);
                SAFE_RELEASE(pSearchTex);
                return false;
            }
            bAAInitialized = true;
            return true;
        }

        static void Render(bool enabled)
        {
            if (enabled)
            {
                RenderSafe([](IDirect3DDevice9* device, IDirect3DSurface9* rt0, IDirect3DTexture9* depthTex)
                {
                    if (!Initialize(device))
                        return;
                    if (!UpdateBackBuffer(device, rt0))
                        return;

                    float ViewportSize[] = { 1.0f / (float)nScreenWidth, 1.0f / (float)nScreenHeight, (float)nScreenWidth, (float)nScreenHeight };
                    pEffect->SetFloatArray(EffectHandles.vec2ViewportSize, ViewportSize + 2, 2);
                    pEffect->SetFloatArray(EffectHandles.vec4SMAARTMetrics, ViewportSize, 4);

                    device->SetFVF(D3DFVF_XYZ | D3DFVF_TEX1);

                    D3DXVECTOR2 pixelSize = D3DXVECTOR2(1.0f / float(nScreenWidth), 1.0f / float(nScreenHeight));
                    float quad[4][5] = {
                        { -1.0f - pixelSize.x,  1.0f + pixelSize.y, 0.5f, 0.0f, 0.0f },
                        {  1.0f - pixelSize.x,  1.0f + pixelSize.y, 0.5f, 1.0f, 0.0f },
                        { -1.0f - pixelSize.x, -1.0f + pixelSize.y, 0.5f, 0.0f, 1.0f },
                        {  1.0f - pixelSize.x, -1.0f + pixelSize.y, 0.5f, 1.0f, 1.0f }
                    };


                    auto DrawAAQuad = [&]()
                    {
                        UINT passes;
                        pEffect->Begin(&passes, 0);
                        pEffect->BeginPass(0);

                        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));

                        pEffect->EndPass();
                        pEffect->End();
                    };

                    DWORD oldSRGBWrite = FALSE, oldSRGBTexture[3]{}; // three samplers: the most one of the passes uses
                    device->GetRenderState(D3DRS_SRGBWRITEENABLE, &oldSRGBWrite);
                    for (DWORD i = 0; i < std::size(oldSRGBTexture); i++)
                        device->GetSamplerState(i, D3DSAMP_SRGBTEXTURE, &oldSRGBTexture[i]);

                    // edge detection pass
                    device->SetRenderTarget(0, pEdgeSurface);
                    device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB(0, 0, 0, 0), 1.0f, 0);

                    pEffect->SetTexture(EffectHandles.colorTex2D, pBackBufferTex);
                    pEffect->SetTechnique(EffectHandles.SMAAEdgeDetectionTechnique);

                    pEffect->CommitChanges();

                    DrawAAQuad();

                    // blending weights calculations pass
                    device->SetRenderTarget(0, pBlendSurface);
                    device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB(0, 0, 0, 0), 1.0f, 0);

                    pEffect->SetTexture(EffectHandles.edgesTex2D, pEdgeTex);
                    pEffect->SetTexture(EffectHandles.areaTex2D, pAreaTex);
                    pEffect->SetTexture(EffectHandles.searchTex2D, pSearchTex);
                    pEffect->SetTechnique(EffectHandles.SMAABlendWeightCalculationTechnique);
                    pEffect->CommitChanges();

                    DrawAAQuad();

                    // output pass

                    device->SetRenderTarget(0, rt0);
                    pEffect->SetTexture(EffectHandles.colorTex2D, pBackBufferTex);
                    pEffect->SetTexture(EffectHandles.blendTex2D, pBlendTex);
                    pEffect->SetTechnique(EffectHandles.SMAAOutputPassTechnique);
                    pEffect->CommitChanges();

                    DrawAAQuad();

                    // The effect puts its states back with state blocks. The Steam overlay remembers the last sRGB states
                    // that were set directly and sets them again after it has drawn: without these calls that's the output
                    // pass's sRGB read and write, which then stay on for everything the game draws.
                    device->SetRenderState(D3DRS_SRGBWRITEENABLE, oldSRGBWrite);
                    for (DWORD i = 0; i < std::size(oldSRGBTexture); i++)
                        device->SetSamplerState(i, D3DSAMP_SRGBTEXTURE, oldSRGBTexture[i]);
                });
            }
        }
    };

    static void Release()
    {
        SAFE_RELEASE(pEffect);
        SAFE_RELEASE(pBackBufferSurf);
        SAFE_RELEASE(pBackBufferTex);
        SAFE_RELEASE(Bloom::pBloomSurface);
        SAFE_RELEASE(Bloom::pBloomBlurSurface);
        SAFE_RELEASE(Bloom::pBloomTex);
        SAFE_RELEASE(Bloom::pBloomBlurTex);
        SAFE_RELEASE(SMAA::pEdgeSurface);
        SAFE_RELEASE(SMAA::pBlendSurface);
        SAFE_RELEASE(SMAA::pEdgeTex);
        SAFE_RELEASE(SMAA::pBlendTex);
        SAFE_RELEASE(SMAA::pAreaTex);
        SAFE_RELEASE(SMAA::pSearchTex);
        bInitialized = false;
        Bloom::bBloomInitialized = false;
        SMAA::bAAInitialized = false;
    }
};

int (__cdecl* sub_52F7D0)(uint32_t data, float* arg) = nullptr;

void sub_533AA0(float* screenData)
{
    ListNode* node = g_listHead;
    ListNode* next = node ? node->next : NULL;

    if (!next)
    {
        g_currentVal = 0.0f;
        return;
    }

    for (;;)
    {
        g_currentVal = node->value;

        if (node->cb != NULL && node->cb(node->data, screenData))
        {
            return;
        }
        else
        {
            if (node->cb == sub_52F7D0)
            {
                // The console's model sprite pass follows this one; drawn before the post effects so that
                // bloom and anti-aliasing include it like the rest of the scene
                RenderModelSprites(screenData);

                const uint32_t effects = enabledEffects.load(std::memory_order_relaxed);
                CPostFX::Bloom::Render((effects & BloomEffect) != 0);
                CPostFX::SMAA::Render((effects & SMAAEffect) != 0);
            }
        }

        node = next;
        next = node->next;

        if (!next)
            break;
    }

    g_currentVal = 0.0f;
}

// The game sets the focus zone per cutscene shot, interior and time of day, and passes it to a function that is empty on PC.
// The PlayStation 2 version draws its distance blur there, after glass, particles and rain.
void __fastcall DrawDistanceBlur(void*, void*, float* screenData, float focusStart, float focusEnd, float rangeBefore, float rangeBeyond, float strength)
{
    if (strength > 0.0f && (enabledEffects.load(std::memory_order_relaxed) & DistanceBlurEffect))
        CPostFX::DistanceBlur::Render(screenData[7], screenData[8], focusStart, focusEnd, rangeBefore, rangeBeyond);
}

void InitPostFX()
{
    WFP::onBeforeReset() += []() { CPostFX::Release(); };
    // Runs right before the frame is shown
    WFP::onGameProcessEvent() += []()
    {
        if (pD3DDevice && (enabledEffects.load(std::memory_order_relaxed) & ConsoleGammaEffect))
            CPostFX::ConsoleGamma::Render();
    };
    // The effects follow their settings while the game runs, so the pass is hooked even when all of them are off;
    // each effect creates its resources the first time it's drawn. SMAA is a choice of GRAPHICS.AntiAliasing.
    const auto bind = [](const char* setting, PostEffect effect)
    {
        auto publish = [setting, effect]()
        {
            static std::mutex mutex;
            const std::lock_guard lock(mutex);
            if (FixSettings().Get(setting) == "1")
                enabledEffects.fetch_or(effect, std::memory_order_relaxed);
            else
                enabledEffects.fetch_and(~effect, std::memory_order_relaxed);
        };
        FixSettings().OnChange(setting, publish);
        publish();
    };
    bind("MISC.DistantBlur", DistanceBlurEffect);
    bind("MISC.Bloom", BloomEffect);
    bind("GRAPHICS.ConsoleGamma", ConsoleGammaEffect);
    bind("GRAPHICS.AntiAliasing", SMAAEffect);

    auto pattern = hook::pattern("A1 ? ? ? ? 56 8B 30 85 F6 57 74 ? 8B 7C 24 ? F3 0F 10 40");
    g_listHead.SetAddress(*pattern.get_first<ListNode**>(1));

    pattern = hook::pattern("0F 2F 05 ? ? ? ? 72 ? 33 C0 8B 4C 24 ? 64 89 0D ? ? ? ? 5E");
    g_currentVal.SetAddress(*pattern.get_first<float*>(3));

    pattern = hook::pattern("A1 ? ? ? ? 85 C0 74 ? 80 B8 ? ? ? ? ? 75 ? 56");
    sub_52F7D0 = (decltype(sub_52F7D0))pattern.get_first();

    pattern = hook::pattern("E8 ? ? ? ? 83 C4 04 8B CF E8 ? ? ? ? 5F");
    injector::MakeCALL(pattern.get_first(), sub_533AA0);

    pattern = hook::pattern("53 8B CE E8 ? ? ? ? 80 3D ? ? ? ? 00 0F 94 C0 50 E8");
    injector::MakeCALL(pattern.get_first(3), DrawDistanceBlur);
}

class PostFX
{
public:
    PostFX()
    {
        WFP::onInitEvent() += []()
        {
            InitPostFX();
        };
    }
} PostFX;

//53e480
//53d4a0 Dyn.Shadow / Stat.Shadow
//5384e0 Ground / Decals / Roads / Junctions
//5ac870
//538540
//53d4b0 Reflections
//538550 Cutouts
//538570 Inst
//538580 Dynamic
//538560
//52f800
//53e470
//538530 LoRes
//52f7d0
//52f820 Trans
//52f830 Particles
//52f7b0 Rain
//538590
//52f880
//52f8a0 Dof / Bloom
//5385a0
//471af0
//471b00
//5385b0
//5de410
//44fcc0
//44fcd0
//471ae0

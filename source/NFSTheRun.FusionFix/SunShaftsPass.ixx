module;

#include <stdafx.h>
#include <d3d11.h>
#include <wrl/client.h>
#include "postfx/dx11/PipelineState11.hpp"

export module SunShaftsPass;

using Microsoft::WRL::ComPtr;

// What the pass needs to know about a frame. Nothing here depends on the game.
export struct SunShaftsFrame
{
    ID3D11Texture2D* scene;         // linear colours in a floating point render target; the shafts are added to it
    ID3D11Texture2D* depth;         // R24G8, the sky is 1
    float sun[3];                   // unit vector to the sun, in the world
    float disc;                     // brightness of the sun in the scene
    const float* viewProjection;    // row vectors: clip = world * matrix
    float strength;                 // of the shafts, as a part of the sun's brightness
};

// Direct3D 11 sun shafts in four draws: the bright sky around the sun, two passes that spread it away from the sun and
// the blend over the scene. The first three are at half the resolution.
export class SunShaftsPass
{
    static constexpr int Samples = 24;              // the same as in SunShaftsRaysPS.hlsl
    static constexpr float Length = 0.95f;          // how far towards the sun a pixel gathers light
    static constexpr float Decay = 0.92f;
    static constexpr float InnerAngle = 1.0f;       // degrees around the sun with full light
    static constexpr float OuterAngle = 3.0f;       // and where it ends

    // As in SunShaftsCommon.hlsli
    struct Constants
    {
        float sun[3];
        float outerAngle;
        float tangents[2];
        float innerAngle;
        float aspectRatio;
        float sunPosition[2];
        float rayStep;
        float rayDecay;
        float halfTexel[2];
        float disc;
        float strength;
    };
    static_assert(sizeof(Constants) == 64);

    struct Target
    {
        ComPtr<ID3D11RenderTargetView> target;
        ComPtr<ID3D11ShaderResourceView> view;
    };

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11PixelShader> maskShader, raysShader, compositeShader;
    ComPtr<ID3D11Buffer> buffer;
    ComPtr<ID3D11SamplerState> linearSampler, pointSampler;
    ComPtr<ID3D11BlendState> opaque, additive;
    ComPtr<ID3D11DepthStencilState> depthStencil;
    ComPtr<ID3D11RasterizerState> rasterizer;

    // The views are of these two
    ComPtr<ID3D11Texture2D> scene, depth;
    ComPtr<ID3D11ShaderResourceView> sceneView, depthView;
    ComPtr<ID3D11RenderTargetView> sceneTarget;
    Target targets[2];
    UINT width = 0;
    UINT height = 0;

    static std::span<const std::byte> ShaderCode(int id)
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ShaderCode), &module);
        const auto info = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
        return { static_cast<const std::byte*>(LockResource(LoadResource(module, info))), SizeofResource(module, info) };
    }

    void CreateStatic()
    {
        const auto vertexCode = ShaderCode(IDR_SUNSHAFTS_VS);
        device->CreateVertexShader(vertexCode.data(), vertexCode.size(), nullptr, &vertexShader);
        auto createPixelShader = [&](int id, ComPtr<ID3D11PixelShader>& shader)
        {
            const auto code = ShaderCode(id);
            device->CreatePixelShader(code.data(), code.size(), nullptr, &shader);
        };
        createPixelShader(IDR_SUNSHAFTS_MASK_PS, maskShader);
        createPixelShader(IDR_SUNSHAFTS_RAYS_PS, raysShader);
        createPixelShader(IDR_SUNSHAFTS_COMPOSITE_PS, compositeShader);

        const CD3D11_BUFFER_DESC bufferDesc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER);
        device->CreateBuffer(&bufferDesc, nullptr, &buffer);

        CD3D11_SAMPLER_DESC sampler(D3D11_DEFAULT);
        device->CreateSamplerState(&sampler, &linearSampler);
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        device->CreateSamplerState(&sampler, &pointSampler);

        CD3D11_BLEND_DESC blend(D3D11_DEFAULT);
        device->CreateBlendState(&blend, &opaque);
        auto& target = blend.RenderTarget[0];
        target.BlendEnable = TRUE;
        target.SrcBlend = D3D11_BLEND_ONE;
        target.DestBlend = D3D11_BLEND_ONE;
        target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE;
        device->CreateBlendState(&blend, &additive);

        CD3D11_DEPTH_STENCIL_DESC depthDesc(D3D11_DEFAULT);
        depthDesc.DepthEnable = FALSE;
        device->CreateDepthStencilState(&depthDesc, &depthStencil);

        CD3D11_RASTERIZER_DESC rasterizerDesc(D3D11_DEFAULT);
        rasterizerDesc.CullMode = D3D11_CULL_NONE;
        device->CreateRasterizerState(&rasterizerDesc, &rasterizer);
    }

    void CreateViews(const SunShaftsFrame& frame)
    {
        scene = frame.scene;
        depth = frame.depth;
        D3D11_TEXTURE2D_DESC desc;
        scene->GetDesc(&desc);
        width = desc.Width;
        height = desc.Height;

        device->CreateShaderResourceView(scene.Get(), nullptr, sceneView.ReleaseAndGetAddressOf());
        device->CreateRenderTargetView(scene.Get(), nullptr, sceneTarget.ReleaseAndGetAddressOf());
        const CD3D11_SHADER_RESOURCE_VIEW_DESC depthDesc(D3D11_SRV_DIMENSION_TEXTURE2D, DXGI_FORMAT_R24_UNORM_X8_TYPELESS);
        device->CreateShaderResourceView(depth.Get(), &depthDesc, depthView.ReleaseAndGetAddressOf());

        const CD3D11_TEXTURE2D_DESC half(DXGI_FORMAT_R16G16B16A16_FLOAT, (std::max)(width / 2, 1u), (std::max)(height / 2, 1u), 1, 1,
            D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
        for (auto& target : targets)
        {
            ComPtr<ID3D11Texture2D> texture;
            device->CreateTexture2D(&half, nullptr, &texture);
            device->CreateRenderTargetView(texture.Get(), nullptr, target.target.ReleaseAndGetAddressOf());
            device->CreateShaderResourceView(texture.Get(), nullptr, target.view.ReleaseAndGetAddressOf());
        }
    }

    static void Draw(ID3D11DeviceContext* context, ID3D11RenderTargetView* output, ID3D11PixelShader* shader, ID3D11ShaderResourceView* input,
        ID3D11ShaderResourceView* depthInput = nullptr)
    {
        // The target may still be bound as the input of the draw before
        ID3D11ShaderResourceView* views[2]{};
        context->PSSetShaderResources(0, std::size(views), views);
        context->OMSetRenderTargets(1, &output, nullptr);
        views[0] = input;
        views[1] = depthInput;
        context->PSSetShaderResources(0, std::size(views), views);
        context->PSSetShader(shader, nullptr, 0);
        context->Draw(3, 0);
    }

public:
    void Render(const SunShaftsFrame& frame)
    {
        // The sun in clip space, and how much the projection scales each axis
        const float* m = frame.viewProjection;
        auto column = [&](int i) { return frame.sun[0] * m[i] + frame.sun[1] * m[4 + i] + frame.sun[2] * m[8 + i]; };
        auto scale = [&](int i) { return std::hypot(m[i], m[4 + i], m[8 + i]); };
        const float clipX = column(0), clipY = column(1), clipW = column(3);
        const float scaleX = scale(0), scaleY = scale(1);

        // Nothing to draw when no light around the sun is on the picture
        constexpr float radians = 3.14159265f / 180.0f;
        static const float reach = 2.0f * std::tan(OuterAngle * radians);
        if (frame.disc <= 0.0f || clipW < 0.1f || std::abs(clipX) > clipW + reach * scaleX || std::abs(clipY) > clipW + reach * scaleY)
            return;

        ComPtr<ID3D11Device> sceneDevice;
        frame.scene->GetDevice(&sceneDevice);
        if (device != sceneDevice)
        {
            *this = {};
            device = sceneDevice;
            CreateStatic();
        }
        if (scene.Get() != frame.scene || depth.Get() != frame.depth)
            CreateViews(frame);

        ComPtr<ID3D11DeviceContext> context;
        device->GetImmediateContext(&context);
        PipelineState11 state;
        state.Save(context.Get());

        Constants constants
        {
            .sun = { clipX / scaleX, clipY / scaleY, clipW },
            .outerAngle = std::cos(OuterAngle * radians),
            .tangents = { 1.0f / scaleX, 1.0f / scaleY },
            .innerAngle = std::cos(InnerAngle * radians),
            .aspectRatio = static_cast<float>(width) / height,
            .sunPosition = { clipX / clipW * 0.5f + 0.5f, 0.5f - clipY / clipW * 0.5f },
            // The first pass of the rays fills the gaps between the samples of the second
            .rayStep = Length / (Samples * Samples),
            .rayDecay = 1.0f,
            .halfTexel = { 0.5f / width, 0.5f / height },
            .disc = frame.disc,
            .strength = frame.strength,
        };
        context->UpdateSubresource(buffer.Get(), 0, nullptr, &constants, 0, 0);

        context->RSSetState(rasterizer.Get());
        context->OMSetDepthStencilState(depthStencil.Get(), 0);
        context->OMSetBlendState(opaque.Get(), nullptr, 0xFFFFFFFF);
        context->IASetInputLayout(nullptr);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(vertexShader.Get(), nullptr, 0);
        context->HSSetShader(nullptr, nullptr, 0);
        context->DSSetShader(nullptr, nullptr, 0);
        context->GSSetShader(nullptr, nullptr, 0);
        context->PSSetConstantBuffers(0, 1, buffer.GetAddressOf());
        ID3D11SamplerState* samplers[]{ linearSampler.Get(), pointSampler.Get() };
        context->PSSetSamplers(0, std::size(samplers), samplers);

        CD3D11_VIEWPORT viewport(0.0f, 0.0f, static_cast<float>((std::max)(width / 2, 1u)), static_cast<float>((std::max)(height / 2, 1u)));
        context->RSSetViewports(1, &viewport);
        Draw(context.Get(), targets[0].target.Get(), maskShader.Get(), sceneView.Get(), depthView.Get());
        Draw(context.Get(), targets[1].target.Get(), raysShader.Get(), targets[0].view.Get());

        constants.rayStep = Length / Samples;
        constants.rayDecay = Decay;
        context->UpdateSubresource(buffer.Get(), 0, nullptr, &constants, 0, 0);
        Draw(context.Get(), targets[0].target.Get(), raysShader.Get(), targets[1].view.Get());

        viewport = CD3D11_VIEWPORT(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
        context->RSSetViewports(1, &viewport);
        context->OMSetBlendState(additive.Get(), nullptr, 0xFFFFFFFF);
        Draw(context.Get(), sceneTarget.Get(), compositeShader.Get(), targets[0].view.Get());

        state.Restore(context.Get());
    }
};

#pragma once
#include <cstddef>
#include <iterator>
#include <d3d11.h>
#include <wrl/client.h>
#include "postfx/dx11/PipelineState11.hpp"

// SMAA for Direct3D 11 games. Projects add it with add_smaa11() in premake5.lua and smaa11.rc in their resources.
// The caller passes a plain 8-bit target that holds gamma colours, before the HUD is drawn on it.
class SMAA11
{
    template <class T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

public:
    void Render(ID3D11DeviceContext* context, ID3D11Texture2D* target)
    {
        ComPtr<ID3D11Device> targetDevice;
        target->GetDevice(&targetDevice);
        if (device != targetDevice)
        {
            *this = {};
            CreateStatic(targetDevice.Get());
            device = targetDevice;
        }

        D3D11_TEXTURE2D_DESC desc;
        target->GetDesc(&desc);
        if (desc.Width != width || desc.Height != height || desc.Format != format)
            CreateTargets(desc);

        ComPtr<ID3D11RenderTargetView> output;
        device->CreateRenderTargetView(target, nullptr, &output);

        PipelineState11 state;
        state.Save(context);

        context->CopyResource(colorTexture.Get(), target);

        const D3D11_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f };
        context->RSSetViewports(1, &viewport);
        context->RSSetState(rasterizer.Get());
        context->OMSetDepthStencilState(depthStencil.Get(), 0);
        context->OMSetBlendState(blend.Get(), nullptr, 0xFFFFFFFF);
        context->IASetInputLayout(nullptr);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->HSSetShader(nullptr, nullptr, 0);
        context->DSSetShader(nullptr, nullptr, 0);
        context->GSSetShader(nullptr, nullptr, 0);
        context->VSSetConstantBuffers(0, 1, metrics.GetAddressOf());
        context->PSSetConstantBuffers(0, 1, metrics.GetAddressOf());
        ID3D11SamplerState* samplers[]{ linearSampler.Get(), pointSampler.Get() };
        context->PSSetSamplers(0, std::size(samplers), samplers);

        // The passes skip the pixels without an edge
        const float clear[4]{};
        context->ClearRenderTargetView(edgesTarget.Get(), clear);
        context->ClearRenderTargetView(weightsTarget.Get(), clear);

        Draw(context, edgesPass, edgesTarget.Get(), { colorGammaView.Get(), nullptr, nullptr });
        Draw(context, weightsPass, weightsTarget.Get(), { edgesView.Get(), areaView.Get(), searchView.Get() });
        Draw(context, blendPass, output.Get(), { colorView.Get(), weightsView.Get(), nullptr });

        state.Restore(context);
    }

private:
    struct Pass
    {
        ComPtr<ID3D11VertexShader> vertexShader;
        ComPtr<ID3D11PixelShader> pixelShader;
    };

    struct Inputs
    {
        ID3D11ShaderResourceView* views[3];
    };

    static void Draw(ID3D11DeviceContext* context, const Pass& pass, ID3D11RenderTargetView* output, const Inputs& inputs)
    {
        // The target may still be bound as an input of the pass before
        const Inputs none{};
        context->PSSetShaderResources(0, std::size(none.views), none.views);
        context->OMSetRenderTargets(1, &output, nullptr);
        context->PSSetShaderResources(0, std::size(inputs.views), inputs.views);
        context->VSSetShader(pass.vertexShader.Get(), nullptr, 0);
        context->PSSetShader(pass.pixelShader.Get(), nullptr, 0);
        context->Draw(3, 0);
    }

    struct Resource
    {
        const std::byte* data;
        DWORD size;
    };

    static Resource Load(int id)
    {
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Load), &module);
        const auto info = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
        return { static_cast<const std::byte*>(LockResource(LoadResource(module, info))), SizeofResource(module, info) };
    }

    static Pass CreatePass(ID3D11Device* device, int vertexShader, int pixelShader)
    {
        Pass pass;
        const auto vs = Load(vertexShader);
        const auto ps = Load(pixelShader);
        device->CreateVertexShader(vs.data, vs.size, nullptr, &pass.vertexShader);
        device->CreatePixelShader(ps.data, ps.size, nullptr, &pass.pixelShader);
        return pass;
    }

    // An uncompressed .dds without mipmaps
    static ComPtr<ID3D11ShaderResourceView> CreateLookup(ID3D11Device* device, int id, DXGI_FORMAT format, UINT pixelSize)
    {
        constexpr auto headerSize = 128;
        const auto file = Load(id).data;
        const auto fileHeight = *reinterpret_cast<const UINT*>(file + 12);
        const auto fileWidth = *reinterpret_cast<const UINT*>(file + 16);

        const CD3D11_TEXTURE2D_DESC desc(format, fileWidth, fileHeight, 1, 1, D3D11_BIND_SHADER_RESOURCE, D3D11_USAGE_IMMUTABLE);
        const D3D11_SUBRESOURCE_DATA data{ file + headerSize, fileWidth * pixelSize, 0 };
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11ShaderResourceView> view;
        device->CreateTexture2D(&desc, &data, &texture);
        device->CreateShaderResourceView(texture.Get(), nullptr, &view);
        return view;
    }

    void CreateStatic(ID3D11Device* d)
    {
        edgesPass = CreatePass(d, IDR_SMAA11_EDGES_VS, IDR_SMAA11_EDGES_PS);
        weightsPass = CreatePass(d, IDR_SMAA11_WEIGHTS_VS, IDR_SMAA11_WEIGHTS_PS);
        blendPass = CreatePass(d, IDR_SMAA11_BLEND_VS, IDR_SMAA11_BLEND_PS);
        areaView = CreateLookup(d, IDR_SMAA11_AREATEX, DXGI_FORMAT_R8G8_UNORM, 2);
        searchView = CreateLookup(d, IDR_SMAA11_SEARCHTEX, DXGI_FORMAT_R8_UNORM, 1);

        CD3D11_SAMPLER_DESC sampler(D3D11_DEFAULT);
        d->CreateSamplerState(&sampler, &linearSampler);
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        d->CreateSamplerState(&sampler, &pointSampler);

        const CD3D11_BLEND_DESC blendDesc(D3D11_DEFAULT);
        d->CreateBlendState(&blendDesc, &blend);

        CD3D11_DEPTH_STENCIL_DESC depthDesc(D3D11_DEFAULT);
        depthDesc.DepthEnable = FALSE;
        d->CreateDepthStencilState(&depthDesc, &depthStencil);

        CD3D11_RASTERIZER_DESC rasterizerDesc(D3D11_DEFAULT);
        rasterizerDesc.CullMode = D3D11_CULL_NONE;
        d->CreateRasterizerState(&rasterizerDesc, &rasterizer);
    }

    ComPtr<ID3D11ShaderResourceView> CreateTarget(DXGI_FORMAT targetFormat, ComPtr<ID3D11RenderTargetView>& target)
    {
        const CD3D11_TEXTURE2D_DESC desc(targetFormat, width, height, 1, 1, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11ShaderResourceView> view;
        device->CreateTexture2D(&desc, nullptr, &texture);
        device->CreateRenderTargetView(texture.Get(), nullptr, target.ReleaseAndGetAddressOf());
        device->CreateShaderResourceView(texture.Get(), nullptr, &view);
        return view;
    }

    void CreateTargets(const D3D11_TEXTURE2D_DESC& desc)
    {
        width = desc.Width;
        height = desc.Height;
        format = desc.Format;

        // One copy of the picture, read as gamma colours for the edges and as linear ones for the blend
        const auto bgra = format == DXGI_FORMAT_B8G8R8A8_UNORM;
        const CD3D11_TEXTURE2D_DESC copy(bgra ? DXGI_FORMAT_B8G8R8A8_TYPELESS : DXGI_FORMAT_R8G8B8A8_TYPELESS, width, height, 1, 1,
            D3D11_BIND_SHADER_RESOURCE);
        device->CreateTexture2D(&copy, nullptr, colorTexture.ReleaseAndGetAddressOf());
        const CD3D11_SHADER_RESOURCE_VIEW_DESC gammaDesc(D3D11_SRV_DIMENSION_TEXTURE2D,
            bgra ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM);
        const CD3D11_SHADER_RESOURCE_VIEW_DESC linearDesc(D3D11_SRV_DIMENSION_TEXTURE2D,
            bgra ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
        device->CreateShaderResourceView(colorTexture.Get(), &gammaDesc, colorGammaView.ReleaseAndGetAddressOf());
        device->CreateShaderResourceView(colorTexture.Get(), &linearDesc, colorView.ReleaseAndGetAddressOf());

        edgesView = CreateTarget(DXGI_FORMAT_R8G8_UNORM, edgesTarget);
        weightsView = CreateTarget(DXGI_FORMAT_R8G8B8A8_UNORM, weightsTarget);

        const float values[4]{ 1.0f / width, 1.0f / height, static_cast<float>(width), static_cast<float>(height) };
        const CD3D11_BUFFER_DESC buffer(sizeof(values), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_IMMUTABLE);
        const D3D11_SUBRESOURCE_DATA data{ values, 0, 0 };
        device->CreateBuffer(&buffer, &data, metrics.ReleaseAndGetAddressOf());
    }

    ComPtr<ID3D11Device> device;
    Pass edgesPass, weightsPass, blendPass;
    ComPtr<ID3D11ShaderResourceView> areaView, searchView;
    ComPtr<ID3D11SamplerState> linearSampler, pointSampler;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11DepthStencilState> depthStencil;
    ComPtr<ID3D11RasterizerState> rasterizer;

    UINT width = 0;
    UINT height = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    ComPtr<ID3D11Buffer> metrics;
    ComPtr<ID3D11Texture2D> colorTexture;
    ComPtr<ID3D11ShaderResourceView> colorGammaView, colorView, edgesView, weightsView;
    ComPtr<ID3D11RenderTargetView> edgesTarget, weightsTarget;
};

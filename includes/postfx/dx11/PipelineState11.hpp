#pragma once
#include <iterator>
#include <d3d11.h>
#include <wrl/client.h>

// What the game had set, for the parts a full-screen pass changes: restored before its own drawing goes on
struct PipelineState11
{
    template <class T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

    ComPtr<ID3D11RenderTargetView> targets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];
    ComPtr<ID3D11DepthStencilView> depthStencilView;
    ComPtr<ID3D11BlendState> blend;
    FLOAT blendFactor[4];
    UINT sampleMask;
    ComPtr<ID3D11DepthStencilState> depthStencil;
    UINT stencilRef;
    ComPtr<ID3D11RasterizerState> rasterizer;
    UINT viewportCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    ComPtr<ID3D11InputLayout> inputLayout;
    D3D11_PRIMITIVE_TOPOLOGY topology;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11HullShader> hullShader;
    ComPtr<ID3D11DomainShader> domainShader;
    ComPtr<ID3D11GeometryShader> geometryShader;
    ComPtr<ID3D11PixelShader> pixelShader;
    ComPtr<ID3D11Buffer> vertexConstants;
    ComPtr<ID3D11Buffer> pixelConstants;
    ComPtr<ID3D11ShaderResourceView> views[3];
    ComPtr<ID3D11SamplerState> samplers[2];

    void Save(ID3D11DeviceContext* context)
    {
        context->OMGetRenderTargets(std::size(targets), targets[0].GetAddressOf(), &depthStencilView);
        context->OMGetBlendState(&blend, blendFactor, &sampleMask);
        context->OMGetDepthStencilState(&depthStencil, &stencilRef);
        context->RSGetState(&rasterizer);
        context->RSGetViewports(&viewportCount, viewports);
        context->IAGetInputLayout(&inputLayout);
        context->IAGetPrimitiveTopology(&topology);
        context->VSGetShader(&vertexShader, nullptr, nullptr);
        context->HSGetShader(&hullShader, nullptr, nullptr);
        context->DSGetShader(&domainShader, nullptr, nullptr);
        context->GSGetShader(&geometryShader, nullptr, nullptr);
        context->PSGetShader(&pixelShader, nullptr, nullptr);
        context->VSGetConstantBuffers(0, 1, &vertexConstants);
        context->PSGetConstantBuffers(0, 1, &pixelConstants);
        context->PSGetShaderResources(0, std::size(views), views[0].GetAddressOf());
        context->PSGetSamplers(0, std::size(samplers), samplers[0].GetAddressOf());
    }

    void Restore(ID3D11DeviceContext* context)
    {
        context->OMSetRenderTargets(std::size(targets), targets[0].GetAddressOf(), depthStencilView.Get());
        context->OMSetBlendState(blend.Get(), blendFactor, sampleMask);
        context->OMSetDepthStencilState(depthStencil.Get(), stencilRef);
        context->RSSetState(rasterizer.Get());
        context->RSSetViewports(viewportCount, viewports);
        context->IASetInputLayout(inputLayout.Get());
        context->IASetPrimitiveTopology(topology);
        context->VSSetShader(vertexShader.Get(), nullptr, 0);
        context->HSSetShader(hullShader.Get(), nullptr, 0);
        context->DSSetShader(domainShader.Get(), nullptr, 0);
        context->GSSetShader(geometryShader.Get(), nullptr, 0);
        context->PSSetShader(pixelShader.Get(), nullptr, 0);
        context->VSSetConstantBuffers(0, 1, vertexConstants.GetAddressOf());
        context->PSSetConstantBuffers(0, 1, pixelConstants.GetAddressOf());
        context->PSSetShaderResources(0, std::size(views), views[0].GetAddressOf());
        context->PSSetSamplers(0, std::size(samplers), samplers[0].GetAddressOf());
    }
};

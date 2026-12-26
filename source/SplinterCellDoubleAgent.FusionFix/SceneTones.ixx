module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>

export module SceneTones;

import ComVars;

namespace SceneTones
{
    // FRenderInterface: its methods and the scene surfaces of its device
    constexpr ptrdiff_t SetSceneRenderTarget = 0x2B8;
    constexpr ptrdiff_t GetUseHDRToneMapping = 0x40C;
    constexpr ptrdiff_t SetUseHDRToneMapping = 0x410;
    constexpr ptrdiff_t BlendToMainBuffer = 0x4D4;
    constexpr ptrdiff_t RendererInHDR = 0x1C;
    constexpr ptrdiff_t RendererDevice = 0x304;
    constexpr ptrdiff_t DeviceSceneSurface = 0x59F4;
    constexpr ptrdiff_t DevicePictureCopy = 0x5A68;
    constexpr ptrdiff_t DeviceHDRSurface = 0x5C4C;

    // FLevelSceneNode
    constexpr ptrdiff_t SceneViewport = 0x4;
    constexpr ptrdiff_t SceneWithoutTones = 0x200;
    constexpr ptrdiff_t ViewportWidth = 0x8C;
    constexpr ptrdiff_t ViewportHeight = 0x90;

    int* pIsRenderInHDR = nullptr;
    void(__cdecl* ApplyTones)(uint8_t* scene, uint8_t* renderer) = nullptr;

    uint8_t* pPostponedDevice = nullptr;
    void* pSceneSurface = nullptr;

    template <typename... Args>
    int Call(uint8_t* renderer, ptrdiff_t method, Args... args)
    {
        const auto methods = *reinterpret_cast<uint8_t**>(renderer);
        return (*reinterpret_cast<int(__thiscall**)(uint8_t*, Args...)>(methods + method))(renderer, args...);
    }

    void SetRenderTarget(uint8_t* scene, uint8_t* renderer, bool bHDR)
    {
        *pIsRenderInHDR = bHDR;
        *reinterpret_cast<int*>(renderer + RendererInHDR) = bHDR;
        const auto viewport = *reinterpret_cast<uint8_t**>(scene + SceneViewport);
        Call<int, int, int>(renderer, SetSceneRenderTarget, *reinterpret_cast<int*>(viewport + ViewportWidth), *reinterpret_cast<int*>(viewport + ViewportHeight), 0);
    }

    void Postpone(uint8_t* scene, uint8_t* renderer)
    {
        SetRenderTarget(scene, renderer, true);

        // Glass and water bend a copy of what the scene surface holds
        pPostponedDevice = *reinterpret_cast<uint8_t**>(renderer + RendererDevice);
        pSceneSurface = std::exchange(*reinterpret_cast<void**>(pPostponedDevice + DeviceSceneSurface),
            *reinterpret_cast<void**>(pPostponedDevice + DeviceHDRSurface));
    }

    void Apply(uint8_t* scene, uint8_t* renderer)
    {
        *reinterpret_cast<void**>(pPostponedDevice + DeviceSceneSurface) = pSceneSurface;
        pPostponedDevice = nullptr;

        *pIsRenderInHDR = 0;
        ApplyTones(scene, renderer);
        SetRenderTarget(scene, renderer, false);
        Call<int>(renderer, SetUseHDRToneMapping, 0);
    }

    // The game's quad always covers the whole picture
    HRESULT __stdcall DrawMeteredArea(IDirect3DDevice9* device, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT)
    {
        struct Vertex
        {
            float x, y, z, w, u, v;
        };

        constexpr float Margin = 0.1f;

        IDirect3DVertexShader9* vertexShader = nullptr;
        IDirect3DVertexDeclaration9* declaration = nullptr;
        IDirect3DVertexBuffer9* vertices = nullptr;
        UINT offset = 0;
        UINT stride = 0;
        device->GetVertexShader(&vertexShader);
        device->GetVertexDeclaration(&declaration);
        device->GetStreamSource(0, &vertices, &offset, &stride);

        D3DVIEWPORT9 target{};
        device->GetViewport(&target);
        const float right = target.Width - 0.5f;
        const float bottom = target.Height - 0.5f;
        const Vertex quad[] =
        {
            { -0.5f, -0.5f, 0.0f, 1.0f, Margin, Margin },
            { -0.5f, bottom, 0.0f, 1.0f, Margin, 1.0f - Margin },
            { right, -0.5f, 0.0f, 1.0f, 1.0f - Margin, Margin },
            { right, bottom, 0.0f, 1.0f, 1.0f - Margin, 1.0f - Margin },
        };

        device->SetVertexShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        const HRESULT result = device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));

        device->SetVertexDeclaration(declaration);
        device->SetVertexShader(vertexShader);
        device->SetStreamSource(0, vertices, offset, stride);

        for (IUnknown* object : { static_cast<IUnknown*>(vertexShader), static_cast<IUnknown*>(declaration), static_cast<IUnknown*>(vertices) })
        {
            if (object)
                object->Release();
        }

        return result;
    }

    void __fastcall AddUnderwaterGlow(uint8_t* renderer, void*, void* blurredPicture, int withoutBlending)
    {
        const auto device = *reinterpret_cast<uint8_t**>(renderer + RendererDevice);
        const auto picture = *reinterpret_cast<uint8_t**>(device + DevicePictureCopy);
        Call(renderer, BlendToMainBuffer, *reinterpret_cast<void**>(picture + 4), withoutBlending);
        Call(renderer, BlendToMainBuffer, blurredPicture, withoutBlending);
    }
}

// The console version draws glass, smoke, clouds and particles into the scene before it is toned, the PC version on top
// of the finished picture
export void InitSceneTones()
{
    using namespace SceneTones;

    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    auto engine = GetModuleHandle(L"Engine");
    pIsRenderInHDR = reinterpret_cast<int*>(GetProcAddress(engine, "?g_IsRenderInHDR@@3HA"));

    auto pattern = hook::module_pattern(engine, "83 BF 00 02 00 00 00 75 ? 53 56 57 E8 ? ? ? ? 83 C4 0C 8B 16 C7 46 1C 00 00 00 00");
    ApplyTones = reinterpret_cast<decltype(ApplyTones)>(injector::GetBranchDestination(pattern.get_first(12)).as_int());

    static const auto TranslucentPass = reinterpret_cast<uintptr_t>(pattern.get_first(0x44));
    static auto TonesHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        const auto scene = reinterpret_cast<uint8_t*>(regs.edi);
        const auto renderer = reinterpret_cast<uint8_t*>(regs.esi);
        if (*reinterpret_cast<int*>(scene + SceneWithoutTones) || !Call(renderer, GetUseHDRToneMapping))
            return;

        Postpone(scene, renderer);
        regs.eip = TranslucentPass;
    });

    pattern = hook::module_pattern(engine, "83 BB F8 08 00 00 00 75 ? 83 BB FC 08 00 00 00 74 ? 8B ? 6A 02");
    static auto TranslucentPassEndHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
    {
        if (pPostponedDevice)
            Apply(reinterpret_cast<uint8_t*>(regs.edi), reinterpret_cast<uint8_t*>(regs.esi));
    });
}

// The console version sets the exposure by the middle of the picture and leaves out a tenth at every edge
export void InitSceneMetering()
{
    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    auto pattern = hook::module_pattern(GetModuleHandle(L"D3DDrv"), "83 87 ? 98 00 00 01 BB 02 00 00 00 01 9F ? 98 00 00 85");
    injector::MakeNOP(pattern.get_first(128), 6, true);
    injector::MakeCALL(pattern.get_first(128), SceneTones::DrawMeteredArea, true);
}

// Underwater the console version adds the picture itself at half strength before the blurred one
export void InitUnderwaterGlow()
{
    if (!FixSettings().Bool("GRAPHICS.ConsoleLighting"))
        return;

    auto pattern = hook::module_pattern(GetModuleHandle(L"D3DDrv"), "8B 06 6A 00 52 8B CE FF 90 D4 04 00 00 8B 44 24");
    injector::MakeNOP(pattern.get_first(7), 6, true);
    injector::MakeCALL(pattern.get_first(7), SceneTones::AddUnderwaterGlow, true);
}

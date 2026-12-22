module;

#include <stdafx.h>
#include <d3d11.h>
#include <wrl/client.h>
#include "FixSettings.hpp"

export module AmbientOcclusion;

import ComVars;

using Microsoft::WRL::ComPtr;

// GRAPHICS.AmbientOcclusion: the levels are set up for the engine's horizon-based ambient occlusion, but the game
// never switches it on. It is drawn before the fog, the transparent surfaces and the HUD.

namespace
{
    // Only the game's thread changes the engine's settings, and an effect that stays off is never looked up.
    std::atomic<bool> bAmbientOcclusion{ false };

    void UpdateAmbientOcclusion()
    {
        constexpr auto Type = "GlobalPostProcessSettings";
        static bool applied = false;
        const bool wanted = bAmbientOcclusion;
        if (!wanted && !applied)
            return;

        // The settings don't exist before the renderer does
        auto enable = fb::Settings::Field<bool>(Type, "DynamicAOEnable");
        if (!enable)
            return;

        if (wanted && !*enable)
        {
            // The engine's 3 steps in 7 directions miss thin gaps, and its 32 pixels wide noise shows as blotches because
            // the blur is narrower. The noise is made for the number of directions when the effect is switched on.
            *fb::Settings::Field<float>(Type, "HbaoStepCount") = 6.0f;
            *fb::Settings::Field<float>(Type, "HbaoDirCount") = 8.0f;
            *fb::Settings::Field<int>(Type, "HbaoRandomTextureWidth") = 8;
        }
        *enable = wanted;
        applied = wanted;
    }

    // The occlusion is multiplied onto the lit picture, which has the light of lamps, signs and windows in it already.
    // They got darker, and their bloom with them. The geometry pass keeps that light in a texture of its own, together
    // with the ambient light, so the last pass is drawn with a shader that finds it there and leaves it as it is.
    // The hooks are in functions that only run while the effect is on.
    struct Texture
    {
        uint8_t pad00[0x68];
        ID3D11Texture2D* resource;
    };

    class OcclusionShader
    {
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11PixelShader> shader;
        ComPtr<ID3D11Texture2D> textures[2];
        ComPtr<ID3D11ShaderResourceView> views[2];

        void CreateShader()
        {
            HMODULE module = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&UpdateAmbientOcclusion), &module);
            const auto info = FindResourceW(module, L"AMBIENTOCCLUSION_PS", RT_RCDATA);
            device->CreatePixelShader(LockResource(LoadResource(module, info)), SizeofResource(module, info), nullptr, &shader);
        }

    public:
        void Draw(ID3D11DeviceContext* context, ID3D11Texture2D* albedo, ID3D11Texture2D* light)
        {
            if (!device)
            {
                context->GetDevice(&device);
                CreateShader();
            }

            ID3D11Texture2D* const inputs[]{ albedo, light };
            for (size_t i = 0; i < std::size(inputs); ++i)
            {
                if (textures[i].Get() == inputs[i])
                    continue;
                textures[i] = inputs[i];
                device->CreateShaderResourceView(inputs[i], nullptr, views[i].ReleaseAndGetAddressOf());
            }

            // The engine's own shader and textures 0 and 1 are bound. It remembers what it has bound, so its state comes back.
            ComPtr<ID3D11PixelShader> engineShader;
            ID3D11ShaderResourceView* engineViews[2]{};
            context->PSGetShader(&engineShader, nullptr, nullptr);
            context->PSGetShaderResources(2, std::size(engineViews), engineViews);

            ID3D11ShaderResourceView* const ownViews[]{ views[0].Get(), views[1].Get() };
            context->PSSetShaderResources(2, std::size(ownViews), ownViews);
            context->PSSetShader(shader.Get(), nullptr, 0);
            context->Draw(3, 0);

            context->PSSetShader(engineShader.Get(), nullptr, 0);
            context->PSSetShaderResources(2, std::size(engineViews), engineViews);
            for (auto view : engineViews)
            {
                if (view)
                    view->Release();
            }
        }
    };

    // The renderer that draws the effect. +0x8A1C: the colours of the surfaces, +0x8A24: their light
    uintptr_t pRenderer = 0;
    bool bLastPass = false;
    uintptr_t pAfterDraw = 0;

    void BeginOcclusion(SafetyHookContext& regs)
    {
        pRenderer = regs.ebx;
    }

    // The blur is drawn twice, across into a texture of its own and down onto the picture: edi = the pass
    void BeginBlur(SafetyHookContext& regs)
    {
        bLastPass = *reinterpret_cast<const int*>(regs.edi) == 1;
    }

    // edi = the device context
    void DrawBlur(SafetyHookContext& regs)
    {
        if (!bLastPass)
            return;

        static OcclusionShader shader;
        shader.Draw(reinterpret_cast<ID3D11DeviceContext*>(regs.edi), (*reinterpret_cast<Texture* const*>(pRenderer + 0x8A1C))->resource,
            (*reinterpret_cast<Texture* const*>(pRenderer + 0x8A24))->resource);
        regs.eip = pAfterDraw;
    }
}

class AmbientOcclusion
{
public:
    AmbientOcclusion()
    {
        WFP::onInitEvent() += []()
        {
            // The occlusion replaces the picture's alpha with its own. The alpha is how sharp each pixel stays when the
            // race's speed blur is mixed in afterwards, so nothing is blurred any more. The blend factors of the alpha
            // (one and zero, the last two arguments) are swapped, which keeps the picture's.
            auto pattern = hook::pattern("33 FF 57 6A 01 57 6A 06 FF D0");
            injector::WriteMemoryRaw(pattern.get_first(2), (void*)"\x6A\x01\x57\x57", 4, true);
            pattern = hook::pattern("33 DB 53 6A 01 53 6A 06 FF D0");
            injector::WriteMemoryRaw(pattern.get_first(2), (void*)"\x6A\x01\x53\x53", 4, true);

            pattern = hook::pattern("51 8B 4B 54 E8 ? ? ? ? 80 BF CE 54 01 00 00 74");
            static auto OcclusionHook = safetyhook::create_mid(pattern.get_first(), BeginOcclusion);
            pattern = hook::pattern("8B 07 8B 8E 90 04 00 00 8B 11 48 F7 D8 1B C0 83 C0 68");
            static auto BlurPassHook = safetyhook::create_mid(pattern.get_first(), BeginBlur);
            pattern = hook::pattern("6A 30 8D 44 24 4C 50 6A 01 8B CE E8 ? ? ? ? 8B CE E8 ? ? ? ? 8B 0F 8B 51 34 53 6A 03 57 FF D2");
            pAfterDraw = reinterpret_cast<uintptr_t>(pattern.get_first(34));
            static auto BlurDrawHook = safetyhook::create_mid(pattern.get_first(23), DrawBlur);

            bAmbientOcclusion = FixSettings().Bool("GRAPHICS.AmbientOcclusion");
            FixSettings().OnChange("GRAPHICS.AmbientOcclusion", []() { bAmbientOcclusion = FixSettings().Bool("GRAPHICS.AmbientOcclusion"); });

            WFP::onGameProcessEvent() += []() { UpdateAmbientOcclusion(); };
        };
    }
} AmbientOcclusion;

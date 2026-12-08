module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <d3d9.h>

export module SunShafts;

import ComVars;
import SunShaftsPass;

namespace
{
    constexpr float Strength = 0.8f;
    constexpr float Tint = 0.5f;    // how much of the sunlight's colour they take, the rest is the sky's

    // The game's light of the time of day: the sunlight's colour, how overcast it is and where the sun in the sky is (the
    // light of the scene can come from elsewhere)
    struct TimeOfDayLighting
    {
        uint8_t unk0[32];
        bVector4 SunColour;
        uint8_t unk48[208];
        float OvercastValue;
        uint8_t unk260[60];
        bVector4 VisibleSunDirection;
    };
    static_assert(offsetof(TimeOfDayLighting, VisibleSunDirection) == 320);

    struct RenderView
    {
        int32_t ID;
        uint8_t unk4[380];
        bMatrix4 ViewProjection;
    };
    static_assert(offsetof(RenderView, ViewProjection) == 384);

    // One of the game's render targets
    struct RenderTarget
    {
        int32_t ID;
        int32_t unk4;
        IDirect3DSurface9* Surface;
        IDirect3DSurface9* DepthSurface;
        IDirect3DTexture9* Texture;
        int32_t unk14;
        int32_t Width;
        int32_t Height;
        bool Created;

        // As the game does it, which releases it before a device reset
        void Create(IDirect3DDevice9* device, const RenderTarget& size)
        {
            ID = 8;
            unk4 = 1;
            unk14 = 1;
            Width = size.Width;
            Height = size.Height;
            Created = true;
            if (FAILED(device->CreateTexture(Width, Height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R32F, D3DPOOL_DEFAULT, &Texture, nullptr)) ||
                FAILED(Texture->GetSurfaceLevel(0, &Surface)) ||
                FAILED(device->CreateDepthStencilSurface(Width, Height, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, FALSE, &DepthSurface, nullptr)))
                Release();
        }

        void Release()
        {
            auto release = [](auto*& object)
            {
                if (object)
                    object->Release();
                object = nullptr;
            };
            release(Surface);
            release(DepthSurface);
            release(Texture);
            Created = false;
        }
    };
    static_assert(sizeof(RenderTarget) == 36);

    GameRef<TimeOfDayLighting*> Lighting;
    GameRef<void*> SunTexture;      // loaded on the tracks with a sun
    GameRef<RenderView> MainView;
    GameRef<RenderTarget> DepthTarget;  // the one after it in the list is the scene's
    SunShaftsPass Pass;

    SafetyHookInline shNeedsDepthTexture = {};
}

class SunShafts
{
public:
    SunShafts()
    {
        WFP::onInitEvent() += []()
        {
            static const int* pSunShafts = &FixSettings().Int("GRAPHICS.SunShafts");

            // From the code that draws the sun: cmp SunTexture, 0 and the sun's position
            auto pattern = hook::pattern("83 3D ? ? ? ? ? 0F 84 ? ? ? ? 83 3D ? ? ? ? ? 0F 84 ? ? ? ? 8B 07 83 E8 01 0F 85 ? ? ? ? A1");
            SunTexture.SetAddress(*pattern.get_first<void**>(2));
            Lighting.SetAddress(*pattern.get_first<TimeOfDayLighting**>(38));

            // The main view, from the loop that draws the player views: mov ebp, offset
            pattern = hook::pattern("BD ? ? ? ? BB ? ? ? ? 8B FF 8B 35");
            MainView.SetAddress(*pattern.get_first<RenderView*>(1));

            // The game draws its depth texture only for motion blur and smoke, and without them it doesn't have one
            pattern = hook::pattern("8B 41 54 8B 48 18 85 C9 75 08 39 48 1C 75 03 32 C0 C3");
            shNeedsDepthTexture = safetyhook::create_inline(pattern.get_first(), static_cast<bool(__fastcall*)(void*, void*)>([](void* options, void*) -> bool
            {
                return (*pSunShafts && IsRacing() && SunTexture.get()) || shNeedsDepthTexture.unsafe_thiscall<bool>(options);
            }));

            // push offset DepthTarget, where the game starts to draw it
            pattern = hook::pattern("BB 01 00 00 00 53 68 ? ? ? ? E8 ? ? ? ? 83 C4 10 39 1D");
            DepthTarget.SetAddress(*pattern.get_first<RenderTarget*>(7));

            // Every frame, before anything is drawn: al is whether the depth texture is needed
            pattern = hook::pattern("84 C0 0F 95 C0 A2 ? ? ? ? A1 ? ? ? ? 83 F8 04");
            static auto DepthTargetHook = safetyhook::create_mid(pattern.get_first(5), [](SafetyHookContext& regs)
            {
                RenderTarget* target = &DepthTarget.get();
                const bool needed = (regs.eax & 0xFF) != 0;
                if (needed && !target->Created)
                    target->Create(**Direct3DDevice, target[1]);
                else if (!needed && target->Created)
                    target->Release();
            });

            // The scene is complete and its bloom made, the picture on the screen and the HUD follow
            pattern = hook::pattern("A1 ? ? ? ? 50 53 56 BE 01 00 00 00 56 56 E8");
            static auto PostProcessingHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (!*pSunShafts)
                {
                    Pass.Release();
                    return;
                }
                if (!IsRacing() || !SunTexture.get())
                    return;

                auto& sun = Lighting->VisibleSunDirection;
                auto& light = Lighting->SunColour;
                const float peak = (std::max)({ light.x, light.y, light.z, 0.001f });
                const float strength = Strength * std::clamp(1.0f - Lighting->OvercastValue, 0.0f, 1.0f);
                auto colour = [&](float value) { return strength * std::lerp(1.0f, value / peak, Tint); };
                Pass.Render(**Direct3DDevice,
                {
                    .scene = reinterpret_cast<IDirect3DTexture9*>(regs.esi),
                    .depth = reinterpret_cast<IDirect3DTexture9*>(regs.ebx),
                    .sun = { sun.x, sun.y, sun.z },
                    .viewProjection = &MainView->ViewProjection.v0.x,
                    .colour = { colour(light.x), colour(light.y), colour(light.z) },
                });
            });

            WFP::onBeforeReset() += []() { Pass.Release(); };
        };
    }
} SunShafts;

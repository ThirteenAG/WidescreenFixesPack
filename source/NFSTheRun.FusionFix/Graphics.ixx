module;

#include <stdafx.h>
#include <d3d11.h>
#include "FixSettings.hpp"

export module Graphics;

import ComVars;

// Engine settings the game does not offer. Shadow resolution is applied before renderer settings are cached.

namespace
{
    std::atomic<uint32_t> nAnisotropy{ 16 };
    std::atomic<uint32_t> nShadowResolution{ 0 };
    SafetyHookInline GetContainerHook;
    SafetyHookInline GetSamplerHook;

    uintptr_t __fastcall GetSampler(void* cache, void* edx, uintptr_t result, const D3D11_SAMPLER_DESC* description)
    {
        auto minimum = nAnisotropy.load();
        if (minimum && description && (static_cast<uint32_t>(description->Filter) & 0x7F) == D3D11_FILTER_ANISOTROPIC)
        {
            auto filtered = *description;
            filtered.MaxAnisotropy = std::clamp(std::max(filtered.MaxAnisotropy, minimum), 1u, 16u);
            return GetSamplerHook.unsafe_fastcall<uintptr_t>(cache, edx, result, &filtered);
        }
        return GetSamplerHook.unsafe_fastcall<uintptr_t>(cache, edx, result, description);
    }

    void ReadGraphicsSettings()
    {
        nAnisotropy = std::clamp(FixSettings().Int("GRAPHICS.AnisotropicFiltering"), 0, 16);
        nShadowResolution = std::clamp(FixSettings().Int("GRAPHICS.ShadowResolution"), 0, 8192);
    }

    template<typename T>
    void SetField(void* object, const fb::Settings::ClassInfoData* data, const char* name, T value, bool minimum = false)
    {
        for (uint8_t i = 0; i < data->fieldCount; ++i)
        {
            const auto& field = data->fields[i];
            if (field.name && std::string_view(field.name) == name)
            {
                T* target = reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(object) + field.offset);
                *target = minimum ? std::max(*target, value) : value;
                return;
            }
        }
    }

    void* __fastcall GetContainer(void* manager, void* edx, void* typeInfo)
    {
        void* object = GetContainerHook.unsafe_fastcall<void*>(manager, edx, typeInfo);
        if (!object || !typeInfo || !nAnisotropy.load())
            return object;

        auto data = *reinterpret_cast<const fb::Settings::ClassInfoData**>(typeInfo);
        if (!data || !data->name)
            return object;

        // Apply before the renderer copies these settings into its sampler caches.
        if (std::string_view(data->name) == "ShaderSystemSettings")
        {
            if (auto anisotropy = nAnisotropy.load())
                SetField(object, data, "MaxAnisotropy", anisotropy, true);
        }

        return object;
    }

    // GRAPHICS.ShadowResolution: the renderer has just copied new settings, and makes the shadow maps anew when the
    // resolution is another one than before
    // renderer +0x8984: its settings
    void SetShadowResolution(SafetyHookContext& regs)
    {
        static const int offset = fb::Settings::FieldOffset("WorldRenderSettings", "ShadowmapResolution");
        *reinterpret_cast<uint32_t*>(*reinterpret_cast<const uintptr_t*>(regs.edi + 0x8984) + offset) = nShadowResolution;
    }

    // The depth of field and the film grain are made for 720 lines: the blur takes its samples a fixed number of
    // pixels apart and a texel of the grain covers one pixel, so both get weaker as the resolution goes up.
    constexpr float EffectLines = 720.0f;

    // The three passes of the depth of field, drawn at half the resolution
    // renderer +0x46C: the target's height; blur +0x20: the directions of its samples
    void ScaleBlur(SafetyHookContext& regs)
    {
        const float scale = *reinterpret_cast<const float*>(regs.ecx + 0x46C) / (EffectLines / 2.0f);
        if (scale <= 1.0f)
            return;

        const auto directions = reinterpret_cast<float*>(*reinterpret_cast<const uintptr_t*>(regs.esp + 4) + 0x20);
        for (int i = 0; i < 12; ++i)
            directions[i] *= scale;
    }

    // The frame's last pass
    // renderer +0x48C: the view's height; frame +0x17C: the grain's texture, +0x1A0: how often it repeats on both axes
    void ScaleGrain(SafetyHookContext& regs)
    {
        const auto frame = *reinterpret_cast<const uintptr_t*>(regs.esp + 4);
        const float scale = *reinterpret_cast<const float*>(regs.ecx + 0x48C) / EffectLines;
        if (scale <= 1.0f || !*reinterpret_cast<const uintptr_t*>(frame + 0x17C))
            return;

        const auto repeat = reinterpret_cast<float*>(frame + 0x1A0);
        repeat[0] /= scale;
        repeat[1] /= scale;
    }

    // GRAPHICS.DepthOfField: the lens aperture of the view is at +0x180, and 100 or more draws the frame without depth
    // of field, as in the races. The hook is only in place while the setting is off.
    SafetyHookMid DepthOfFieldHook;
    void SkipDepthOfField(SafetyHookContext& regs)
    {
        *reinterpret_cast<float*>(*reinterpret_cast<const uintptr_t*>(regs.esp + 4) + 0x180) = 100.0f;
    }

    void ApplyDepthOfField()
    {
        (void)(FixSettings().Bool("GRAPHICS.DepthOfField") ? DepthOfFieldHook.disable() : DepthOfFieldHook.enable());
    }

    // GRAPHICS.MotionBlur: without depth of field, the picture at half the resolution is blurred with the camera's movement
    // in two passes, and the last pass mixes it in. It mixes nothing in when the blur's strength is zero, but the game draws
    // the two passes even then, since the bloom is made from their picture. The shader that makes the half resolution for
    // them (10) weighs the pixels, and the second pass takes the weights out again. With the setting off the passes are left
    // out, and the shader without weights (9) makes the picture for the bloom, which stays the same that way.
    // stack +0x6C: the blur's strength
    SafetyHookMid MotionBlurHook;
    uintptr_t pWithoutMotionBlur = 0;
    uint8_t* pHalfResolutionShader = nullptr;
    void SkipMotionBlur(SafetyHookContext& regs)
    {
        *reinterpret_cast<float*>(regs.esp + 0x6C) = 0.0f;
        regs.eip = pWithoutMotionBlur;
    }

    // The hook is only in place while the setting is off
    void ApplyMotionBlur()
    {
        const bool on = FixSettings().Bool("GRAPHICS.MotionBlur");
        injector::WriteMemory<uint8_t>(pHalfResolutionShader, on ? 10 : 9, true);
        (void)(on ? MotionBlurHook.disable() : MotionBlurHook.enable());
    }

    // GRAPHICS.AmbientOcclusion: the levels are set up for the engine's horizon-based ambient occlusion, but the game
    // never switches it on. It is drawn before the fog, the transparent surfaces and the HUD.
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
}

class Graphics
{
public:
    Graphics()
    {
        WFP::onInitEvent() += []()
        {
            ReadGraphicsSettings();
            GetContainerHook = safetyhook::create_inline(reinterpret_cast<void*>(fb::Settings::getContainer), GetContainer);

            // Include the requested filtering in the cache key, before a sampler is reused or created.
            auto pattern = hook::pattern("83 EC 08 53 8B 5C 24 14 56 8D 71 60 53 8D 44 24 0C 50 8B CE");
            GetSamplerHook = safetyhook::create_inline(pattern.get_first(), GetSampler);

            if (nShadowResolution)
            {
                pattern = hook::pattern("8B 8F 84 89 00 00 8B 89 B8 00 00 00 C7 44 24 ? 01 00 00 00");
                static auto ShadowResolutionHook = safetyhook::create_mid(pattern.get_first(), SetShadowResolution);
            }

            // The sun's shadow is pushed away from surfaces by the distance divided by this value. Scenes use 100 where
            // races use 300 or more, which lifts the shadows off the ground and off faces, so scenes get at least 300.
            pattern = hook::pattern("F3 0F 10 80 90 00 00 00 F2 0F 10 0D");
            static auto ShadowBiasHook = safetyhook::create_mid(pattern.get_first(8), [](SafetyHookContext& regs)
            {
                regs.xmm0.f32[0] = std::max(regs.xmm0.f32[0], 300.0f);
            });

            pattern = hook::pattern("55 8B EC 83 E4 F0 83 EC 74 53 56 33 DB 8B F1 8B 8E 90 04 00 00 57 8D 54 24 30 89 5C 24 30 89 5C 24 34 89 5C 24 38 89 5C 24 3C 8B 01 8B 00 52 6A 60");
            static auto BlurHook1 = safetyhook::create_mid(pattern.get_first(), ScaleBlur);
            pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC 84 00 00 00 53 56 33 C0 8B F1 8B 8E 90 04 00 00 57 89 44 24 30 89 44 24 34 89 44 24 38 89 44 24 3C 8B 01 8B 00 8D 54 24 30 52 6A 62");
            static auto BlurHook2 = safetyhook::create_mid(pattern.get_first(), ScaleBlur);
            pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC C4 00 00 00 53 56 33 DB 8B F1 8B 8E 90 04 00 00 57 8D 54 24 30 89 5C 24 30 89 5C 24 34 89 5C 24 38 89 5C 24 3C 8B 01 8B 00 52 6A 61");
            static auto BlurHook3 = safetyhook::create_mid(pattern.get_first(), ScaleBlur);

            pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC 74 01 00 00 0F 57 C0 53 56 8B 75 08 F3 0F 10 8E 54 01 00 00");
            static auto GrainHook = safetyhook::create_mid(pattern.get_first(), ScaleGrain);

            pattern = hook::pattern("55 8B EC 83 E4 F0 81 EC F4 0F 00 00 53 56 8B F1 83 BE AC 02 00 00 00");
            DepthOfFieldHook = safetyhook::create_mid(pattern.get_first(), SkipDepthOfField, SafetyHookMid::StartDisabled);
            ApplyDepthOfField();
            FixSettings().OnChange("GRAPHICS.DepthOfField", []() { ApplyDepthOfField(); });

            pattern = hook::pattern("83 EC 30 56 8B F1 8B 8E 90 04 00 00 8B 01 8B 50 04 6A 0A FF D2");
            pHalfResolutionShader = pattern.get_first<uint8_t>(18);
            // The end of the depth of field, which takes the picture at half the resolution for the bloom, and the blur after it
            pattern = hook::pattern("8B 4E 20 8B 11 8B 42 08 89 44 24 58 E9 ? ? ? ? F3 0F 10 05 ? ? ? ? 8B 4F 48 8B 96 70 02 00 00");
            pWithoutMotionBlur = reinterpret_cast<uintptr_t>(pattern.get_first());
            MotionBlurHook = safetyhook::create_mid(pattern.get_first(17), SkipMotionBlur, SafetyHookMid::StartDisabled);
            ApplyMotionBlur();
            FixSettings().OnChange("GRAPHICS.MotionBlur", []() { ApplyMotionBlur(); });

            // The occlusion is multiplied onto the picture, and replaces the picture's alpha with its own. The alpha is how
            // sharp each pixel stays when the race's speed blur is mixed in afterwards, so nothing is blurred any more. The
            // blend factors of the alpha (one and zero, the last two arguments) are swapped, which keeps the picture's.
            pattern = hook::pattern("33 FF 57 6A 01 57 6A 06 FF D0");
            injector::WriteMemoryRaw(pattern.get_first(2), (void*)"\x6A\x01\x57\x57", 4, true);
            pattern = hook::pattern("33 DB 53 6A 01 53 6A 06 FF D0");
            injector::WriteMemoryRaw(pattern.get_first(2), (void*)"\x6A\x01\x53\x53", 4, true);

            bAmbientOcclusion = FixSettings().Bool("GRAPHICS.AmbientOcclusion");
            FixSettings().OnChange("GRAPHICS.AmbientOcclusion", []() { bAmbientOcclusion = FixSettings().Bool("GRAPHICS.AmbientOcclusion"); });

            WFP::onGameProcessEvent() += []()
            {
                // Filtering takes effect from the next level
                nAnisotropy = std::clamp(FixSettings().Int("GRAPHICS.AnisotropicFiltering"), 0, 16);

                // The minimap misses parts of the road when its render target isn't cleared first
                if (auto clear = fb::Settings::Field<bool>("GameRenderSettings", "InitialClearEnable"))
                    *clear = true;

                UpdateAmbientOcclusion();
            };
        };
    }
} Graphics;

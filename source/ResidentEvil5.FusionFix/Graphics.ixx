module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Graphics;

// MAIN.ColorFilter (live): the washed-out yellow/green grade of the levels and cutscenes. A colour correction filter
// multiplies up to 16 correctors (enable byte, type, two colour vectors, 0x30 bytes each) into one matrix every frame;
// the ones that lower the saturation, by a different amount per colour, are the grade. With the setting off they are
// left out of the matrix. Gameplay uses the light manager's two filters (one per view); in a cutscene the manager
// switches those off and the cutscene brings its own. Effects with a filter of their own (flash grenades, the night
// scope) and the game's Special Settings filters (classic horror, retro, noise) keep working.

namespace
{
    constexpr int SaturationCorrector = 4;

    GameRef<uintptr_t> Lights;      // the light manager: +0x74 the filters of the two views, +0xE94 a cutscene plays
    SafetyHookMid CorrectorHook;

    bool IsGradeFilter(uintptr_t filter)
    {
        return filter == *reinterpret_cast<uintptr_t*>(Lights + 0x74) || filter == *reinterpret_cast<uintptr_t*>(Lights + 0x78)
            || *reinterpret_cast<uint8_t*>(Lights + 0xE94);
    }

    // The jump that passes over a disabled corrector; esi = the filter, edi = the corrector's type
    void SkipGrade(SafetyHookContext& regs)
    {
        constexpr uint32_t ZeroFlag = 0x40;
        if (*reinterpret_cast<int32_t*>(regs.edi) == SaturationCorrector && IsGradeFilter(regs.esi))
            regs.eflags |= ZeroFlag;
    }

    void ApplyColorFilter()
    {
        const bool off = FixSettings().Int("MAIN.ColorFilter") == 0;
        (void)(off ? CorrectorHook.enable() : CorrectorHook.disable());
    }

    // GRAPHICS.IncreaseLOD (live): every model picks one of three detail levels by its distance in the view, compared
    // with the two distances its model file gives. Each of the game's model draw paths compares the distance at one of
    // these sites (register or loaded right before); with the setting on the distance counts as the nearest, so models
    // keep the closest level at any distance.
    template <uint32_t SafetyHookContext::* Distance>
    void NearestLod(SafetyHookContext& regs)
    {
        regs.*Distance = 0x80000000u;
    }

    struct LodSite
    {
        const char* pattern;
        ptrdiff_t offset;
        void (*hook)(SafetyHookContext&);
    };
    constexpr LodSite LodSites[] =
    {
        { "8B 5C 24 44 3B 5F 04 7E 0A C7 44 24 20 04 00 00 00 EB 14 3B 1F", 4, NearestLod<&SafetyHookContext::ebx> },
        { "8B 54 24 18 3B 53 04 7E 07 B8 04 00 00 00 EB 0A 3B 13 7F", 4, NearestLod<&SafetyHookContext::edx> },
        { "8B 5C 24 18 3B 43 04 7E 07 B8 04 00 00 00 EB 10 3B 03", 4, NearestLod<&SafetyHookContext::eax> },
        { "7D 1F 3B 41 04 7E 0A C7 44 24 20 04 00 00 00 EB 14 3B 01", 2, NearestLod<&SafetyHookContext::eax> },
        { "8B 5C 24 40 3B 7B 04 7E 0B 8B 7C 24 20 B9 04 00 00 00", 4, NearestLod<&SafetyHookContext::edi> },
        { "8B 5C 24 1C 3B 5F 04 7E 0A C7 44 24 20 04 00 00 00 EB 14 3B 1F", 4, NearestLod<&SafetyHookContext::ebx> },
        { "8B 5C 24 60 3B 43 04 7E 0B 8B 44 24 20 BA 04 00 00 00", 4, NearestLod<&SafetyHookContext::eax> },
        { "7D 1F 3B 41 04 7E 0A C7 44 24 28 04 00 00 00 EB 14 3B 01", 2, NearestLod<&SafetyHookContext::eax> },
        { "8B 5C 24 14 3B 59 04 7E 0A C7 44 24 10 04 00 00 00 EB 14 3B 19", 4, NearestLod<&SafetyHookContext::ebx> },
        { "8B 5C 24 4C 3B 53 04 7E 07 BA 04 00 00 00 EB 10 3B 13", 4, NearestLod<&SafetyHookContext::edx> },
        { "7D 1F 3B 5F 04 7E 0A C7 44 24 1C 04 00 00 00 EB 14 3B 1F", 2, NearestLod<&SafetyHookContext::ebx> },
        { "8B 4C 24 0C 3B 4E 04 7E 0A 5F B8 04 00 00 00 5E C2 04 00 3B 0E", 4, NearestLod<&SafetyHookContext::ecx> },
    };
    SafetyHookMid LodHooks[std::size(LodSites)];

    // Levels written as constants, 1 being the most detailed. The Majini and similar enemies don't use the distances
    // above: twice a second the enemy manager ranks those in view by distance and only a few of the nearest get level 1
    // (the game's LOD option sets how many), the next ones 2 and the rest 4; their weapons follow them. The blood and dirt
    // on a model is drawn over the model's mesh and picks the level by distance on its own, so it has to match.
    constexpr uint8_t LodNear = 1;
    constexpr uint8_t LodMiddle = 2;
    constexpr uint8_t LodFar = 4;
    ProtectedGameRef<uint8_t> EnemyLodMiddle;
    ProtectedGameRef<uint8_t> EnemyLodFar;
    ProtectedGameRef<uint8_t> AdhesionLodMiddle;
    ProtectedGameRef<uint8_t> AdhesionLodFar;

    void ApplyLod()
    {
        const bool on = FixSettings().Int("GRAPHICS.IncreaseLOD") != 0;
        for (auto& hook : LodHooks)
            (void)(on ? hook.enable() : hook.disable());
        EnemyLodMiddle = on ? LodNear : LodMiddle;
        EnemyLodFar = on ? LodNear : LodFar;
        AdhesionLodMiddle = on ? LodNear : LodMiddle;
        AdhesionLodFar = on ? LodNear : LodFar;
    }

    // GRAPHICS.DepthOfField (live): the depth of field filter (cutscenes and some gameplay moments). Off skips its
    // draw, as the game does itself when the filter isn't set up; the hook is only in place while the setting is off.
    SafetyHookInline DofDrawHook;
    void __fastcall DofDraw(void*, void*, void*)
    {
    }

    void ApplyDof()
    {
        const bool off = FixSettings().Int("GRAPHICS.DepthOfField") == 0;
        (void)(off ? DofDrawHook.enable() : DofDrawHook.disable());
    }

    // The softness of some levels' water: after the mirrored scene or the view below the surface is drawn, its texture is
    // blurred with 9 samples per direction. The distance between the samples belongs to the level and is a part of the
    // texture's width. Where it is about one pixel at the level's own texture size it is many at larger ones, and the
    // samples show as separate copies, a grid of lines over everything with contrast. Blurs with closer samples, each
    // with a ninth of the distance of the next one, fill the gaps first, so that the level's blur keeps its strength at
    // any size. Levels whose samples are far apart at their own size too mean faint copies, not a blur, and stay so.
    constexpr int WaterBlurSamples = 9;
    constexpr float WaterBlurGap = 3.0f; // pixels between two samples that don't show yet

    struct WaterBlur
    {
        uint8_t pad00[0x18];
        bool enabled;
        uint8_t pad19[0x20 - 0x19];
        float sampleDistance;
        uint8_t pad24[0x110 - 0x24];
        float weights[WaterBlurSamples][4];
        uint8_t pad1A0[0x2C8 - 0x1A0];
        int32_t levelSize; // the level's texture size
    };

    SafetyHookInline WaterBlurHook;
    void __fastcall BlurWater(WaterBlur* water, void*, void* context, uintptr_t texture)
    {
        const float distance = water->sampleDistance;
        if (water->enabled && texture && distance * water->levelSize <= WaterBlurGap)
        {
            const float size = *reinterpret_cast<uint16_t*>(texture + 0x1C);
            float closer = distance;
            while (closer * size > WaterBlurGap)
                closer /= WaterBlurSamples;
            if (closer < distance)
            {
                float weights[WaterBlurSamples][4];
                std::memcpy(weights, water->weights, sizeof(weights));
                std::fill_n(&water->weights[0][0], WaterBlurSamples * 4, 1.0f / WaterBlurSamples);
                for (; closer < distance * 0.5f; closer *= WaterBlurSamples)
                {
                    water->sampleDistance = closer;
                    WaterBlurHook.thiscall<void>(water, context, texture);
                }
                std::memcpy(water->weights, weights, sizeof(weights));
                water->sampleDistance = distance;
            }
        }
        WaterBlurHook.thiscall<void>(water, context, texture);
    }
}

export namespace Graphics
{
    void Init()
    {
        // The window's largest client size (its maximum track size) was 4096x4096: wider or taller resolutions (5120
        // wide screens, 8K, supersampled modes) were cut down to it. Raised to the largest D3D9 render target size.
        auto pattern = hook::pattern("B8 00 10 00 00 89 4E 4C 8B C8");
        injector::WriteMemory<uint32_t>(pattern.get_first(1), 16384, true);

        pattern = hook::pattern("A1 ? ? ? ? 83 78 20 00 53 56 8B D9 57 89 5C 24 34 0F 84");
        Lights.SetAddress(*pattern.get_first<uintptr_t*>(1));
        pattern = hook::pattern("80 7F FC 00 0F 84 ? ? ? ? 83 3F 00 0F 84 ? ? ? ? 8D 44 24 70 50 8D 4F F8 E8");
        CorrectorHook = safetyhook::create_mid(pattern.get_first(4), SkipGrade, SafetyHookMid::StartDisabled);
        ApplyColorFilter();
        FixSettings().OnChange("MAIN.ColorFilter", [] { ApplyColorFilter(); });

        for (size_t i = 0; i < std::size(LodSites); ++i)
            LodHooks[i] = safetyhook::create_mid(hook::pattern(LodSites[i].pattern).get_first(LodSites[i].offset), LodSites[i].hook, SafetyHookMid::StartDisabled);
        pattern = hook::pattern("83 F8 04 7D 19 C6 84 03 38 1F 00 00 02 EB 0F 8B 06 83 F8 04 7D 08 C6 84 18 38 1F 00 00 04");
        EnemyLodMiddle.SetAddress(pattern.get_first<uint8_t>(12));
        EnemyLodFar.SetAddress(pattern.get_first<uint8_t>(29));
        pattern = hook::pattern("C7 44 24 28 04 00 00 00 EB 23 F3 0F 2A 87 F0 00 00 00 F3 0F 10 4C 24 18 0F 2F C8 C7 44 24 28 02 00 00 00");
        AdhesionLodFar.SetAddress(pattern.get_first<uint8_t>(4));
        AdhesionLodMiddle.SetAddress(pattern.get_first<uint8_t>(31));
        ApplyLod();
        FixSettings().OnChange("GRAPHICS.IncreaseLOD", [] { ApplyLod(); });

        pattern = hook::pattern("A1 ? ? ? ? 83 B8 D4 68 00 00 01 75 09 8B 44 24 04 E8");
        DofDrawHook = safetyhook::create_inline(pattern.get_first(), DofDraw, SafetyHookInline::StartDisabled);
        ApplyDof();
        FixSettings().OnChange("GRAPHICS.DepthOfField", [] { ApplyDof(); });

        // GRAPHICS.ShadowResolution: the shadow map size the game picks for its High shadow quality (1024) and the large
        // maps of cutscenes and figures; Low and Medium keep their sizes. The size is the function's argument, changed at
        // its entry: the hook's jump takes exactly the first two instructions, so a mod that patches the size
        // calculation behind them (the pattern's wildcards) can load before or after the fix.
        static const int shadowSize = FixSettings().Int("GRAPHICS.ShadowResolution");
        if (shadowSize > 1024)
        {
            pattern = hook::pattern("51 8B 44 24 08 83 C0 0F 56 ? ? ? ? ? 39 86 D4 02 00 00");
            static auto ShadowSizeHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                auto& size = *reinterpret_cast<int*>(regs.esp + 4);
                if (size >= 1024)
                    size = shadowSize;
            });
        }

        // GRAPHICS.WaterResolution: the water draws the mirrored scene and the view below the surface into square textures.
        // Their size comes from the level or cutscene (mostly 128, at most 512). Only the created textures are larger: the
        // water keeps the level's value, which it compares to decide whether to create them again. The passes read their
        // size from the texture.
        static const uintptr_t waterSize = FixSettings().Int("GRAPHICS.WaterResolution");
        if (waterSize)
        {
            pattern = hook::pattern("8B 96 C8 02 00 00 6A 01 52 52 8B C8 E8").count(2);
            auto RaiseSize = [](SafetyHookContext& regs) { regs.edx = std::max(regs.edx, waterSize); };
            static auto WaterReflectionHook = safetyhook::create_mid(pattern.get(0).get<void>(6), RaiseSize);
            static auto WaterRefractionHook = safetyhook::create_mid(pattern.get(1).get<void>(6), RaiseSize);
            pattern = hook::pattern("8B 86 C8 02 00 00 6A 00 6A 00 6A 71 6A 01 50 50");
            static auto WaterBlurTargetHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
            {
                regs.eax = std::max(regs.eax, waterSize);
            });
            pattern = hook::pattern("55 8B EC 83 E4 F8 83 EC 6C 80 79 18 00 53 56 57 89 4C 24 10 0F 84");
            WaterBlurHook = safetyhook::create_inline(pattern.get_first(), BlurWater);
        }
    }
}

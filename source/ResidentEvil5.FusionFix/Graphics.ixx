module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module Graphics;

// MAIN.ColorFilter (live): the yellow/orange grade of the levels. Every frame the area's light settings are copied into
// the colour correction filter, a list of correctors (enable byte, type, two colour vectors, 0x30 bytes each). The
// second one is the area's colour grade; with the setting off it stays disabled. The game's own Special Settings
// filters (classic horror, retro, noise) use other correctors and keep working.

namespace
{
    constexpr uint32_t GradeEnable = 0x64; // second corrector's enable byte in the filter

    SafetyHookInline CopyCorrectorsHook;
    void __fastcall CopyCorrectors(uintptr_t lightSettings, void* edx, uintptr_t filter)
    {
        static auto& colorFilter = FixSettings().Int("MAIN.ColorFilter");
        CopyCorrectorsHook.unsafe_thiscall(lightSettings, filter);
        if (filter && !colorFilter)
            *reinterpret_cast<uint8_t*>(filter + GradeEnable) = 0;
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
}

export namespace Graphics
{
    void Init()
    {
        // The window's largest client size (its maximum track size) was 4096x4096: wider or taller resolutions (5120
        // wide screens, 8K, supersampled modes) were cut down to it. Raised to the largest D3D9 render target size.
        auto pattern = hook::pattern("B8 00 10 00 00 89 4E 4C 8B C8");
        injector::WriteMemory<uint32_t>(pattern.get_first(1), 16384, true);

        pattern = hook::pattern("55 8B EC 83 E4 F0 8B 45 08 83 EC 14 85 C0 53 56 57 8B D1 0F 84 ? ? ? ? 80 7A 14 00");
        CopyCorrectorsHook = safetyhook::create_inline(pattern.get_first(), CopyCorrectors);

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

        // GRAPHICS.ShadowResolution: the shadow map size the game picks for its High shadow quality (1024); Low and
        // Medium keep their sizes
        static const int shadowSize = std::min(FixSettings().Int("GRAPHICS.ShadowResolution"), 8192);
        if (shadowSize > 1024)
        {
            pattern = hook::pattern("8B 44 24 08 83 C0 ? 56 8B F1 83 E0");
            static auto ShadowSizeHook = safetyhook::create_mid(pattern.get_first(4), [](SafetyHookContext& regs)
            {
                if (static_cast<int>(regs.eax) >= 1024)
                    regs.eax = static_cast<uint32_t>(shadowSize);
            });
        }
    }
}

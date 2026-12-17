module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <algorithm>
#include <cstring>

export module Shadows;

import ComVars;

// GRAPHICS.ShadowResolution: with the game's High shadow quality (1024), every shadow map grows by the chosen size's
// ratio to 1024, up to the chosen size: the maps of the sun and the characters (1024) get the chosen size, the lamps'
// maps (512) half of it. The renderer takes the viewports, the filter's texel offsets and the layout of a point light's
// cube faces from the map size, so the size is all that changes. Low and Medium keep their sizes.
// - Every shadow gets its size through one setter: the scene's own maps, the level and cutscene data, and the
//   scheduler, which sets some sizes again every frame (to the same larger value, so the maps aren't made again).
// - The lamps share the textures of the shadow manager, which has its own size setter. The size it then gives its
//   shadows is already the size of those textures.

namespace
{
    int32_t shadowSize = 0;
    uintptr_t managedSizeReturn = 0;
    bool readingQuality = false;

    int32_t Scale(int32_t size)
    {
        if (nShadowMapSize < 1024 || size <= 0 || size >= shadowSize)
            return size;
        return std::min(size * (shadowSize / 1024), shadowSize);
    }
}

class Shadows
{
public:
    Shadows()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("81 3D ? ? ? ? 00 01 00 00 75 06 89 9E");
            nShadowMapSize.SetAddress(*pattern.get_first<int32_t*>(2));

            shadowSize = std::clamp(FixSettings().Int("GRAPHICS.ShadowResolution"), 0, 4096);
            if (shadowSize <= 1024)
                return;

            // At startup the game reads its shadow quality as a number, but the config holds a name (LOW, MEDIUM,
            // HIGH), so the quality stays at 512 until the config's settings are applied. The menu scene's maps and
            // the lamps' textures are made before that: HIGH is read as 1, which the game turns into 1024.
            pattern = hook::pattern("6A 01 68 ? ? ? ? 68 ? ? ? ? B9 ? ? ? ? E8 ? ? ? ? 33 DB 3B C3 75 0C C7 05");
            static auto QualityReadHook = safetyhook::create_mid(pattern.get_first(17), [](SafetyHookContext&)
            {
                readingQuality = true;
            });
            pattern = hook::pattern("8D 46 08 57 50 E8 ? ? ? ? 83 C4 04 56 8B F8");
            static auto QualityValueHook = safetyhook::create_mid(pattern.get_first(10), [](SafetyHookContext& regs)
            {
                if (!readingQuality)
                    return;
                readingQuality = false;
                if (std::strcmp(reinterpret_cast<const char*>(regs.esi + 8), "HIGH") == 0)
                    regs.eax = 1;
            });

            // The shadow manager gives its shadows the size of their shared textures
            pattern = hook::pattern("50 8B CE E8 ? ? ? ? 8D 4C 24 0C E8 ? ? ? ? 39 46 78");
            managedSizeReturn = (uintptr_t)pattern.get_first(8);

            pattern = hook::pattern("8B 44 24 04 83 C0 1F 56 8B F1 83 E0 E0 39 86 84 00 00 00");
            static auto ShadowSizeHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                if (*reinterpret_cast<uintptr_t*>(regs.esp) == managedSizeReturn)
                    return;
                auto& size = *reinterpret_cast<int32_t*>(regs.esp + 4);
                size = Scale(size);
            });

            // The size a shadow starts with, which some keep
            auto DefaultSize = [](SafetyHookContext& regs)
            {
                auto& size = *reinterpret_cast<int32_t*>(regs.esi + 0x84);
                size = Scale(size);
            };
            pattern = hook::pattern("89 5E 7C C7 86 84 00 00 00 00 02 00 00");
            static auto DefaultSizeHook = safetyhook::create_mid(pattern.get_first(13), DefaultSize);
            pattern = hook::pattern("C7 46 78 01 00 00 00 C7 86 84 00 00 00 00 02 00 00");
            static auto PointDefaultSizeHook = safetyhook::create_mid(pattern.get_first(17), DefaultSize);

            pattern = hook::pattern("8B 44 24 04 83 C0 1F 56 8B F1 83 E0 E0 3B 46 10 74 0F");
            static auto ManagerSizeHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                auto& size = *reinterpret_cast<int32_t*>(regs.esp + 4);
                size = Scale(size);
            });
        };
    }
} Shadows;

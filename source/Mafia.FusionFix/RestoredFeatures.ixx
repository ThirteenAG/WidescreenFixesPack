module;

#include <stdafx.h>
#include "FixSettings.hpp"
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string_view>

export module RestoredFeatures;

import ComVars;

namespace RestoredFeatures
{
    template<class T> T& Field(uintptr_t object, size_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    template<class Fn> Fn Virtual(void* object, size_t offset)
    {
        return reinterpret_cast<Fn>((*reinterpret_cast<uintptr_t**>(object))[offset / sizeof(uintptr_t)]);
    }

    export void InitEyeAnimations()
    {
        if (!FixSettings().Bool("GRAPHICS.RestoreEyeAnimations"))
            return;

        // The gaze code survives the patch. A8.dta instead replaces the moving
        // eye meshes with single triangles and paints static eyes on the face.
        // This affects 29 models: 56 eye meshes collapse to triangles, and the
        // two in Paulie's corpse model disappear. Restore complete A2 models,
        // including their other original geometry and material details.
        // Skip only those A8 models, letting rw_data open their A2 originals.
        // Keep native archive decoding, file handles, timestamps and loose mods.
        auto pattern = find_module_pattern(GetModuleHandleW(L"rw_data.dll"),
            "8B 84 2E 18 01 00 00 85 C0 0F 84 ? ? ? ? 8B 8C 2E 1C 01 00 00");
        static SafetyHookMid hook = safetyhook::create_mid(pattern.get_first(7), [](SafetyHookContext& regs)
        {
            auto archive = regs.ebp + regs.esi;
            // Identify the patch archive by its two native decryption keys.
            if (Field<uint32_t>(archive, 8) != 0x5324ACE5 || Field<uint32_t>(archive, 12) != 0xD8DD8FAC)
                return;
            std::string_view name(reinterpret_cast<const char*>(regs.esp + 0x1D8)); // native uppercase path
            static constexpr std::string_view models[] = {
                "MODELS\\FRANKHIGH.4DS", "MODELS\\MORELLOHIGH.4DS", "MODELS\\NORMANHIGH.4DS",
                "MODELS\\PAULIECORPSE.4DS", "MODELS\\PAULIECTHIGH.4DS", "MODELS\\PAULIEHIGH.4DS", "MODELS\\PAULIEHIGHBLOOD.4DS",
                "MODELS\\RALPHHIGH.4DS", "MODELS\\SALIERIHIGH.4DS", "MODELS\\SALIERIHIGH2.4DS",
                "MODELS\\SAMHIGH.4DS", "MODELS\\SAMHIGHBLOOD1.4DS", "MODELS\\SAMHIGHBLOOD2.4DS",
                "MODELS\\SAMHIGHBLOOD3.4DS", "MODELS\\SAMHIGHBLOOD4.4DS", "MODELS\\SARAH2.4DS",
                "MODELS\\SARAH2HIGH.4DS", "MODELS\\SARAH2HIGHNAHA.4DS", "MODELS\\TOMMYDELNIKHIGH.4DS",
                "MODELS\\TOMMYHIGH.4DS", "MODELS\\TOMMYHIGHBLOOD.4DS", "MODELS\\TOMMYHIGHCOATHAT.4DS",
                "MODELS\\TOMMYHIGHHAT.4DS", "MODELS\\TOMMYNAHAC.4DS", "MODELS\\TOMMYOLD.4DS",
                "MODELS\\TOMMYOLDBLOOD.4DS", "MODELS\\TOMMYRUKAV.4DS", "MODELS\\TOMMYTAXIDRIVERHIGH.4DS",
                "MODELS\\VINCENZOHIGH.4DS"
            };
            if (std::find(std::begin(models), std::end(models), name) == std::end(models))
                return;

            // Fall back to the patched model if its original archive entry is
            // missing. The table's hash and final 16 path bytes are rw_data's
            // own lookup keys. Only search archives after the current one.
            uint32_t count = Field<uint32_t>(regs.esp, 0x28);
            uint32_t hash = Field<uint32_t>(regs.esp, 0x24);
            auto suffix = name.substr(name.size() > 16 ? name.size() - 16 : 0);
            for (uint32_t i = regs.edi + 1; i < count; ++i)
            {
                auto original = regs.ebp + i * 296;
                if (Field<uint32_t>(original, 8) != 0x2D5085D4 || Field<uint32_t>(original, 12) != 0x82A1C97B)
                    continue;
                auto begin = Field<uintptr_t>(original, 280);
                auto end = Field<uintptr_t>(original, 284);
                for (auto entry = begin; entry && entry < end; entry += 28)
                {
                    if (Field<uint32_t>(entry, 0) == hash &&
                        std::string_view(reinterpret_cast<const char*>(entry + 12), suffix.size()) == suffix)
                    {
                        regs.eax = 0; // native empty-table branch advances to the next archive
                        return;
                    }
                }
            }
        });
    }

    // Bullet marks and other projected decals are reused. One that needs more indices than before takes a new index block
    // without returning the old one. On exit 1.1/1.2 clear the owner of every block still allocated, and the owner of a
    // lost one is long freed: the game crashed or damaged its heap.
    export void InitProjectorIndices()
    {
        struct IndexBlock
        {
            void* manager;
            void* buffer;
            uint32_t offset;
        };

        static bool(__thiscall* FreeIndices)(void* manager, uint32_t offset);
        auto release = find_module_pattern(GetLS3DF(),
            "83 EC 10 53 55 8B E9 8B 55 2C 8B 4D 24 56 33 C0 85 D2 57 7E",
            "83 EC 14 55 8B E9 8B 55 24 8B 02 3B C2 56 57 74", // 1.1
            "83 EC 14 55 8B E9 8B 55 20 8B 02 3B C2 56 57 74"); // 1.0
        FreeIndices = reinterpret_cast<decltype(FreeIndices)>(release.get_first());

        static constexpr auto FreePrevious = [](SafetyHookContext& regs)
        {
            auto& block = *reinterpret_cast<IndexBlock*>(regs.esi);
            if (block.manager)
                FreeIndices(block.manager, block.offset);
            block = {};
        };

        auto pattern = find_module_pattern(GetLS3DF(), "56 8D 04 40 50 6A 10 B9 ? ? ? ? E8 ? ? ? ? 84 C0 75 ? 89");
        static auto decalHook = safetyhook::create_mid(pattern.get_first(), FreePrevious);
        pattern = find_module_pattern(GetLS3DF(), "56 8D 14 40 52 6A 10 B9 ? ? ? ? 89 85");
        static auto lightHook = safetyhook::create_mid(pattern.get_first(), FreePrevious);
    }

    // All particle effects share one vertex buffer with room for the effect it was created for. Setting the color of a
    // larger one that has not been drawn yet wrote past its end, so a mission could crash while it loaded. The effect
    // writes its color when it is drawn as well, after the buffer has grown.
    export void InitParticleColors()
    {
        auto count = find_module_pattern(GetLS3DF(), "89 86 C0 02 00 00 39 05 ? ? ? ? 7D");
        static auto capacity = *count.get_first<int*>(8);
        auto color = find_module_pattern(GetLS3DF(), "A1 ? ? ? ? 85 C0 0F 84 ? ? ? ? F6 05 ? ? ? ? 04 0F 84 ? ? ? ? 8B 8E 20 03 00 00");
        static auto colorHook = safetyhook::create_mid(color.get_first(5), [](SafetyHookContext& regs)
        {
            if (Field<int>(regs.esi, 0x2C0) > *capacity)
                regs.eax = 0;
        });
    }

    export void InitProjectorOpacity()
    {
        if (!FixSettings().Bool("GRAPHICS.RestoreCarScratches"))
            return;

        // 1.1/1.2 omit the normalized-alpha -> byte conversion in BOTH default
        // projector paths (perspective and orthographic). 1.0 has no such sequence.
        auto pattern = find_module_pattern<2>(GetLS3DF(),
            "8B 85 E8 01 00 00 89 44 24 10 EB 08 C7 44 24 10 00 00 7F 43 D9 44 24 10 DB 5C 24 10 D9 85 EC 01 00 00");
        if (pattern.empty()) // 1.0 has no projector conversion
            return;

        static std::vector<SafetyHookMid> hooks;
        for (size_t i = 0; i < 2; ++i)
        {
            hooks.emplace_back(safetyhook::create_mid(pattern.get(i).get<void>(20), [](SafetyHookContext& regs)
            {
                // Mode 1 is used by the game's scratch projectors. Leave other
                // projector modes, including the later patch's new modes, alone.
                if (Field<uint32_t>(regs.ebp, 516) == 1)
                    Field<float>(regs.esp, 0x10) = std::clamp(Field<float>(regs.ebp, 488), 0.0f, 1.0f) * 255.0f;
            }));
        }
    }

    struct RadarLayout
    {
        size_t texture, scale, matrix, origin, dimensions, center, speed;
        size_t mapShown; // set by the mission scripts: on in the city, off in races
    };
    static RadarLayout radar;
    static bool radarMap;
    static GameRef<void*> pGameManager;
    static SafetyHookInline radarUpdateHook, radarDrawHook;

    bool IsRaceTrack()
    {
        const auto manager = reinterpret_cast<uintptr_t>(pGameManager.get());
        if (!manager)
            return false;
        const auto scene = Field<const char*>(manager, 104);
        return scene && (!_stricmp(scene, "mise06-autodrom") || !_stricmp(scene, "mise06-autodrom_mirror"));
    }

    float GetRadarZoom(uintptr_t hud)
    {
        float zoom = Field<float>(hud, radar.scale);
        // The PC HUD reset initializes this to 0.9. Xbox clamps it to 0.6
        // before drawing; retain an unscaled value between HUD updates.
        return std::isfinite(zoom) ? std::clamp(zoom, 0.3f, 0.6f) : 0.6f;
    }

    void UpdateRadarZoom(uintptr_t hud, uint32_t elapsed)
    {
        if (!(Field<uint32_t>(hud, radar.texture + 20) & 0x80000)) return;
        float target = 0.6f;
        float speed = Field<float>(hud, radar.speed); // native speedometer value, km/h
        if (Field<uintptr_t>(hud, radar.scale - 24) && std::isfinite(speed))
            target -= speed * (1.0f / 60.0f) * 0.3f;
        // Xbox HUD update 0x14C100: interpolate at 4/sec, then clamp. Keep
        // the target unclamped, including above 60 km/h, as in the original.
        float blend = std::min(elapsed * 0.001f * 4.0f, 1.0f);
        Field<float>(hud, radar.scale) = std::clamp((1.0f - blend) * GetRadarZoom(hud) + blend * target, 0.3f, 0.6f);
    }

    uint32_t __fastcall UpdateRadar(uintptr_t hud, void*, uint32_t elapsed)
    {
        auto result = radarUpdateHook.thiscall<uint32_t>(hud, elapsed);
        UpdateRadarZoom(hud, elapsed);
        return result;
    }

    uint32_t __fastcall DrawRadar(uintptr_t hud, void*)
    {
        float zoom = radarMap ? GetRadarZoom(hud) : Field<float>(hud, radar.scale);
        // Xbox initializes its renderer to 640x480. Its 0.3..0.6 projection
        // is in pixels, so scale it with HUD height on PC. All native blips
        // and the map read the same field during this draw. Restore it after
        // drawing so repeated draws/resolution changes cannot compound zoom.
        // The original PC radar uses an 800x600 reference and fixed zoom.
        // Its filled car/model footprints need this correction too, even
        // with RadarMap disabled; the generic UI line hook cannot scale them.
        Field<float>(hud, radar.scale) = zoom * Screen.fHeight / (radarMap ? 480.0f : 600.0f);
        auto result = radarDrawHook.thiscall<uint32_t>(hud);
        Field<float>(hud, radar.scale) = zoom;
        return result;
    }

    void ScaleRadarBlip(SafetyHookContext& regs)
    {
        // Xbox HUD 0x142900 enlarges all eight local bounding-box corners
        // before applying the car/model matrix. Scaling screen coordinates
        // would also move blips away from their actual positions.
        auto vertex = reinterpret_cast<float*>(regs.esi);
        for (size_t i = 0; i < 3; ++i) vertex[i] *= 3.0f;
    }

    struct RadarVertex
    {
        float x, y, z, rhw;
        uint32_t color, specular;
        float u, v;
    };
    static_assert(sizeof(RadarVertex) == 32);

    void DrawRadarMask(SafetyHookContext& regs)
    {
        auto vertices = Field<const RadarVertex*>(regs.esp, 12);
        float width = vertices[1].x - vertices[0].x;
        float height = vertices[2].y - vertices[0].y;
        if (!std::isfinite(width) || !std::isfinite(height) || width <= 0.0f || height <= 0.0f) return;
        float x = vertices[0].x + width * 0.5f, y = vertices[0].y + height * 0.5f;
        constexpr size_t segments = 128;
        static const auto circle = []()
        {
            std::array<std::pair<float, float>, segments> result;
            for (size_t i = 0; i < segments; ++i)
            {
                float angle = static_cast<float>(i * 2.0 * std::numbers::pi / segments);
                result[i] = { std::cos(angle), std::sin(angle) };
            }
            return result;
        }();
        static std::array<RadarVertex, segments * 6> mask;
        for (size_t i = 0; i < segments; ++i)
        {
            auto inner = [&](size_t index)
            {
                auto vertex = vertices[0];
                auto [dx, dy] = circle[index % segments];
                // radarclp.bmp has a roughly 29-pixel radius in a 64x64 mask.
                // Keep the opening inside the original rim, but remove its
                // magnified texel steps by writing depth with smooth geometry.
                vertex.x = x + dx * width * 0.45f;
                vertex.y = y + dy * height * 0.45f;
                vertex.u = vertex.v = 0.0f;
                return vertex;
            };
            auto outer = [&](size_t index)
            {
                auto vertex = inner(index);
                auto [dx, dy] = circle[index % segments];
                float scale = 0.5f / std::max(std::abs(dx), std::abs(dy));
                vertex.x = x + dx * width * scale;
                vertex.y = y + dy * height * scale;
                return vertex;
            };
            auto a = inner(i), b = outer(i), c = inner(i + 1), d = outer(i + 1);
            std::array triangles{a, b, c, b, d, c};
            std::copy(triangles.begin(), triangles.end(), mask.begin() + i * 6);
        }
        auto graph = Field<void*>(regs.esp, 0);
        using SetTexture = void(__stdcall*)(void*, void*);
        Virtual<SetTexture>(graph, 12)(graph, nullptr);
        Field<int>(regs.esp, 4) = 3; // triangle list
        Field<int>(regs.esp, 8) = static_cast<int>(segments * 2);
        Field<const RadarVertex*>(regs.esp, 12) = mask.data();
    }

    // Clip the map at its geographical bounds, leaving the game's original radar
    // background visible beyond the city instead of wrapping the map texture.
    size_t ClipMap(std::array<RadarVertex, 12>& polygon, size_t count, bool vertical, float edge, bool lower)
    {
        auto input = polygon;
        size_t output = 0;
        auto coordinate = [vertical](const RadarVertex& vertex) { return vertical ? vertex.v : vertex.u; };
        auto previous = input[count - 1];
        float previousDistance = (coordinate(previous) - edge) * (lower ? 1.0f : -1.0f);
        for (size_t i = 0; i < count; ++i)
        {
            const auto& current = input[i];
            float distance = (coordinate(current) - edge) * (lower ? 1.0f : -1.0f);
            if ((previousDistance >= 0.0f) != (distance >= 0.0f))
            {
                float t = previousDistance / (previousDistance - distance);
                auto intersection = previous;
                intersection.x += (current.x - previous.x) * t;
                intersection.y += (current.y - previous.y) * t;
                intersection.u += (current.u - previous.u) * t;
                intersection.v += (current.v - previous.v) * t;
                if (vertical)
                    intersection.v = edge;
                else
                    intersection.u = edge;
                polygon[output++] = intersection;
            }
            if (distance >= 0.0f)
                polygon[output++] = current;
            previous = current;
            previousDistance = distance;
        }
        return output;
    }

    void DrawRadarMap(SafetyHookContext& regs)
    {
        if (IsRaceTrack() || !Field<uint8_t>(regs.ebp, radar.mapShown))
            return;
        void* igraph = pRadarIGraph;
        if (!igraph)
            return;
        float scale = Field<float>(regs.ebp, radar.scale);
        if (!std::isfinite(scale) || scale <= 0.00001f)
            return;

        auto& texture = Field<void*>(regs.ebp, radar.texture);
        if (!texture)
        {
            // Reuse the full-map slot: the HUD already releases it on shutdown.
            // Throttle failures (e.g. a mission without this asset).
            static DWORD lastFailure;
            DWORD now = GetTickCount();
            if (lastFailure && now - lastFailure < 1000)
                return;
            using OpenTexture = int(__stdcall*)(void*, const char*, const char*, uint32_t, void**);
            if (Virtual<OpenTexture>(igraph, 4)(igraph, "0mapar.bmp", nullptr, 0, &texture) != 0 || !texture)
            {
                lastFailure = now;
                return;
            }
            lastFailure = 0;
        }

        const auto matrix = reinterpret_cast<const float*>(regs.esp + radar.matrix);
        const auto origin = reinterpret_cast<const float*>(regs.esp + radar.origin);
        const auto dimensions = reinterpret_cast<const float*>(regs.esp + radar.dimensions);
        const auto center = reinterpret_cast<const float*>(regs.esp + radar.center);
        std::array<RadarVertex, 12> polygon;
        constexpr std::array<std::pair<float, float>, 4> corners = { {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}} };
        for (size_t i = 0; i < corners.size(); ++i)
        {
            auto& vertex = polygon[i];
            vertex = { origin[0] + corners[i].first * dimensions[0], origin[1] + corners[i].second * dimensions[1],
                0.4f, 1.0f, 0xFFFFFFFF, 0, 0, 0 };
            // Invert the existing radar's orthonormal world-to-radar matrix. This
            // keeps the imagery aligned with native blips, camera yaw and zoom.
            float x = (vertex.x - center[0]) / scale - matrix[12];
            float y = -matrix[13];
            // The native center is an X/Y/Z vector: screen Y occupies Z.
            float z = (center[2] - vertex.y) / scale - matrix[14];
            float worldX = x * matrix[0] + y * matrix[1] + z * matrix[2];
            float worldZ = x * matrix[8] + y * matrix[9] + z * matrix[10];
            // Xbox HUD 0x142900: world coordinates -> 0mapar.bmp UV coordinates.
            vertex.u = worldX * 0.00022986f + 0.73464239f;
            vertex.v = worldZ * -0.00050728f + 0.47024599f;
            if (!std::isfinite(vertex.u) || !std::isfinite(vertex.v))
                return;
        }
        size_t count = 4;
        for (auto [vertical, edge, lower] : { std::tuple{false, 0.0f, true}, {false, 1.0f, false},
            {true, 0.0f, true}, {true, 1.0f, false} })
        {
            count = ClipMap(polygon, count, vertical, edge, lower);
            if (count < 3)
                return;
        }
        using SetTexture = void(__stdcall*)(void*, void*);
        using Draw = void(__stdcall*)(void*, int, int, const RadarVertex*, uint32_t);
        Virtual<SetTexture>(igraph, 12)(igraph, texture);
        // IGraph triangle fan, within the native radar viewport/depth mask.
        // Draw in front of the radar background (0.5), behind the native blips
        // (0.2), and beyond the mask (0.0), with the native LEQUAL depth test.
        // The full-map HUD slot owns the texture and releases it on shutdown.
        Virtual<Draw>(igraph, 88)(igraph, 4, static_cast<int>(count - 2), polygon.data(), 1);
        Virtual<SetTexture>(igraph, 12)(igraph, nullptr);
    }

    // The destination marker is two red lines, one pixel wide at every resolution, which are hard to see on the
    // map's red roads. The same cross with bars that scale with it, on a black edge.
    void DrawDestination(SafetyHookContext& regs)
    {
        auto lines = Field<const RadarVertex*>(regs.esp, 12);
        const float arm = (lines[1].x - lines[0].x) * 0.5f;
        const float x = (lines[0].x + lines[1].x) * 0.5f, y = (lines[2].y + lines[3].y) * 0.5f;
        const float half = std::max(1.0f, arm * 0.22f), edge = std::max(1.0f, arm * 0.18f);
        static std::array<RadarVertex, 24> cross;
        size_t count = 0;
        auto bar = [&](float halfWidth, float halfHeight, uint32_t color)
        {
            constexpr std::array<std::pair<float, float>, 6> corners = { { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f },
                { -1.0f, 1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f } } };
            for (auto [dx, dy] : corners)
            {
                auto vertex = lines[0];
                vertex.x = x + dx * halfWidth;
                vertex.y = y + dy * halfHeight;
                vertex.color = color;
                cross[count++] = vertex;
            }
        };
        bar(arm + edge, half + edge, 0xFF000000);
        bar(half + edge, arm + edge, 0xFF000000);
        bar(arm, half, lines[0].color);
        bar(half, arm, lines[0].color);
        Field<int>(regs.esp, 4) = 3; // triangle list
        Field<int>(regs.esp, 8) = static_cast<int>(count / 3);
        Field<const RadarVertex*>(regs.esp, 12) = cross.data();
    }

    void InitRadar()
    {
        radarMap = FixSettings().Bool("HUD.RadarMap") != 0;

        // Same HUD draw sequence in all three PC versions, with different layout
        // and stack frame sizes in 1.0. Match the native radar's car-list fields.
        auto old = find_pattern("A1 ? ? ? ? 6A 01 6A 0C 50 8B 10 FF 52 44 8B 9D 94 94 00 00 8B 85 98 94 00 00");
        auto newer = find_pattern("A1 ? ? ? ? 6A 01 6A 0C 50 8B 10 FF 52 44 8B 9D 9C 44 00 00 8B 85 A0 44 00 00");
        auto pDraw = find_pattern("A1 ? ? ? ? 81 EC ? ? ? ? 53 55 56 57 33 FF 8B E9 8B 08 6A 01 57 50 FF 51 44");
        const bool oldLayout = !old.empty(); // 1.0; the alternative is 1.1/1.2
        radar = oldLayout ? RadarLayout{ 37008, 38072, 0xAF4, 0x18, 0x4C, 0x64, 37228 }
            : RadarLayout{ 16528, 17600, 0xB04, 0x20, 0x6C, 0x74, 16756 };
        radarDrawHook = safetyhook::create_inline(pDraw.get_first(), DrawRadar);
        if (!radarMap)
            return;
        auto manager = find_pattern("8B 0D ? ? ? ? 6A 01 6A FF 6A 00 68 ? ? ? ? E8 ? ? ? ? 8D 94 24 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? 52");
        pGameManager.SetAddress(*manager.get_first<void**>(2));
        // Like the Xbox HUD, the map is drawn only while the mission scripts turn it on (off in races)
        radar.mapShown = *hook::get_pattern<uint32_t>("8A 44 24 04 56 8B F1 6A 5F B9 ? ? ? ? 88 86", 16);
        auto pUpdate = find_pattern("83 EC 24 53 55 56 57 8B 7C 24 38 33 DB 89 7C 24 2C 89 5C 24 30 DF 6C 24 2C 8B E9");
        auto pCars = find_pattern("D9 85 ? ? ? ? D9 E0 D9 5C 24 ? D9 85 ? ? ? ? 8D 8C 24 ? ? ? ? 8D 54 24 ? 51 52");
        auto pModels = find_pattern<2>(
            "D9 85 ? ? ? ? D9 E0 D9 5C 24 ? D9 85 ? ? ? ? 8D 94 24 ? ? ? ? 8D 44 24 ? 52 50 D9 5C 24 ? 56 E8",
            "D9 85 ? ? ? ? D9 E0 D9 5C 24 ? D9 85 ? ? ? ? 8D 94 24 ? ? ? ? 8D 84 24 ? ? ? ? 52 50 D9 5C 24 ? 56 E8");
        void* target;
        if (oldLayout)
        {
            pRadarIGraph.SetAddress(*old.get_first<void**>(1));
            target = old.get_first(15);
        }
        else
        {
            pRadarIGraph.SetAddress(*newer.get_first<void**>(1));
            target = newer.get_first(15);
        }
        // The second model sequence is a redundant legacy transform before
        // the player marker. Only enlarge the actual model-list footprints.
        radarUpdateHook = safetyhook::create_inline(pUpdate.get_first(), UpdateRadar);
        static auto CarsHook = safetyhook::create_mid(pCars.get_first(), ScaleRadarBlip);
        static auto ModelsHook = safetyhook::create_mid(pModels.get(0).get<void>(), ScaleRadarBlip);
        static auto MapHook = safetyhook::create_mid(target, DrawRadarMap);
        auto pMask = find_pattern(
            "8B 10 51 50 FF 52 0C A1 ? ? ? ? 8D 8C 24 8C 00 00 00 6A 01 51 8B 10 6A 02 6A 05 50 FF 52 58 D9 44 24 ? D8 05",
            "8B 10 51 50 FF 52 0C A1 ? ? ? ? 8D 4C 24 7C 6A 01 51 8B 10 6A 02 6A 05 50 FF 52 58 D9 44 24 ? D8 05");
        {
            static auto RadarMaskHook = safetyhook::create_mid(pMask.get_first(oldLayout ? 26 : 29), DrawRadarMask);
        }
        auto pDestination = find_pattern("8B 10 DD D8 FF 52 58 A1 ? ? ? ? 85 C0 0F 84");
        static auto DestinationHook = safetyhook::create_mid(pDestination.get_first(), DrawDestination);
    }
}

namespace RestoredFeatures
{
    // Race opponents' speed. 1.1 lowered the speed of the two easiest opponent levels (the story race uses
    // the second one), scaled each opponent by its own factor and changed the catch-up rules. Optionally
    // use the 1.0 speeds: slower only while an opponent leads the player by more than 100 or 150 meters.
    struct RaceLayout
    {
        size_t count, racers, player, level;
    };
    static RaceLayout race;
    static SafetyHookInline opponentSpeedHook;
    static double(__fastcall* raceGap)(uintptr_t, void*, uintptr_t, uintptr_t);
    static std::atomic<bool> raceDifficultyChanged{ true };
    static bool originalRaceDifficulty;

    uint32_t __fastcall SetOpponentSpeed(uintptr_t manager)
    {
        if (raceDifficultyChanged.exchange(false))
            originalRaceDifficulty = FixSettings().Get("GAMEPLAY.OriginalRaceDifficulty") == "1";
        if (!originalRaceDifficulty)
            return opponentSpeedHook.unsafe_thiscall<uint32_t>(manager);
        static constexpr std::pair<float, float> speeds[] = { { 0.9f, 0.9f }, { 0.93f, 0.85f }, { 1.0f, 1.0f },
            { 1.2f, 1.3f }, { 1.3f, 1.4f } };
        const auto level = Field<uint32_t>(manager, race.level);
        const auto count = Field<uint32_t>(manager, race.count);
        for (uint32_t i = 0; i < count; ++i)
        {
            const auto racer = Field<uintptr_t>(manager, race.racers + i * 4);
            const auto driver = Field<uintptr_t>(racer, 0x48);
            if (!driver || level >= std::size(speeds))
                continue;
            auto [speed, cornering] = speeds[level];
            const double gap = raceGap(manager, nullptr, manager + race.player, racer);
            const float scale = gap > 150.0 ? 0.6f : gap > 100.0 ? 0.7f : 1.0f;
            Field<float>(driver, 124) = speed * scale;
            Field<float>(driver, 128) = cornering * scale;
        }
        return count;
    }

    void InitRaceDifficulty()
    {
        auto pattern = hook::pattern("83 EC 08 55 56 8B F1 33 ED 8B 86 ? ? ? ? 85 C0 0F 86 ? ? ? ? 53 57 8D 9E ? ? ? ? 8B 3B 8B 47 48 85 C0 0F 84 ? ? ? ? 8D 44 24 14 8D 4C 24 10 50 51 8B 0D ? ? ? ? E8 ? ? ? ? 8D 56 ? 57 52 8B CE E8");
        if (pattern.empty()) // 1.0 has the original speeds
        {
            hook::get_pattern("83 EC 08 55 56 8B F1 33 ED 8B 86 ? ? ? ? 85 C0 0F 86 ? ? ? ? 53 57 8D BE ? ? ? ? 8B 1F 8B 43 48 85 C0 0F 84");
            return;
        }
        auto start = pattern.get_first<uint8_t>();
        race.count = *reinterpret_cast<uint32_t*>(start + 11);
        race.racers = *reinterpret_cast<uint32_t*>(start + 27);
        race.player = start[67];
        race.level = *hook::get_pattern<uint8_t>("8B 41 ? 83 F8 04 77 23 FF 24 85", 2);
        raceGap = reinterpret_cast<decltype(raceGap)>(injector::GetBranchDestination(start + 72).as_int());
        FixSettings().OnChange("GAMEPLAY.OriginalRaceDifficulty", []() { raceDifficultyChanged.store(true); });
        opponentSpeedHook = safetyhook::create_inline(start, SetOpponentSpeed);
    }
}

class RestoredFeaturesInit
{
public:
    RestoredFeaturesInit()
    {
        WFP::onInitEvent() += []()
        {
            RestoredFeatures::InitRadar();
            RestoredFeatures::InitRaceDifficulty();
        };
    }
} RestoredFeaturesInit;

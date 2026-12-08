#pragma once
#include <ranges>
#include <string_view>
#include <vector>
#include "Shared/RWGTA/DefinitiveWater.hpp"

// The original San Andreas draws its lakes, ponds and pools with the colour of the sea. The Definitive Edition has models
// with materials of their own for most of them.
namespace RWGTA::DefinitiveLakes
{
    constexpr float lightReturned = 0.5f; // Share of the sky's light

    namespace detail
    {
        using DefinitiveWater::detail::Parameter;

        constexpr std::array<std::string_view, 3> lakeNames{ "MI_LakeWater", "MI_PondWater", "MI_PirateWater" };
        constexpr std::array<std::string_view, 4> poolNames{ "MI_PoolWater", "MI_PoolWater_MaddDogg", "MI_LargePoolWater", "MI_ballyswtr01_water" };

        struct Lake
        {
            uint8_t* material;
            Parameter game;
            bool pool;
        };

        inline SafetyHookInline postLoadHook;
        inline SafetyHookInline beginDestroyHook;
        inline GameRef<std::array<uint8_t*, 8192>> nameBlocks;
        inline std::vector<Lake> lakes; // The loaded ones
        inline bool recoloured = false;

        // Text of an FName; its entry starts with the length
        inline std::string_view Name(uint32_t index)
        {
            const auto* entry = nameBlocks.get()[index >> 16] + (index & 0xFFFF) * 2;
            return { reinterpret_cast<const char*>(entry + 2), static_cast<size_t>(*reinterpret_cast<const uint16_t*>(entry) >> 6) };
        }

        // The material's own colour, or the one of the material that it is based on
        inline const Parameter& BaseColour(const uint8_t* material)
        {
            while (true)
            {
                const auto* parameters = *reinterpret_cast<Parameter* const*>(material + 0xF0);
                const auto count = *reinterpret_cast<const int32_t*>(material + 0xF8);
                const auto* found = std::find_if(parameters, parameters + count, [](const Parameter& parameter) { return Name(parameter.info[0]) == "Water Base Color"; });
                if (found != parameters + count)
                    return *found;
                material = *reinterpret_cast<uint8_t* const*>(material + 0xD0);
            }
        }

        inline void __fastcall PostLoad(uint8_t* material)
        {
            postLoadHook.fastcall(material);
            const auto name = Name(*reinterpret_cast<uint32_t*>(material + 0x18));
            const bool pool = std::ranges::contains(poolNames, name);
            if (pool || std::ranges::contains(lakeNames, name))
                lakes.push_back({ material, BaseColour(material), pool });
        }

        inline void __fastcall BeginDestroy(uint8_t* material)
        {
            std::erase_if(lakes, [material](const Lake& lake) { return lake.material == material; });
            beginDestroyHook.fastcall(material);
        }

        inline void SetBaseColour(const Lake& lake, const DefinitiveWater::detail::Colour& colour)
        {
            alignas(16) const auto value = colour;
            DefinitiveWater::detail::setParameter(lake.material, &lake.game.info, &value);
        }
    }

    // The loaded materials, with at least one free place after them
    inline std::array<uint8_t*, 8> Materials()
    {
        std::array<uint8_t*, 8> materials{};
        std::ranges::transform(detail::lakes | std::views::take(materials.size() - 1), materials.begin(), &detail::Lake::material);
        return materials;
    }

    inline void SetColour(const std::array<float, 3>& colour)
    {
        // The water of the pools is almost clear: it has a bright colour, so that it can be seen at all, and the bottom
        // washes it out. They keep their brightness and take the weather's hue, squared to be as visible as in the sea.
        const std::array<float, 3> hue{ colour[0] * colour[0], colour[1] * colour[1], colour[2] * colour[2] };
        const float luminance = std::max(DefinitiveColours::Luminance(hue), 0.000001f);
        for (const auto& lake : detail::lakes)
        {
            const auto& game = lake.game.colour;
            const float scale = DefinitiveColours::Luminance({ game[0], game[1], game[2] }) / luminance;
            const auto value = lake.pool ? std::array{ hue[0] * scale, hue[1] * scale, hue[2] * scale } : colour;
            detail::SetBaseColour(lake, { value[0], value[1], value[2], game[3] });
        }
        detail::recoloured = true;
    }

    // Gives the lakes the game's own colours again
    inline void ResetColour()
    {
        if (!detail::recoloured)
            return;
        for (const auto& lake : detail::lakes)
            detail::SetBaseColour(lake, lake.game.colour);
        detail::recoloured = false;
    }

    inline void Install()
    {
        detail::nameBlocks.SetAddress(injector::ReadRelativeOffset(hook::pattern("4C 8D 05 ? ? ? ? EB 16 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05 ? ? ? ? 01 48 8B 44 24 30 48 8D 15 ? ? ? ? 48 C1 E8 20").get_first(3)).as_int() + 0x10);
        detail::postLoadHook = safetyhook::create_inline(hook::pattern("41 55 48 83 EC 50 48 89 5C 24 68 4C 8B E9 48 89 6C 24 70 48 89 74 24 78 48 89 7C 24 48 4C 89 64 24 40 4C 89 74 24 38 E8").get_first(), detail::PostLoad);
        detail::beginDestroyHook = safetyhook::create_inline(hook::pattern("40 53 48 83 EC 50 48 8B 91 48 03 00 00 48 8B D9 48 63 81 50 03 00 00").get_first(), detail::BeginDestroy);
    }
}

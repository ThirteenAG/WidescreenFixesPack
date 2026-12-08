#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>
#include "Shared/RWGTA/DefinitiveColours.hpp"

// The engine multiplies both the light from the sky and the sky's reflections by the colour of the sky light. The
// original ambient colours are only meant as light: the picture of a blue-grey sky times an orange light gives yellow
// water. With this, the reflections on the water keep the hue of the sky that they show.
namespace RWGTA::DefinitiveReflections
{
    using Materials = std::array<uint8_t*, 8>;

    namespace detail
    {
        // FViewUniformShaderParameters: what the shaders know about the view
        struct alignas(16) ViewParameters
        {
            std::array<uint8_t, 0xBB0> camera;
            std::array<float, 4> skyLightColour;
            std::array<uint8_t, 0x4A0> rest;
        };
        static_assert(sizeof(ViewParameters) == 0x1060);

        // The game thread writes the materials' render proxies, the render threads read them.
        inline std::array<std::atomic<const uint8_t*>, std::tuple_size_v<Materials>> water{};
        inline std::atomic<bool> enabled = false;
        inline std::atomic<uint8_t*> waterView = nullptr; // Uniform buffer with the water's view parameters

        inline SafetyHookInline addMeshBatchHook;
        inline SafetyHookMid updateViewHook;
        inline GameRef<uint8_t*> dynamicRHI;
        inline uint8_t** (__fastcall* createViewBuffer)(uint8_t** buffer, const ViewParameters* parameters, uint32_t usage, uint32_t validation) = nullptr;

        // The scene's view parameters have just changed
        inline void UpdateView(SafetyHookContext& regs)
        {
            if (!enabled)
                return;
            auto parameters = **reinterpret_cast<const ViewParameters* const*>(regs.rbx + 0x1618);
            auto& colour = parameters.skyLightColour;
            colour[0] = colour[1] = colour[2] = DefinitiveColours::Luminance({ colour[0], colour[1], colour[2] });
            if (auto* buffer = waterView.load())
            {
                uint8_t* rhi = dynamicRHI;
                const auto update = (*reinterpret_cast<void (__fastcall***)(uint8_t*, uint8_t*, const ViewParameters*)>(rhi))[0x108 / 8];
                update(rhi, buffer, &parameters);
            }
            else
            {
                constexpr uint32_t multiFrame = 2;
                createViewBuffer(&buffer, &parameters, multiFrame, 0);
                waterView = buffer;
            }
        }

        // Base pass, which also draws the translucent meshes
        inline void __fastcall AddMeshBatch(uint8_t* processor, const uint8_t* mesh, uint64_t elements, const uint8_t* primitive, int32_t staticMesh)
        {
            auto* buffer = enabled ? waterView.load() : nullptr;
            const auto* material = *reinterpret_cast<const uint8_t* const*>(mesh + 0x80);
            if (!buffer || !std::ranges::contains(water, material, [](const auto& proxy) { return proxy.load(std::memory_order_relaxed); }))
                return addMeshBatchHook.fastcall(processor, mesh, elements, primitive, staticMesh);
            auto& view = *reinterpret_cast<uint8_t**>(processor + 0x40);
            auto* sceneView = std::exchange(view, buffer);
            addMeshBatchHook.fastcall(processor, mesh, elements, primitive, staticMesh);
            view = sceneView;
        }
    }

    // What a reflection gets of a sky light (a colour and its intensity)
    inline std::array<float, 4> ReflectedLight(const float* skyLight)
    {
        const float brightness = DefinitiveColours::Luminance({ skyLight[0], skyLight[1], skyLight[2] });
        return { brightness, brightness, brightness, skyLight[3] };
    }

    // The loaded materials of the water; null for the others
    inline void Enable(const Materials& materials)
    {
        for (size_t index = 0; index < materials.size(); ++index)
            detail::water[index] = materials[index] ? *reinterpret_cast<uint8_t**>(materials[index] + 0x140) : nullptr;
        detail::enabled = true;
    }

    // Gives the water the game's own reflections again
    inline void Disable()
    {
        detail::enabled = false;
    }

    inline void Install()
    {
        auto pattern = hook::pattern("48 8B 0D ? ? ? ? 4C 8B 83 18 16 00 00 48 8B 16 48 8B 01 FF 90 08 01 00 00");
        detail::dynamicRHI.SetAddress(injector::ReadRelativeOffset(pattern.get_first(3)).as_int());
        detail::updateViewHook = safetyhook::create_mid(pattern.get_first(26), detail::UpdateView);
        const auto create = hook::pattern("48 8B 16 48 8D 8C 24 B8 00 00 00 BD 01 00 00 00 44 8B CD 44 8B C5 E8").get_first(22);
        detail::createViewBuffer = reinterpret_cast<decltype(detail::createViewBuffer)>(injector::GetBranchDestination(create).as_int());
        const auto addMeshBatch = hook::pattern("4C 8B DC 55 53 56 41 56 41 57 49 8D AB ? ? ? ? 48 81 EC 20 03 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 44 8B BA 9C 00 00 00").get_first();
        detail::addMeshBatchHook = safetyhook::create_inline(addMeshBatch, detail::AddMeshBatch);
    }
}

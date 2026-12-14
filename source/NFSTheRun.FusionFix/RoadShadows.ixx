module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module RoadShadows;

import ComVars;

// Shadow maps only draw the parts of a mesh that are listed for them. The road meshes, which include the bridges,
// walls and barriers along the road, were built without that list, so that light shines through them. With the setting
// on, shadow maps draw their opaque parts.

namespace
{
    struct SubsetList
    {
        uint32_t count;
        const uint8_t* subsets;
        uint32_t pad08;
    };

    struct MeshLod
    {
        uint8_t pad00[0x10];
        SubsetList opaque;
        SubsetList transparent;
        SubsetList transparentDecals;
        SubsetList shadows;
    };
    static_assert(offsetof(MeshLod, shadows) == 0x34);

    struct MeshLayout
    {
        uint32_t type;
        uint32_t flags;
        uint32_t lodCount;
        uint8_t pad0C[0x24];
        struct
        {
            MeshLod* lod;
            uint32_t pad04;
        } lods[1];
    };
    static_assert(offsetof(MeshLayout, lods) == 0x30);

    struct Mesh
    {
        uint8_t pad00[0x10];
        MeshLayout* layout;
    };

    struct DrawItem
    {
        Mesh* mesh;
        uint8_t pad04[0x11];
        uint8_t lod;
        uint8_t lists; // one bit for each subset list
    };
    static_assert(offsetof(DrawItem, lists) == 0x16);

    constexpr uint32_t RoadMesh = 0x400;
    constexpr uint8_t OpaqueList = 1 << 0;
    constexpr uint8_t ShadowList = 1 << 3;

    SafetyHookMid AddMeshHook;

    // A mesh is added to the draw list of a view: eax = the flags of its layout, ebx = the draw item
    void AddRoadShadows(SafetyHookContext& regs)
    {
        auto item = reinterpret_cast<DrawItem*>(regs.ebx);
        if (!(regs.eax & RoadMesh) || item->lists != ShadowList)
            return;

        if (item->mesh->layout->lods[item->lod].lod->shadows.count == 0)
            item->lists = OpaqueList;
    }

    void Apply()
    {
        (void)(FixSettings().Bool("GRAPHICS.RoadShadows") ? AddMeshHook.enable() : AddMeshHook.disable());
    }
}

class RoadShadows
{
public:
    RoadShadows()
    {
        WFP::onInitEvent() += []()
        {
            // Without the jump after it, which FullReflections removes
            auto pattern = hook::pattern("8A 4B 16 F6 C2 01 75 05 F6 C1 10");
            AddMeshHook = safetyhook::create_mid(pattern.get_first(), AddRoadShadows, SafetyHookMid::StartDisabled);

            Apply();
            FixSettings().OnChange("GRAPHICS.RoadShadows", []() { Apply(); });
        };
    }
} RoadShadows;

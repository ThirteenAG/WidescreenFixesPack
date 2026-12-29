module;

#include <stdafx.h>
#include "FixSettings.hpp"

export module RoadShadows;

import ComVars;

// Roads and the adjoining lots can both contain walls, barriers and bridge supports. Where their shadow list
// is missing, draw the opaque parts in the shadow map. Lots are ordinary rigid meshes without the road flag.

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
        } lods[5];
        const char* name;
    };
    static_assert(offsetof(MeshLayout, lods) == 0x30);
    static_assert(offsetof(MeshLayout, name) == 0x58);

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
        if (item->lists != ShadowList)
            return;

        const auto layout = item->mesh->layout;
        const auto lod = layout->lods[item->lod].lod;
        if (lod->shadows.count || !lod->opaque.count)
            return;

        constexpr char Lots[] = "_c4/worldobjects/_objects/lots/";
        if ((regs.eax & RoadMesh) || (layout->name && std::strncmp(layout->name, Lots, sizeof(Lots) - 1) == 0))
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

module;

#include <stdafx.h>

export module Fixes;

import ComVars;

// The render job skips entities whose mesh is gone, using the game's existing skip path.
namespace
{
    // Streaming can free a mesh while an entity still refers to it; the links then read as null or small values
    bool HasMeshData(uintptr_t entity)
    {
        auto mesh = *(uintptr_t*)(entity + 0x50);
        if (mesh < 0x10000)
            return false;
        auto data = *(uintptr_t*)mesh;
        if (data < 0x10000)
            return false;
        auto info = *(uintptr_t*)(data + 0x10);
        return info >= 0x10000;
    }
}

// Effects spawned at a transform are tracked by their owner in a fixed table of 32 entries until they end or are
// stopped. When one more spawns while the table is full (Stage 8 Event 5, first explosion), the game gets no
// entry and writes through null. A spawn that finds the table full is dropped instead, like a spawn without an
// effect asset.
namespace
{
    bool IsEffectTableFull(uintptr_t owner)
    {
        auto table = owner + 4;
        auto freeList = *(uintptr_t*)(table + 0x1C);
        auto next = *(uintptr_t*)(table + 0x20);
        auto end = *(uintptr_t*)(table + 0x24);
        return !freeList && next == end;
    }

    SafetyHookInline shSpawnEffect = {};
    uint32_t __fastcall SpawnEffect(uintptr_t owner, void* edx, void* effect, void* local, void* transform, int arg)
    {
        if (IsEffectTableFull(owner))
            return 0;
        return shSpawnEffect.unsafe_thiscall<uint32_t>(owner, effect, local, transform, arg);
    }

    SafetyHookInline shSpawnEffectEx = {};
    uint32_t __fastcall SpawnEffectEx(uintptr_t owner, void* edx, void* effect, void* local, void* transform, int arg, int arg2)
    {
        if (IsEffectTableFull(owner))
            return 0;
        return shSpawnEffectEx.unsafe_thiscall<uint32_t>(owner, effect, local, transform, arg, arg2);
    }
}

// The server's tick is a job. The client's thread runs jobs as well while it waits for one, and when it gets this one
// in the middle of its update, the job leaves the thread without a current game context (+0x138; +0x13C is the side).
// The client then crashes on the first model that a sequence moves. The job gives the thread its own back.
namespace
{
    GameRef<uint32_t> TlsIndex;

    SafetyHookInline shServerJob = {};
    void __cdecl ServerJob(void* job)
    {
        const auto context = reinterpret_cast<uintptr_t*>(reinterpret_cast<uintptr_t*>(__readfsdword(0x2C))[TlsIndex] + 0x138);
        const auto current = context[0], side = context[1];
        shServerJob.unsafe_ccall(job);
        context[0] = current;
        context[1] = side;
    }
}

// The streaming queue builds a section of the world (road, scenery and their collision) over several frames. The server
// can have the client create another section in between, after a reset or on entering a part of the route, and that one
// is built at once with the same build data. The queue's section then ends up empty: the road is missing and the car
// falls through it. The queue finishes its section first.
namespace
{
    constexpr int32_t BuildingSection = 5;

    bool(__thiscall* UpdateSectionQueue)(uintptr_t sections, float deltaTime) = nullptr;
    int32_t SectionMessagesOffset = 0;
    const bool* CreateObjects = nullptr;

    // Every update of a section being built creates at least one object. At the end of a level the game stops creating
    // objects before it clears the queue, and the updates do nothing from then on.
    bool IsBuildingSection(uintptr_t sections)
    {
        if (*reinterpret_cast<const int32_t*>(sections + 0x2704) != BuildingSection || !*CreateObjects)
            return false;

        // The world the objects go to: +0x78 and +0x79 are set when it's removed
        const auto world = *reinterpret_cast<const uintptr_t*>(*reinterpret_cast<const uintptr_t*>(sections + 0x2B90) + 0x24);
        return !*reinterpret_cast<const bool*>(world + 0x78) && !*reinterpret_cast<const bool*>(world + 0x79);
    }

    void FinishSection(SafetyHookContext& regs)
    {
        const auto sections = regs.ebp + SectionMessagesOffset;
        while (IsBuildingSection(sections))
            UpdateSectionQueue(sections, 0.0f);
    }
}

class Fixes
{
public:
    Fixes()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("0F 84 ? ? ? ? 8B 57 50 8B 0A 8B 51 10 8B 4A 04 D1 E9");
            static auto skipEntity = injector::GetBranchDestination(pattern.get_first()).as_int();
            static auto BuildEntityPrimitivesHook = safetyhook::create_mid(pattern.get_first(6), [](SafetyHookContext& regs)
            {
                if (!HasMeshData(regs.edi))
                    regs.eip = skipEntity;
            });

            pattern = hook::pattern("53 56 8B 74 24 0C 57 8B CE E8 ? ? ? ? 8B 46 24 50 E8 ? ? ? ? 8B 0D");
            TlsIndex.SetAddress(*pattern.get_first<uint32_t*>(25));
            shServerJob = safetyhook::create_inline(pattern.get_first(), ServerJob);

            pattern = hook::pattern("51 53 56 8B F1 E8 ? ? ? ? 33 DB 38 9E EB 26 00 00 75 08 5E 32 C0 5B 59 C2 04 00");
            UpdateSectionQueue = (decltype(UpdateSectionQueue))pattern.get_first();
            pattern = hook::pattern("8B 54 24 0C 33 C0 38 05 ? ? ? ? 0F 94 C0 33 C9 85 D2 0F 94 C1 0B C1 74 0B");
            CreateObjects = *pattern.get_first<const bool*>(8);
            pattern = hook::pattern("80 7E 40 00 8B 46 38 0F 84 ? ? ? ? 8B 5E 58 6A 01 53 6A 01 50 89 44 24 ? 8D 84 24 ? ? ? ? 8D BD");
            SectionMessagesOffset = *pattern.get_first<int32_t>(35);
            static auto CreateSectionHook = safetyhook::create_mid(pattern.get_first(13), FinishSection);

            // Effect spawns at a transform, found by the code after the spawn that adds the effect to the table
            pattern = hook::pattern("8B F8 85 FF 74 11 8B 4D 08 6A FF 56 57 51 8B CB E8");
            shSpawnEffect = safetyhook::create_inline(pattern.get_first(-0x10F), SpawnEffect);

            pattern = hook::pattern("8B F8 85 FF 74 13 8B 4D 18 8B 55 08 51 56 57 52 8B CB E8");
            shSpawnEffectEx = safetyhook::create_inline(pattern.get_first(-0x10F), SpawnEffectEx);

            // The menus' memory allocator keeps the owning segment of each free block inside the block. A write
            // to an already released menu object can overwrite it; the block is then handed out without being
            // marked as used, and the next resize of it takes the text in it for free-list links (post-race
            // reward screens). The segment is taken from the page instead, as the allocator does for the
            // smallest blocks.
            pattern = hook::pattern("83 F8 01 76 0B 8B 77 08 89 74 24 10 85 F6 75 12");
            injector::WriteMemory<uint8_t>(pattern.get_first(3), 0xEB, true);

            // The race HUD's periodic heading check reads the player vehicle through a weak reference without a null
            // check. When the vehicle is already gone (leaving a stage from the post-race screen) the check is skipped,
            // as the HUD update that calls it already does.
            pattern = hook::pattern("0F 86 ? ? ? ? 83 BE E8 00 00 00 00 0F 57 C0 F3 0F 11 86 BC 00 00 00");
            static auto headingCheckEnd = injector::GetBranchDestination(pattern.get_first()).as_int();
            pattern = hook::pattern("2B D1 2B C1 3B D0 76 02 33 FF 0F 57 C0 F3 0F 10 47 58");
            static auto HeadingCheckHook = safetyhook::create_mid(pattern.get_first(10), [](SafetyHookContext& regs)
            {
                if (!regs.edi)
                    regs.eip = headingCheckEnd;
            });
        };
    }
} Fixes;

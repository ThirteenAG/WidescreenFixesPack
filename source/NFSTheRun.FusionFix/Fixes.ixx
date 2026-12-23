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

// Tyre marks and other decals are drawn with the stencil settings of the road. Some of them float above it and reach in
// front of the player's car. Where they do, they replace the car's stencil value (8, set for vehicles and characters)
// with the road's: the car is then lit and motion blurred as a part of the road there. The decals get their own copy of
// the settings that leaves out pixels of moving objects and keeps the stencil values.
namespace
{
    struct StencilState
    {
        uint8_t mode, reference, readMask, writeMask;
        uint8_t operations[12];
    };

    struct ViewBlock
    {
        uint8_t data[88];
        const StencilState* stencil;
        uint8_t rest[20];
    };

    struct DecalBlock
    {
        ViewBlock view;
        StencilState stencil;
    };

    static_assert(sizeof(StencilState) == 16 && sizeof(ViewBlock) == 112 && sizeof(DecalBlock) % 16 == 0);

    // The memory that the renderer's blocks of the current frame are in
    struct FrameMemory
    {
        uintptr_t base;
        uint32_t unused[2];
        volatile long used;
    };

    struct ShaderSystem
    {
        struct
        {
            void* unused[14];
            FrameMemory*(__thiscall* GetFrameMemory)(ShaderSystem*);
        }* vtable;
    };

    GameRef<ShaderSystem*> Shaders;

    void SetDecalStencil(SafetyHookContext& regs)
    {
        auto& view = *reinterpret_cast<const ViewBlock**>(regs.esp + 0x54);
        ShaderSystem* shaders = Shaders;
        const auto memory = shaders->vtable->GetFrameMemory(shaders);
        const auto block = reinterpret_cast<DecalBlock*>(memory->base + _InterlockedExchangeAdd(&memory->used, sizeof(DecalBlock)));
        block->view = *view;
        block->stencil = *view->stencil;
        block->stencil.readMask |= 8;
        block->stencil.writeMask = 0;
        block->view.stencil = &block->stencil;
        view = &block->view;
    }
}

// The police car that Jack takes in Chicago has its siren and emergency lights on. The scene in which he drives off turns
// the siren off, and with it the lights for the whole race. They now stay on. Other scenes, and the player's own switch for
// the siren, still turn off both.
namespace
{
    struct StoryEvent
    {
        uint8_t unused[12];
        const char* name;
    };

    struct StoryMode
    {
        uint8_t unused[16];
        const StoryEvent* event;
    };

    struct GameFlow
    {
        uint8_t unused[4];
        int32_t mode;
    };

    constexpr int32_t ModeStory = 2;

    GameRef<GameFlow*> Flow;
    GameRef<StoryMode*> Story;
    uintptr_t SceneSirenReturn = 0;

    void SetSirenLights(SafetyHookContext& regs)
    {
        const auto stack = reinterpret_cast<const uintptr_t*>(regs.esp);
        if (stack[1] != SceneSirenReturn || *reinterpret_cast<const float*>(&stack[2]) > 0.0f)
            return;

        GameFlow* flow = Flow;
        StoryMode* story = Story;
        if (flow->mode != ModeStory || std::string_view(story->event->name) != "_c4/Gameplay/TheRun/Challenges/10_5")
            return;

        const auto vehicle = regs.esi - 0xE0;
        const auto data = *reinterpret_cast<uintptr_t*>(vehicle + 0x14);
        // Without lights, only the siren is switched
        if (std::string_view(*reinterpret_cast<const char**>(data + 0xC4)) == "_c4/VEHICLES/NFS/FOR_POL_INT_11/KITS/FOR_POL_INT_11")
            regs.ecx = 0;
    }
}

// The sounds of scenes are loaded first and started later. One that is started before it has finished loading isn't playing
// in the next update, so the game takes it for a sound that has ended and adds it a second time. At 30 frames per second
// the next update almost always comes after the loading.
namespace
{
    constexpr uint32_t SoundPrepared = 0x10000000;

    void QueueNextSound(SafetyHookContext& regs)
    {
        // Leaves the function, as for a sound that already has a next one
        if (*reinterpret_cast<uint32_t*>(regs.esi + 120) & SoundPrepared)
            regs.eflags &= ~0x40u;
    }
}

// Setting a member of a menu script object first finds the member's slot, then runs the object's watch handlers for it,
// then writes the value to the slot. A handler that adds members can make the member table grow: the table is moved,
// and the value goes to the old one, which is free by then and soon used by something else (post-race menus). The slot
// is found again after the handlers; a member they removed is added anew.
namespace
{
    struct MemberSlot
    {
        uintptr_t* members;
        int32_t index;
    };

    struct MemberTable
    {
        int32_t count;
        int32_t sizeMask;
    };

    constexpr size_t MemberSize = 24;
    constexpr size_t MemberValue = 16;

    void(__fastcall* FindMember)(uintptr_t* members, void* edx, MemberSlot* slot, void* name, int caseSensitive) = nullptr;

    void FindMemberAgain(SafetyHookContext& regs)
    {
        const auto object = regs.ebp;
        auto& value = *reinterpret_cast<uintptr_t*>(regs.esp + 0x60);
        auto& slot = *reinterpret_cast<MemberSlot*>(regs.esp + 0x14);
        // +0x1C: the object's watch handlers
        if (!value || !*reinterpret_cast<uintptr_t*>(object + 0x1C))
            return;

        // +0x7C of the environment: the movie's script version, names are case-sensitive from 7 on
        MemberSlot found = {};
        FindMember(reinterpret_cast<uintptr_t*>(object + 0x0C), nullptr, &found, reinterpret_cast<void*>(regs.ebx), *reinterpret_cast<uint8_t*>(regs.esi + 0x7C) > 6);
        if (found.members && *found.members && found.index <= reinterpret_cast<MemberTable*>(*found.members)->sizeMask)
        {
            slot = found;
            value = *found.members + MemberSize * found.index + MemberValue;
        }
        else
            value = 0;
    }
}

// AI cars ask for their paths through a queue that works on one of them per tick. A car that leaves the AI goes out of
// all its lists but not out of this queue, which then writes to the memory of the car, or crashes when that is released
// already (leaving a race). The request leaves the queue where the car leaves the other lists of the same AI systems.
namespace
{
    // The game's own removal from a list: puts the nodes of the item back to the unused ones
    void(__thiscall* RemoveFromList)(uintptr_t list, uintptr_t* item);

    void RemovePathRequest(SafetyHookContext& regs)
    {
        auto request = regs.esi + 0x36EC;
        auto& queued = *reinterpret_cast<bool*>(request + 0x224);
        if (!queued)
            return;

        // ecx: the AI systems the car is taken out of, +0x30: their queue
        RemoveFromList(*reinterpret_cast<uintptr_t*>(regs.ecx + 0x30) + 8, &request);
        queued = false;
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

            pattern = hook::pattern("8B 0D ? ? ? ? 8B 11 8B 42 38 68 00 10 00 00 FF D0 50 8B CF");
            Shaders.SetAddress(*pattern.get_first<ShaderSystem**>(2));
            pattern = hook::pattern("8B 84 24 ? ? ? ? 8B 8B ? ? ? ? 8B 93 ? ? ? ? 8B F8 83 C0 70 C7 44 24 30 ? ? ? ? C7 44 24 3C 20 00 00 00");
            static auto DecalPassHook = safetyhook::create_mid(pattern.get_first(), SetDecalStencil);

            pattern = hook::pattern("8B 0D ? ? ? ? 83 79 04 02 75 ? 8B 0D ? ? ? ? E8");
            Flow.SetAddress(*pattern.get_first<GameFlow**>(2));
            Story.SetAddress(*pattern.get_first<StoryMode**>(14));
            pattern = hook::pattern("8B 87 A0 00 00 00 51 8B CE D9 1C 24 FF D0 E9");
            SceneSirenReturn = reinterpret_cast<uintptr_t>(pattern.get_first(14));
            pattern = hook::pattern("F3 0F 10 4C 24 04 0F 57 C0 0F 2F C8 56 8B F1 76 08 F3 0F 10 05 ? ? ? ? 8B 4E ? 85 C9 74 18");
            static auto SirenLightsHook = safetyhook::create_mid(pattern.get_first(0x3B), SetSirenLights);

            pattern = hook::pattern("56 8B F1 83 7E 48 00 0F 85 ? ? ? ? 8A 54 24 1C 84 D2 74 0B 66 83 7E 5C 00");
            static auto QueueNextSoundHook = safetyhook::create_mid(pattern.get_first(7), QueueNextSound);

            // Effect spawns at a transform, found by the code after the spawn that adds the effect to the table
            pattern = hook::pattern("8B F8 85 FF 74 11 8B 4D 08 6A FF 56 57 51 8B CB E8");
            shSpawnEffect = safetyhook::create_inline(pattern.get_first(-0x10F), SpawnEffect);

            pattern = hook::pattern("8B F8 85 FF 74 13 8B 4D 18 8B 55 08 51 56 57 52 8B CB E8");
            shSpawnEffectEx = safetyhook::create_inline(pattern.get_first(-0x10F), SpawnEffectEx);

            // The menus' memory allocator keeps the owning segment of each free block inside the block. A write
            // to an already released menu object can overwrite it; the block is then handed out without being
            // marked as used, and the next resize of it takes the text in it for free-list links (post-race
            // reward screens). The segment is taken from the page instead, as the allocator does for the
            // smallest blocks. Aligned allocations read it from the block the same way.
            pattern = hook::pattern("83 F8 01 76 0B 8B 77 08 89 74 24 10 85 F6 75 12");
            injector::WriteMemory<uint8_t>(pattern.get_first(3), 0xEB, true);
            pattern = hook::pattern("83 F8 01 76 0B 8B 5E 08 89 5C 24 24 85 DB 75 12");
            injector::WriteMemory<uint8_t>(pattern.get_first(3), 0xEB, true);

            pattern = hook::pattern("51 53 8D 54 24 ? 52 8D 4D 0C C6 44 24 ? 00 E8");
            FindMember = (decltype(FindMember))injector::GetBranchDestination(pattern.get_first(15)).as_int();
            pattern = hook::pattern("51 57 53 56 8D 4D F0 E8 ? ? ? ? 84 C0 74 08 8D 54 24 3C 89 54 24 68 83 7C 24 60 00");
            static auto SetMemberHook = safetyhook::create_mid(pattern.get_first(24), FindMemberAgain);

            pattern = hook::pattern("8B 41 5C 85 C0 74 ? 57 8B 7C 24 08 85 FF 74 ? 56 8D 70 04 8D 44 24 0C 50 8D 4E 04 89 7C 24 10 E8");
            RemoveFromList = (decltype(RemoveFromList))injector::GetBranchDestination(pattern.get_first(32)).as_int();
            pattern = hook::pattern("8D 96 A0 05 00 00 52 E8 ? ? ? ? 8B 86 E8 02 00 00");
            static auto RemoveCarHook = safetyhook::create_mid(pattern.get_first(), RemovePathRequest);

            // All sounds that play from the disk are read one after another, each read waiting for its data. Music is
            // read with low priority, after all textures and models that wait to be loaded, which holds up the reads of
            // speech behind it. The game loads while it waits for the next frame, so with less waiting than at 30 frames
            // per second this takes long enough for speech to stop in the middle of a line. All sounds get high priority.
            pattern = hook::pattern("39 7E 04 7F 0F 8B 0D ? ? ? ? E8 ? ? ? ? 84 C0 74 05 BF 01 00 00 00");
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

            // A stage played from Stage Select ends after its last timed part and gives the parts after it the same time,
            // by copying that part's record to theirs. The copy takes along the id at the start of the record, so the
            // stage's final record carries another part's id; the profile is loaded by the ids in the records, and after
            // a restart the stage has no final time and shows as locked. The copied record gets the id it's stored under.
            // record - 0x10: the id it's stored under in the map
            pattern = hook::pattern("B9 06 02 00 00 8B F3 F3 A5");
            static auto copyEnd = reinterpret_cast<uintptr_t>(pattern.get_first(9));
            static auto CopyRecordHook = safetyhook::create_mid(pattern.get_first(), [](SafetyHookContext& regs)
            {
                constexpr size_t RecordSize = 0x206 * 4;
                constexpr size_t IdSize = 16;
                auto record = reinterpret_cast<uint8_t*>(regs.edi);
                std::memcpy(record, reinterpret_cast<const uint8_t*>(regs.ebx), RecordSize);
                std::memcpy(record, record - IdSize, IdSize);
                regs.eip = copyEnd;
            });

            // The audio resampler turns a voice's pitch into a 16.16 step and limits it to 4. A pitch far out of range
            // overflows the conversion into a negative step, which passes the signed limit check; the voice then
            // gives no samples, the mixer waits for them forever and the game freezes. A negative step is limited
            // like any other step over 4.
            pattern = hook::pattern("8B 44 24 08 3D 00 00 04 00 7E 14 F3 0F 10 0D");
            static auto ResampleStepHook = safetyhook::create_mid(pattern.get_first(4), [](SafetyHookContext& regs)
            {
                if (static_cast<int32_t>(regs.eax) < 0)
                    regs.eax = 0x7FFFFFFF;
            });
        };
    }
} Fixes;

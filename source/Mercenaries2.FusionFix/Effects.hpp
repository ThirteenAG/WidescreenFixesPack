#pragma once

namespace MercenariesEffects
{
    struct Chunk
    {
        uint32_t type;
        int32_t offset;
        uint32_t size;
        int32_t parent;
        int32_t descendants;
    };

    struct Archive
    {
        uint32_t reserved[2];
        int32_t count;
        const uint8_t* data;
        const Chunk* chunks;
    };

    static thread_local const uint8_t* areas;
    static thread_local uint32_t areaBytes;
    static uintptr_t allocate;

    static void ReadAreas(SafetyHookContext& regs)
    {
        // The stock AREA reader only consumes the info child.
        const auto& archive = *reinterpret_cast<const Archive*>(regs.edi);
        const auto index = static_cast<int32_t>(regs.ebx);
        areas = nullptr;
        const auto count = archive.chunks[index].descendants;
        for (int32_t i = 1; i <= count && i < archive.count - index; ++i)
        {
            const auto& chunk = archive.chunks[index + i];
            if (chunk.type == 0x61746164 && chunk.offset >= 0 && chunk.size)
            {
                areas = archive.data + chunk.offset;
                areaBytes = chunk.size;
                break;
            }
        }
    }

    static void StoreAreas(SafetyHookContext& regs)
    {
        // Each triangle strip has two more indices than half-precision areas.
        auto count = *reinterpret_cast<const uint32_t*>(regs.edi);
        auto source = areas;
        areas = nullptr;
        if (!source || count < 3 || areaBytes / 2 != count - 2)
            return;

        auto bytes = areaBytes;
        void* copy;
        __asm
        {
            push 1
            push bytes
            xor eax, eax
            xor ecx, ecx
            call dword ptr [allocate]
            add esp, 8
            mov copy, eax
        }
        if (copy)
        {
            memcpy(copy, source, bytes);
            *reinterpret_cast<void**>(regs.edi + 0x14) = copy;
        }
    }

    static void Init()
    {
        auto load = hook::pattern("8B C3 E8 ? ? ? ? C6 44 24 60 01 E9 ? ? ? ? 8D 4C 24 18 51 8D 95 10 01 00 00");
        auto indices = hook::pattern("8B 07 33 C9 BA 02 00 00 00 F7 E2 0F 90 C1 6A 01 F7 D9 0B C1 50 33 C0 33 C9 E8");
        allocate = injector::GetBranchDestination(indices.get_first(25)).as_int();
        static auto store = safetyhook::create_mid(indices.get_first(), StoreAreas);
        static auto read = safetyhook::create_mid(load.get_first(), ReadAreas);
    }
}

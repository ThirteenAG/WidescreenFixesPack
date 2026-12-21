#pragma once
#include "Shared/Console/Debug/PortableStories.hpp"

#include "Shared/Console/Debug/PortableSpots.hpp"

namespace lcsws::debug
{
using namespace emu_debug;
inline uintptr_t entity()
{
    auto vehicle = injector::cstd<uintptr_t()>::call(Address<0x89D57B4>());
    return vehicle ? vehicle : injector::cstd<uintptr_t()>::call(Address<0x89D58B0>());
}
bool apply(const Command& command);

inline void update(void* padData, int index)
{
    decode.fun(padData, index);
    const auto now = sceKernelGetSystemTimeLow();
    const auto elapsed = (now - lastTime) / 1000;
    lastTime = now;
    auto* bytes = static_cast<uint8_t*>(padData);
    if (input(!bytes[134] && !*reinterpret_cast<uint8_t*>(Address<0x8B8EE20>() + 0x131)
        && !*reinterpret_cast<uint8_t*>(Address<0x8B833A0>() + 0x75), elapsed))
    {
        std::memset(bytes + 2, 0, 48);
        std::memset(bytes + 52, 0, 48);
        std::memset(bytes + 102, 0, 20);
        std::memset(bytes + 138, 0, 8);
    }
}

inline uintptr_t clockSetter;
inline void start()
{
    constexpr uint32_t padWords[]{0x27bdffe0, 0xafbf0010, 0x0c000000, 0x2025, 0x402025, 0x0c000000,
        0x2825, 0x0c000000, 0x34040001, 0x0c000000, 0x24440002, 0x0c000000, 0x34040001, 0x0c000000, 0x24440034};
    constexpr uint8_t padMasks[]{0,0,2,0,0,2,0,2,0,2,0,2,0,2,0};
    constexpr uint32_t viewWords[]{0xe48c0018,0xc60c0000,0xe48c0000,0xc60c0004,0xe48c0004,
        0xc60c0008,0xe48c0008,0x0c000000,0,0x0c000000,0x02602025};
    constexpr uint8_t viewMasks[]{0,0,0,0,0,0,0,2,0,2,0};
    constexpr uint32_t clockWords[]{0x308400ff, 0x34060018, 0x0086001a, 0x30a500ff, 0x3404003c,
        0x3c060000, 0xa4c00000, 0x3c060000, 0x8cc60000, 0x3c070000, 0xace60000};
    constexpr uint8_t clockMasks[]{0,0,0,0,0,1,1,1,1,1,1};
    clockSetter = console::findUnique({pattern.text_addr, reinterpret_cast<const uint8_t*>(pattern.text_addr),
        pattern.text_size, console::portable::gameGP},
        {0,0,clockWords,clockMasks,11,0,0,0,0,console::AddressKind::Code});
    if (Address<0x8B5E148>() == 0x8B5E148)
    {
        hours = 0x8B5E1A8;
        minutes = 0x8B5E1A9;
        scale = 0x8B5E158;
        weather = 0x8B5E508;
    }
    actor = entity;
    setup("Liberty City Stories", clockSetter != 0);
    if (!CheatsAvailable() ||
        !install({0,0,padWords,padMasks,15,40,20,0,0,console::AddressKind::Code},
                 {0,0,viewWords,viewMasks,11,3,28,0,0,console::AddressKind::Code}, update))
        logger.Write("Debug menu unavailable: unsupported game profile.\n");
}
}

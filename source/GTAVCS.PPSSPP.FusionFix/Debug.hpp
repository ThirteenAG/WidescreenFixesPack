#pragma once
#include "Shared/Console/Debug/PortableStories.hpp"

#include "Shared/Console/Debug/PortableSpots.hpp"

namespace vcsws::debug
{
using namespace emu_debug;
inline uintptr_t entity()
{
    auto vehicle = injector::cstd<uintptr_t()>::call(Address<0x89602C8>());
    return vehicle ? vehicle : injector::cstd<uintptr_t()>::call(Address<0x8960424>());
}
bool apply(const Command& command);

inline void update(void* padData, int index)
{
    decode.fun(padData, index);
    const auto now = sceKernelGetSystemTimeLow();
    const auto elapsed = (now - lastTime) / 1000;
    lastTime = now;
    auto* bytes = static_cast<uint8_t*>(padData);
    if (input(!bytes[154] && !*reinterpret_cast<uint8_t*>(Address<0x8BC9100>() + 0x20)
        && !*reinterpret_cast<uint8_t*>(Address<0x8BC7E30>() + 0x804), elapsed))
    {
        std::memset(bytes + 2, 0, 48);
        std::memset(bytes + 52, 0, 48);
        std::memset(bytes + 102, 0, 40);
        std::memset(bytes + 158, 0, 8);
    }
}

inline uintptr_t clockSetter;
inline void start()
{
    constexpr uint32_t padWords[]{0x27bdfff0, 0xafbf0000, 0x0c000000, 0x2025, 0x402025, 0x0c000000,
        0x2825, 0x0c000000, 0x34040001, 0x0c000000, 0x24440002, 0x0c000000, 0x34040001, 0x0c000000, 0x24440034};
    constexpr uint8_t padMasks[]{0,0,2,0,0,2,0,2,0,2,0,2,0,2,0};
    constexpr uint32_t viewWords[]{0xe44c0018,0xc60c0000,0xe44c0000,0xc60c0004,0xe44c0004,
        0xc60c0008,0xe44c0008,0x0c000000,0x00402025,0x0c000000,0x02202025};
    constexpr uint8_t viewMasks[]{0,0,0,0,0,0,0,2,0,2,0};
    constexpr uint32_t clockWords[]{0x308400ff, 0x34060018, 0x0086001a, 0x30a500ff, 0x3404003c,
        0x8f860000,0xaf860000,0xa7800000,0x3010,0,0,0x00a4001a};
    constexpr uint8_t clockMasks[]{0,0,0,0,0,1,1,1,0,0,0,0};
    const console::NativeImage image{pattern.text_addr, reinterpret_cast<const uint8_t*>(pattern.text_addr),
        pattern.text_size, console::portable::gameGP};
    clockSetter = console::findUnique(image, {0,0,clockWords,clockMasks,12,0,0,0,0,console::AddressKind::Code});
    if (Address<0x8BB3B5C>() == 0x8BB3B5C)
    {
        hours = 0x8BB3B40;
        minutes = 0x8BB3B41;
        scale = 0x8BB3B58;
        weather = 0x8BB458C;
    }
    actor = entity;
    setup("Vice City Stories", clockSetter != 0);
    if (!install({0,0,padWords,padMasks,15,40,20,0,0,console::AddressKind::Code},
                 {0,0,viewWords,viewMasks,11,3,28,0,0,console::AddressKind::Code}, update))
        logger.Write("Debug menu unavailable: unsupported game profile.\n");
}
}

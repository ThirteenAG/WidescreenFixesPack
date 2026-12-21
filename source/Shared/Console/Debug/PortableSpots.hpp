#pragma once
#include "Link.hpp"

namespace emu_debug
{
// Each PSP virtual entry holds a signed this adjustment and a game function.
template<unsigned Offset> bool teleport(uintptr_t entity, float* target)
{
    const uintptr_t table = *reinterpret_cast<const uintptr_t*>(entity + 0x5C);
    if ((table & 3) || table < 0x08800000 || table >= 0x0A000000 - Offset - 8) return false;
    const auto adjustment = *reinterpret_cast<const int16_t*>(table + Offset);
    const auto fn = *reinterpret_cast<const uintptr_t*>(table + Offset + 4);
    if ((fn & 3) || fn < pattern.text_addr || fn - pattern.text_addr >= pattern.text_size) return false;
    injector::cstd<void(uintptr_t, float*)>::call(fn, entity + adjustment, target);
    return true;
}
}

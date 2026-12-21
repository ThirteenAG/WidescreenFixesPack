#pragma once
#include "Controls.hpp"
#include "Settings.hpp"
#include "Shared/Console/Debug/EEStories.hpp"

namespace vcs::debug
{
inline emu_debug::EEStories overlay;
void resetCheats();
bool cheat(unsigned id);

inline uintptr_t player()
{
    return reinterpret_cast<uintptr_t (*)()>(0x24A430)();
}

inline bool ready()
{
    return !MenuActive() && !*reinterpret_cast<const uint32_t*>(address::camera + 2116) && player();
}

inline bool move(uintptr_t entity, float* point)
{
    const auto table = *reinterpret_cast<const uintptr_t*>(entity + 0x5C);
    if ((table & 3) || table < 0x481880 || table >= 0x491FF8 - 0x40) return false;
    const auto fn = *reinterpret_cast<const uintptr_t*>(table + 0x3C);
    if (fn != 0x20B3D8 && fn != 0x1402D8 && fn != 0x33D388 && fn != 0x1A3498) return false;
    reinterpret_cast<void (*)(uintptr_t, float*)>(fn)(entity, point);
    return true;
}

inline uintptr_t entity()
{
    const auto vehicle = reinterpret_cast<uintptr_t (*)()>(0x24A2D0)();
    return vehicle ? vehicle : player();
}

inline bool apply(const emu_debug::Command& command)
{
    if (!ready()) return false;
    return emu_debug::apply(command, entity(), move, reinterpret_cast<void (*)(int, int)>(0x228750), cheat);
}

inline bool sample(Pad* pad)
{
    const auto generation = *reinterpret_cast<const volatile uint32_t*>(&PCSX2FStateLoadGeneration);
    if (!overlay.sample(pad, input, generation, settings.sixtyFPS, ready, apply)) return false;
    resetCheats();
    return true;
}

inline uintptr_t publish(uintptr_t node) { return overlay.upload(node); }
inline void install()
{
    emu_debug::hours = 0x4CD148;
    emu_debug::minutes = 0x4CD149;
    emu_debug::scale = 0x4CD168;
    emu_debug::weather = 0x4CD608;
    overlay.install(0x37AE54, publish, entity, "Vice City Stories");
}
}

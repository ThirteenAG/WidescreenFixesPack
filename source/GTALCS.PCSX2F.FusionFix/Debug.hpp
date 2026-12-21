#pragma once
#include "Controls.hpp"
#include "Settings.hpp"
#include "Shared/Console/Debug/EEStories.hpp"

namespace lcs::debug
{
inline emu_debug::EEStories overlay;
void resetCheats();
bool cheat(unsigned id);

inline uintptr_t player()
{
    return reinterpret_cast<uintptr_t (*)()>(0x107368)();
}

inline bool ready()
{
    return !MenuActive() && !*reinterpret_cast<const uint32_t*>(address::camera + 0xE4) && player();
}

inline bool move(uintptr_t entity, float* point)
{
    const auto table = *reinterpret_cast<const uintptr_t*>(entity + 0x5C);
    if ((table & 3) || table < 0x3865E4 || table >= 0x3D93C4 - 0x70) return false;
    const auto adjust = *reinterpret_cast<const int16_t*>(table + 0x68);
    const auto fn = *reinterpret_cast<const uintptr_t*>(table + 0x6C);
    if (fn != 0x1E9ED0 && fn != 0x12E5C0 && fn != 0x15D170 && fn != 0x182B30) return false;
    reinterpret_cast<void (*)(uintptr_t, float*)>(fn)(entity + adjust, point);
    return true;
}

inline uintptr_t entity()
{
    const auto vehicle = reinterpret_cast<uintptr_t (*)()>(0x107278)();
    return vehicle ? vehicle : player();
}

inline bool apply(const emu_debug::Command& command)
{
    if (!ready()) return false;
    return emu_debug::apply(command, entity(), move, reinterpret_cast<void (*)(int, int)>(0x1F87E0), cheat);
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
    emu_debug::hours = 0x3D9B74;
    emu_debug::minutes = 0x3D9B80;
    emu_debug::scale = 0x3D9CE4;
    emu_debug::weather = 0x3DA190;
    overlay.install(0x291A14, publish, entity, "Liberty City Stories");
}
}

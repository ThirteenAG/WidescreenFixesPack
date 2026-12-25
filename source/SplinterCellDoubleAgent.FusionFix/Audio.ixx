module;

#include "stdafx.h"

export module Audio;

export void InitAudio()
{
    // The sounds of an actor that goes away were taken out of a list by a pointer into the same list. The list can move
    // when it gets shorter, and the game then read freed memory. The actor itself is at the same place all the time.
    auto pattern = hook::module_pattern(GetModuleHandleW(L"DareAudio.dll"), "8D 73 6C 8D 1C 82 75 ? 33 FF");
    uint8_t actorArgument[] = { 0x8D, 0x5D, 0x08 }; // lea ebx, [ebp+8]
    injector::WriteMemoryRaw(pattern.get_first(3), actorArgument, sizeof(actorArgument), true);
}

module;

#include "stdafx.h"

export module Loading;

// The game keeps its main, disk and sound threads on one processor. While a level, sound or script file loads, the
// main thread asks again and again whether the file is ready and never waits, so the disk thread that has to read it
// may not get the processor: the game then stands still at the start or in a loading screen.
class Loading
{
    static inline SafetyHookInline FileReadyHook;

    static bool __fastcall FileReady(void* file, void*)
    {
        const auto ready = FileReadyHook.unsafe_thiscall<bool>(file);
        // Asked too early: the disk thread's turn.
        if (!ready)
            SwitchToThread();
        return ready;
    }

public:
    Loading()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("53 56 57 8B F9 8B 47 04 8D 77 04 8B CE FF 10 83 7F 18 00 8B 16 8B CE 0F 94 C3"); // 0x6E50E0
            FileReadyHook = safetyhook::create_inline(pattern.get_first(), FileReady);
        };
    }
} Loading;

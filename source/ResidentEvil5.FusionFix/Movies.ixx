module;

#include <stdafx.h>

export module Movies;

// The game's movies (movie\*.wmv). A thread of the player decodes pictures and sound into two queues; when the sound queue
// runs empty, the game seeks to the current time and fills both again.

namespace
{
    // The event data of the opening (subtitles, credits) counts the frames of its 29.97 fps movie
    constexpr float EventFrameRate = float(10000000.0 / 333667.0);

    thread_local bool SampleStored = false;

    // The player's thread waits a millisecond after every sample. Above 30 fps these waits take time that decoding needs,
    // so it waits only when there was nothing to store: the queues are full, the movie is paused or has ended
    void WINAPI WaitForRoom(DWORD ms)
    {
        if (!std::exchange(SampleStored, false))
            Sleep(ms);
    }
    auto WaitForRoomPtr = &WaitForRoom;

    float __fastcall GetEventFrameRate(void* movie, void* edx)
    {
        return EventFrameRate;
    }
}

export namespace Movies
{
    void Init()
    {
        auto wait = hook::pattern("8B 3D ? ? ? ? 8B FF 8B 46 30 E8 ? ? ? ? 6A 01 FF D7");
        injector::WriteMemory(wait.get_first(2), &WaitForRoomPtr, true);

        auto store = hook::pattern("51 3B 8E AC 01 00 00 0F 85");
        static SafetyHookMid StoreHook = safetyhook::create_mid(store.get_first(), [](SafetyHookContext& regs)
        {
            SampleStored = true;
        });

        // While it seeks (10) and until it plays again (11), the movie was cleared to black. It keeps its last picture, as
        // when pausing (5) and paused (6)
        auto draw = hook::pattern("8B 47 20 83 F8 05 0F 84 ? ? ? ? 83 F8 06");
        static SafetyHookMid DrawHook = safetyhook::create_mid(draw.get_first(3), [](SafetyHookContext& regs)
        {
            if (regs.eax == 10 || regs.eax == 11)
                regs.eax = 6;
        });

        // The opening's events follow the movie's time, counted in the movie's own frames: at 60 fps the subtitles and
        // credits ran at double speed
        auto rate = hook::pattern("89 86 E8 00 00 00 E8 ? ? ? ? D9 96 E4 00 00 00");
        injector::MakeCALL(rate.get_first(6), GetEventFrameRate, true);
    }
}

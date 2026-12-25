module;

#include <stdafx.h>
#include <intrin.h>

export module FrameTimer;

// The game's frame timer counts seconds from the start of the PC, and Direct3D leaves the processor in single precision:
// after some days without a restart the steps between two values are longer than a frame. Here it counts from the moment
// the timer is started.

namespace
{
    struct Timer
    {
        double frequency;       // counts per second
        double start;           // seconds
        double elapsed;         // seconds since the start
        double delta;           // seconds between the last two updates
        uint32_t useTimeStamp;  // 0: QueryPerformanceCounter
        uint32_t tickCount;
        int64_t startCount;
    };
    static_assert(sizeof(Timer) == 48);

    SafetyHookInline shStart{};
    SafetyHookInline shUpdate{};

    int64_t Counter()
    {
        LARGE_INTEGER value{};
        QueryPerformanceCounter(&value);
        return value.QuadPart;
    }

    void __cdecl Start(Timer* timer)
    {
        LARGE_INTEGER frequency{};
        QueryPerformanceFrequency(&frequency);
        *timer = {};
        timer->frequency = static_cast<double>(frequency.QuadPart);
        timer->startCount = Counter();
    }

    // Waits until the frame has taken the given time
    void __cdecl Update(Timer* timer, float shortest)
    {
        const double previous = timer->elapsed;
        for (;;)
        {
            timer->elapsed = static_cast<double>(Counter() - timer->startCount) / timer->frequency;
            timer->delta = timer->elapsed - previous;
            if (timer->delta >= shortest)
                break;
            _mm_pause();
        }
    }
}

class FrameTimer
{
public:
    FrameTimer()
    {
        WFP::onInitEvent() += []()
        {
            auto pattern = hook::pattern("55 8B EC 83 E4 F8 83 EC 14 53 56 57 E8 ? ? ? ? 8B 75 08 8B D0 C1 EA 04");
            shStart = safetyhook::create_inline(pattern.get_first(), Start);
            pattern = hook::pattern("55 8B EC 83 E4 F8 83 EC 28 D9 45 0C 53 8B 1D ? ? ? ? DD 5C 24 24 56");
            shUpdate = safetyhook::create_inline(pattern.get_first(), Update);
        };
    }
} FrameTimer;

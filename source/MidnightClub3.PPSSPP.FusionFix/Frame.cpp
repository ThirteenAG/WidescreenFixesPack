#include "Game.hpp"
extern "C"
{
#include <pspdisplay.h>
#include <pspge.h>
#include <pspintrman.h>
#include <psppower.h>
}

// The game hands each finished display list to its vertical blank handler. A
// list that is ready just after a blank waits almost a whole refresh, which
// halves the frame rate. At 60 FPS such a list starts at once, at most one per
// refresh. At 30 FPS a race starts a list on every second refresh.
namespace mcdub
{
namespace
{
uintptr_t blankCount, pendingList, listCallback, fixedStep;
unsigned lastStart;
} // namespace

void ApplyFrameRate()
{
    const int clock = fullRate ? 333 : 222;
    if (scePowerGetCpuClockFrequencyInt() != clock)
        scePowerSetClockFrequency(clock, clock, clock / 2);
}

// The front end advances by a fixed 1/60 s, so it always runs at 60.
static bool FullRate()
{
    return fullRate || at<uint8_t>(fixedStep);
}

void BeginFramePacing()
{
    if (FullRate())
        return;
    for (int i = 0; i < 2 && at<volatile unsigned>(blankCount) - lastStart < 1; ++i)
        sceDisplayWaitVblankStart();
}

void EndFramePacing()
{
    uint32_t list = 0;
    const int state = sceKernelCpuSuspendIntr();
    const auto blank = at<volatile unsigned>(blankCount);
    if (at<volatile uint32_t>(pendingList))
    {
        if (FullRate() && blank != lastStart)
        {
            list = at<uint32_t>(pendingList);
            at<uint32_t>(pendingList) = 0;
            lastStart = blank;
        }
        else
        {
            lastStart = blank + 1;
        }
    }
    else
    {
        lastStart = blank;
    }
    sceKernelCpuResumeIntr(state);
    if (list)
        sceGeListEnQueue(reinterpret_cast<void*>(list), nullptr, at<int>(listCallback), nullptr);
}

void InstallFrame()
{
    const auto handler = pattern.get_first("E0 FF BD 27 10 00 BF AF ?? ?? 84 8F", 0);
    const auto clock = pattern.get_first("E0 FF BD 27 10 00 B4 E7 14 00 B6 E7", 0);
    const auto global = [](uintptr_t instruction) {
        return gameGP + int16_t(injector::ReadMemory<uint16_t>(instruction));
    };
    blankCount = global(handler + 8);
    pendingList = global(handler + 20);
    listCallback = global(handler + 32);
    fixedStep = global(clock + 88);
    if (fullRate)
        ApplyFrameRate();
}
} // namespace mcdub

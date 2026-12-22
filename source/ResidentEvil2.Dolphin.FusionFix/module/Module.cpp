// Runs on the console's processor, inside the game. The plugin finds the addresses in the running game and writes them
// into Data; the module hooks the game there. The hooks read the settings each time they are called.
#include <dolphin/module/safetyppc.hpp>
#include "ModuleData.h"

extern "C"
{
    volatile ModuleData Data;
}

// The start-up screens fade by 0x400 of 0x8000 per frame
injector::hook_back<void (*)(int, int, int, int, int, int)> hbFadeStartupScreen;
void FadeStartupScreenHook(int a, int step, int c, int d, int e, int f)
{
    hbFadeStartupScreen.fun(a, Data.skipIntro ? step * 16 : step, c, d, e, f);
}

// The title movie, 0 when it is over
injector::hook_back<int (*)()> hbMovieState;
int MovieStateHook()
{
    return Data.skipIntro ? 0 : hbMovieState.fun();
}

safetyppc::MidHook shDoorAnimation;

void InstallHooks()
{
    for (const auto& call : Data.startupFadeCalls)
    {
        if (call)
            hbFadeStartupScreen.fun = injector::MakeCALL(uint32_t(call), FadeStartupScreenHook).get();
    }
    if (Data.movieStateCall)
        hbMovieState.fun = injector::MakeCALL(uint32_t(Data.movieStateCall), MovieStateHook).get();
    if (Data.doorAnimationCheck && !injector::IsHooked(Data.doorAnimationCheck))
    {
        // Whether the door has an animation
        shDoorAnimation = safetyppc::create_mid(uint32_t(Data.doorAnimationCheck), [](safetyppc::Context& regs)
        {
            if (Data.doorSkip)
                regs.r0 = 0;
        }, { .floats = false });
    }
}

uint32_t installedChanges;

void ModuleStart()
{
}

void ModuleFrame()
{
    if (installedChanges != Data.changes)
    {
        installedChanges = Data.changes;
        InstallHooks();
    }

    // The game shows the violence warning and the licence notice for 120 frames each
    if (const auto screens = Data.startupScreens; screens && Data.skipIntro)
    {
        const int state = screens->state;
        if ((state == 1 || state == 5) && screens->framesLeft > 1)
            screens->framesLeft = 1;
    }

    Data.loading = Data.doorPhase && *Data.doorPhase == Data.doorPhaseLoading;
}

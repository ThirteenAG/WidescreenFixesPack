// Runs on the console's processor, inside the game. The plugin finds the addresses in the running game and writes them
// into Data; the module hooks the game there. The hooks read the settings each time they are called.
#include <dolphin/module/safetyppc.hpp>
#include "ModuleData.h"

extern "C"
{
    volatile ModuleData Data;
}

// The fades of the start-up screens
injector::hook_back<void (*)(int, int, int, int, int, int, int)> hbFadeScreen;
void FadeScreenHook(int a, int b, int c, int d, int e, int f, int frames)
{
    hbFadeScreen.fun(a, b, c, d, e, f, Data.skipIntro ? 1 : frames);
}

// The warning screen waits for the title in steps of 60 frames
injector::hook_back<void (*)(int)> hbWaitFrames;
void WaitFramesHook(int frames)
{
    hbWaitFrames.fun(Data.skipIntro ? 1 : frames);
}

// The title movie, a task of its own
injector::hook_back<void (*)(int)> hbStartTask;
void StartTitleMovieHook(int task)
{
    if (!Data.skipIntro)
        hbStartTask.fun(task);
}

safetyppc::MidHook shNoticeFrames[4];
safetyppc::MidHook shLogoFrames[4];

// The door animation, called through the game's task table
safetyppc::InlineHook shDoorTask;
void DoorTaskHook()
{
    if (!Data.doorSkip)
        shDoorTask.call();
}

void InstallHooks()
{
    for (const auto& call : Data.fadeCalls)
    {
        if (call)
            hbFadeScreen.fun = injector::MakeCALL(uint32_t(call), FadeScreenHook).get();
    }
    if (Data.waitCall)
        hbWaitFrames.fun = injector::MakeCALL(uint32_t(Data.waitCall), WaitFramesHook).get();
    if (Data.titleMovieCall)
        hbStartTask.fun = injector::MakeCALL(uint32_t(Data.titleMovieCall), StartTitleMovieHook).get();
    for (int i = 0; i < 4; ++i)
    {
        if (Data.noticeFrames[i] && !injector::IsHooked(Data.noticeFrames[i]))
        {
            shNoticeFrames[i] = safetyppc::create_mid(uint32_t(Data.noticeFrames[i]), [](safetyppc::Context& regs)
            {
                regs.r30 = Data.skipIntro ? 1 : 120;
            }, { .floats = false, .execute_original = false });
        }
        if (Data.logoFrames[i] && !injector::IsHooked(Data.logoFrames[i]))
        {
            shLogoFrames[i] = safetyppc::create_mid(uint32_t(Data.logoFrames[i]), [](safetyppc::Context& regs)
            {
                regs.r31 = Data.skipIntro ? 1 : 120;
            }, { .floats = false, .execute_original = false });
        }
    }
    if (Data.doorTask && !injector::IsHooked(Data.doorTask))
        shDoorTask = safetyppc::create_inline(uint32_t(Data.doorTask), DoorTaskHook);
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

    Data.loading = Data.doorPhase && *Data.doorPhase == Data.doorPhaseLoading;
}

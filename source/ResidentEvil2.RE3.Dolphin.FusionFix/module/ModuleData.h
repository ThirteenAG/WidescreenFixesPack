#pragma once
#include <dolphin/module/module.h>

// Resident Evil 2's start-up screens
struct StartupScreens
{
    uint8_t gap00[0x1C];
    int32_t state;              // 1: violence warning, 5: licence notice
    uint8_t gap20[0x0C];
    int32_t framesLeft;
};

// Shared by the plugin and the module
struct ModuleData
{
    // Settings, written by the plugin whenever they change
    GameWord skipIntro;
    GameWord doorSkip;

    // Addresses in the running game, 0 until the plugin has found them.
    // Resident Evil 2
    GameWord startupFadeCalls[8];               // the fades of the warning and the licence notice
    GameWord movieStateCall;                    // the call that reads whether the title movie is over
    GameWord doorAnimationCheck;                // cmplwi r0, 0: whether the door has an animation
    GAME_POINTER(volatile StartupScreens, startupScreens);
    // Resident Evil 3
    GameWord fadeCalls[8];                      // the fades of the start-up screens
    GameWord noticeFrames[4];                   // li r30, 120: how long the licence notice stays
    GameWord logoFrames[4];                     // li r31, 120: how long the logo stays
    GameWord waitCall;                          // the warning waits for the title in steps of 60 frames
    GameWord titleMovieCall;                    // starts the task of the title movie
    GameWord doorTask;                          // the function of the door animation
    // Both
    GAME_POINTER(volatile uint32_t, doorPhase);
    GameWord doorPhaseLoading;                  // the value of doorPhase while the next room is loaded
    GameWord changes;                           // counts up when the hooks have to be set (again)

    // Written by the module
    GameWord loading;                           // 1 while the game loads the next room
};

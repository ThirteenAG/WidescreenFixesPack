#pragma once
#include <dolphin/module/module.h>

// Shared by the plugin and the module
struct ModuleData
{
    // Settings, written by the plugin whenever they change
    GameWord skipIntro;
    GameWord doorSkip;

    // Addresses in the running game, 0 until the plugin has found them
    GameWord fadeCalls[8];                      // the fades of the start-up screens
    GameWord noticeFrames[4];                   // li r30, 120: how long the licence notice stays
    GameWord logoFrames[4];                     // li r31, 120: how long the logo stays
    GameWord waitCall;                          // the warning waits for the title in steps of 60 frames
    GameWord titleMovieCall;                    // starts the task of the title movie
    GameWord doorTask;                          // the function of the door animation
    GAME_POINTER(volatile uint32_t, doorPhase);
    GameWord doorPhaseLoading;                  // the value of doorPhase while the next room is loaded
    GameWord changes;                           // counts up when the hooks have to be set (again)

    // Written by the module
    GameWord loading;                           // 1 while the game loads the next room
};

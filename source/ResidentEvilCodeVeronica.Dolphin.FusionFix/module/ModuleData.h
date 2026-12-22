#pragma once
#include <dolphin/module/module.h>

// The game's main structure
struct GameState
{
    uint8_t gap00000[0x58];
    uint32_t tasks;             // a bit for each task that runs every frame
    uint8_t gap0005C[0x0C];
    uint32_t status;            // bit 0: the player goes through a door
    uint8_t gap0006C[0x1B090];
    uint8_t loadRequest;        // 2: leaves the room, 4: loads the next room
    uint8_t gap1B0FD[0xF4F2];
    uint8_t doorAnimation;      // 0xFF: the door has no animation
    uint8_t doorStep;           // 0: the door task begins
};

// The screens before the title: the licence notice, the violence warning and the Sofdec and ADX logos, drawn from an
// interrupt while the game loads its first files
struct StartupScreens
{
    uint8_t gap00[0x74];
    int32_t showing;
};

// The menus before the game, also used by the start-up screens
struct MenuState
{
    uint8_t gap00[0x04];
    int32_t step;               // 19: a start-up screen has faded out
    uint8_t gap08[0x8F];
    uint8_t fade;               // 0: no fade runs
    uint8_t gap98;
    uint8_t picture;            // 0 to 2: the start-up screens
};

// Shared by the plugin and the module
struct ModuleData
{
    // Settings, written by the plugin whenever they change
    GameWord skipIntro;
    GameWord doorSkip;

    // Addresses in the running game, 0 until the plugin has found them
    GAME_POINTER(uint32_t, openingMovieCall);   // the call of the function that shows the logo and the title movie
    GAME_POINTER(void, doorTask);               // the function of the door between two rooms
    GAME_POINTER(GameState* volatile, game);
    GAME_POINTER(volatile StartupScreens* volatile, startupScreens);
    GAME_POINTER(volatile MenuState, menu);
    GameWord changes;                           // counts up when the hooks have to be set (again)

    // Written by the module
    GameWord loading;                           // 1 while the game loads the next room

    // The free camera of the developer overlay, only set by the plugin's Debug build
    GAME_POINTER(void, cameraApply);            // sets the camera's matrices from its place and angles
    GAME_POINTER(volatile uint32_t, camera);    // the camera, read as words
    GameWord flying;                            // 1 while the free camera replaces the game's
    GameWord view[7];                           // its place (3 floats), angles (3 of 65536 a turn) and field of view
};

#ifdef __powerpc__
static_assert(__builtin_offsetof(GameState, loadRequest) == 0x1B0FC);
static_assert(__builtin_offsetof(GameState, doorAnimation) == 0x2A5EF);
static_assert(__builtin_offsetof(MenuState, fade) == 0x97);
#endif

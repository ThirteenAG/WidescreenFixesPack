// Runs on the console's processor, inside the game. The plugin finds the addresses in the running game and writes them
// into Data; the module hooks the game there. The hooks read the settings each time they are called.
#include <dolphin/module/safetyppc.hpp>
#include "ModuleData.h"

extern "C"
{
    volatile ModuleData Data;
}

// The Capcom logo and the title movie, 1 when they are over
injector::hook_back<int (*)()> hbOpeningMovie;
int OpeningMovieHook()
{
    if (Data.skipIntro && Data.menu->step == 0)
        return 1;
    return hbOpeningMovie.fun();
}

// The door between two rooms: the game has doors without an animation, which only wait until the room has faded out
safetyppc::InlineHook shDoorTask;
void DoorTaskHook()
{
    if (Data.doorSkip)
    {
        const auto game = *Data.game;
        if (game->doorStep == 0)
            game->doorAnimation = 0xFF;
    }
    shDoorTask.call();
}

// The free camera: the place, the angles and the field of view the camera is built from are replaced while the overlay
// flies, and given back when it stops. What the game changes meanwhile is kept for then. Only words are copied.
safetyppc::InlineHook shCameraApply;
constexpr uint32_t CameraWords = 11;
constexpr uint16_t cameraOffsets[CameraWords] = { 0x0C, 0x10, 0x14, 0x48, 0x4C, 0x50, 0x54, 0x58, 0x5C, 0x6C, 0x84 };
uint32_t cameraSaved[CameraWords];
uint32_t cameraWritten[CameraWords];
bool cameraFlying;

void CameraApplyHook()
{
    volatile uint32_t* camera = Data.camera;
    auto word = [camera](uint32_t i) -> volatile uint32_t& { return camera[cameraOffsets[i] / 4]; };
    if (Data.flying)
    {
        // The eye, no offset, the angles, no distance behind the eye, the field of view
        const uint32_t view[CameraWords] = { Data.view[0], Data.view[1], Data.view[2], 0, 0, 0, Data.view[3], Data.view[4],
            Data.view[5], 0, Data.view[6] };
        for (uint32_t i = 0; i < CameraWords; ++i)
        {
            if (!cameraFlying || word(i) != cameraWritten[i])
                cameraSaved[i] = word(i);
            cameraWritten[i] = view[i];
            word(i) = view[i];
        }
        cameraFlying = true;
    }
    else if (cameraFlying)
    {
        for (uint32_t i = 0; i < CameraWords; ++i)
        {
            if (word(i) == cameraWritten[i])
                word(i) = cameraSaved[i];
        }
        cameraFlying = false;
    }
    shCameraApply.call();
}

void InstallHooks()
{
    if (Data.openingMovieCall)
        hbOpeningMovie.fun = injector::MakeCALL(Data.openingMovieCall, OpeningMovieHook).get();
    if (Data.doorTask && !injector::IsHooked(Data.doorTask))
        shDoorTask = safetyppc::create_inline(Data.doorTask, DoorTaskHook);
    if (Data.cameraApply && Data.camera && !injector::IsHooked(Data.cameraApply))
        shCameraApply = safetyppc::create_inline(Data.cameraApply, CameraApplyHook);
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

    // The start-up screens are drawn by the game's frame interrupt handler, which runs next: the last one has just
    // faded out, so it ends them itself
    if (Data.skipIntro && Data.startupScreens && Data.menu)
    {
        const auto screens = *Data.startupScreens;
        if (screens && screens->showing == 1)
        {
            Data.menu->picture = 2;
            Data.menu->fade = 0;
            Data.menu->step = 19;
        }
    }

    int loading = 0;
    if (Data.game)
    {
        if (const volatile GameState* game = *Data.game)
            loading = (game->status & 1) || game->loadRequest == 2 || game->loadRequest == 4;
    }
    Data.loading = loading;
}

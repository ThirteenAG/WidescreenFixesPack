#pragma once
#include <algorithm>
#include "Shared/FrameLimit.hpp"

// The Black Box engine loads files on the main thread: once per frame, the main loop takes one finished read, unpacks
// one file and lets the track streamer ask for the next few sections. A load is hundreds of such steps, so it took as
// long as that many frames, however fast the drive was. While the game loads, the steps go on for a part of every
// frame now, and the rest of the frame keeps the loading screen moving. The loops that wait for
// a load (MiniMainLoop) do the same.
namespace NFSLoading
{
    struct Loader
    {
        int(__cdecl* ServiceResources)() = nullptr;     // one step: a finished read and a loaded file
        void* TrackStreamer = nullptr;
        void(__fastcall* ServiceStreaming)(void* streamer) = nullptr;
        const int* ResourcesLoading = nullptr;
        const int* ReadsInProgress = nullptr;
        bool (*IsLoading)() = nullptr;                  // not in the menus, not in the world
        int (*FrameRate)() = nullptr;                   // the frame rate limit, 0 = none
    };

    inline Loader Game;

    // The MAIN.FPSLimit setting as frames per second; -2 is twice the monitor's refresh rate
    inline int Rate(int limit, HWND window)
    {
        return limit == -2 ? FrameLimit::MonitorRate(window) * 2 : FrameLimit::Rate(limit, window);
    }

    inline bool IsBusy()
    {
        return *Game.ResourcesLoading > 0 || *Game.ReadsInProgress > 0;
    }

    // Three quarters of a frame at the frame rate limit, but enough to get something done at a high one
    inline int64_t TimePerFrame()
    {
        const int rate = Game.FrameRate();
        const int64_t frame = rate > 0 ? FrameLimit::Frequency() / rate : 0;
        return std::clamp(frame * 3 / 4, FrameLimit::Frequency() / 125, FrameLimit::Frequency() / 40);
    }

    // Always: a loop that waits for a load has nothing else to do
    inline int __cdecl ServiceWaitLoop()
    {
        int left = Game.ServiceResources();
        const int64_t end = FrameLimit::Now() + TimePerFrame();
        bool wasBusy = true;
        while (FrameLimit::Now() < end)
        {
            // A step that ends the current work can start more, so one more step follows before the frame goes on
            const bool busy = IsBusy();
            if (!busy && !wasBusy)
                break;
            wasBusy = busy;

            Game.ServiceStreaming(Game.TrackStreamer);
            left = Game.ServiceResources();
            SwitchToThread();
        }
        return left;
    }

    // In the main loop, which also runs the menus and the races
    inline int __cdecl ServiceMainLoop()
    {
        return Game.IsLoading() ? ServiceWaitLoop() : Game.ServiceResources();
    }
}

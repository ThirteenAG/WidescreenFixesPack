#pragma once
#include "../../external/injector/include/ps2/runtime.hpp"
#include "../../external/injector/include/ps2/game_abi.hpp"
#include "../Shared/Console/PS2Display.hpp"
extern "C"
{
#include "../../external/injector/include/ps2/patterns.h"
}
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

extern "C"
{
    extern int PCSX2Data[PCSX2Data_Size];
    extern char FrameLimitUnthrottle;
}

namespace shsm
{
    template <class T> inline T& at(uintptr_t address)
    {
        return *reinterpret_cast<T*>(address);
    }
    // A global addressed by a LUI and the load or ADDIU that follows it.
    inline uintptr_t Absolute(uintptr_t high, uintptr_t low)
    {
        return (uintptr_t(injector::ReadMemory<uint16_t>(high)) << 16) + int16_t(injector::ReadMemory<uint16_t>(low));
    }

    inline constexpr float screenWidth = 512.0f, screenHeight = 448.0f;
    inline float forcedAspect, fovFactor = 1.0f, hudScale = 1.0f;
    // Cutscene borders: 1 letterbox, 2 pillarbox.
    inline int cutsceneBorders = 3;
    inline bool animatedBorders = true;

    // The game has a 4:3 and a 16:9 layout. The closer one is used and extended.
    struct Display
    {
        float aspect = 4.0f / 3.0f, native = 4.0f / 3.0f;
        bool wide = false;
        void refresh()
        {
            aspect = forcedAspect > 0.0f ? forcedAspect : console::ps2Aspect(PCSX2Data);
            wide = aspect > 1.5f;
            native = wide ? 16.0f / 9.0f : 4.0f / 3.0f;
        }
        console::Transform contained() const
        {
            return console::Transform::contained(native, aspect, screenWidth, screenHeight);
        }
    };
    inline Display display;

    bool InstallScreen();
    bool InstallLoading();
    void FrameStarts(bool unthrottle);
    bool InstallButtons(int setting);
    bool InstallMovies(bool skipIntro);
    void UpdateStartup();
    bool MenuLoading();
    // One of the paused pictures the menus are drawn over.
    bool StartupPicture();
    bool PausedPicture(uintptr_t texture);
} // namespace shsm

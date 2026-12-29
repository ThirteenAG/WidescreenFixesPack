#pragma once
#include "Shared/Console/PatchNotice.hpp"

namespace shsm
{
    using namespace console::portable;
    inline constexpr char cfgPath[] =
        "ms0:/PSP/PLUGINS/SilentHillShatteredMemories.PPSSPP.FusionFix/SilentHillShatteredMemories.PPSSPP.FusionFix.cfg";

    template <class T> inline T& at(uintptr_t address)
    {
        return *reinterpret_cast<T*>(address);
    }

    inline constexpr float screenWidth = 480.0f, screenHeight = 272.0f;
    inline constexpr float nativeAspect = screenWidth / screenHeight;
    inline float targetAspect = nativeAspect;
    inline bool automaticAspect = true;
    inline float fovFactor = 1.0f;
    inline float hudScale = 1.0f;
    // Cutscene borders: 1 letterbox, 2 pillarbox.
    inline int cutsceneBorders = 3;
    inline bool animatedBorders = true;
    inline bool skipIntro = true;
    inline bool unthrottle = true;
    inline bool dualAnalog = true;
    // 0 automatic, 1 Xbox, 2 the game's own, 3 Nintendo.
    inline int gamepadIcons = 0;

    inline void RefreshAspect()
    {
        if (automaticAspect)
            targetAspect = Aspect();
    }

    // The 480x272 canvas in its own proportions, centred and as large as fits.
    inline console::Transform Contained()
    {
        return console::Transform::contained(nativeAspect, targetAspect, screenWidth, screenHeight);
    }

    void LoadOptions(bool startup);
    void RefreshOptions();
    bool FindSites();
    void InstallScreen();
    void InstallCamera();
    void InstallMovies();
    void InstallInput();
    void InstallButtons();
    void UpdateStartup();
    bool MenuLoading();
    // One of the paused pictures the menus are drawn over.
    bool PausedPicture(uintptr_t texture);
    bool StartupPicture();

    // Game code, found by FindSites.
    namespace sites
    {
        inline uintptr_t drawPrimitive;   // screen-space primitive: type, vertices, count
        inline uintptr_t drawIndexed;     // the same with an index list
        inline uintptr_t drawLine;        // one line of a vertex list
        inline uintptr_t drawMap;         // the street map's lines and areas
        inline uintptr_t limitMap;        // where it subtracts the screen from the size of the map
        inline uintptr_t limitPlayer;     // how far outside of the picture the player is still drawn on the map
        inline uintptr_t limitLetters;    // leaves out letters outside of the picture
        inline uintptr_t limitMarks;      // the same for the marks
        inline uintptr_t placeMap;        // the call that puts its points on the screen
        inline uintptr_t drawBorders;     // moves and draws the cutscene borders
        inline uintptr_t drawSprite;      // a textured rectangle of the menus
        inline uintptr_t drawHand;        // the hand cursor of puzzles and forms
        inline uintptr_t setView;         // view window of a camera from its tangent
        inline uintptr_t copyImage;       // full-screen copy of the previous picture
        inline uintptr_t movieFrame;      // shows a decoded movie picture
        inline uintptr_t startupScreens;  // walks the startup screen list
        inline uintptr_t titleMovies;     // picks a movie of the title menu by number
        inline uintptr_t readNotice;      // the call that reads the copyright notice
        inline uintptr_t findPhone;       // the call that looks up the phone's texture
        inline uintptr_t loadMenu;        // starts loading the title menu
        inline uintptr_t readPad;         // the call that reads the controller
        inline uintptr_t updateActions;   // turns buttons and sticks into actions
        inline uintptr_t readMove;        // walking direction from the actions
        inline uintptr_t readTurn;        // turning and flashlight aim from the actions
        inline uintptr_t updatePitch;     // follow camera height
        inline uintptr_t chooseClock;     // picks the processor speed for menus, movies and play
        inline uintptr_t findTexture;     // looks a texture up by name
        inline uintptr_t createRaster;    // the engine's picture functions
        inline uintptr_t lockRaster;
        inline uintptr_t unlockRaster;
        inline uintptr_t destroyRaster;
        inline uintptr_t update;          // once per frame
    } // namespace sites
} // namespace shsm

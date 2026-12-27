<div align="center">

**Watch Dogs 2 Fusion Fix** skips the startup logo movies and the legal screen, starts without the "game services are not available" error when the Ubisoft services can't be reached, and can continue the last save without stopping at the main menu.

[Website](https://thirteenag.github.io/wfp#watchdogs2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/WatchDogs2.FusionFix/dllmain.cpp)

</div>

---

## Frame pacing

The frame limit in the display menu now follows a fixed schedule and lets the CPU sleep between frames.

## Vehicle wheels

Wheel spin and steering animate at the game’s frame rate. The fix interpolates both angles between 30 Hz updates and leaves driving physics unchanged.

## Movie colours

The game showed its videos with too much contrast: dark areas turned black, bright areas turned white and colours were too strong. Logo movies, the menu background, full-screen movies and screens in the city now show the colours they were made with.

## Sky flicker

On NVIDIA graphics cards the sky and the distant haze darkened for single frames, several times a second in some places. The light of the sky is now worked out correctly on every frame.

## Options

- **Anisotropic filtering** — Game keeps the original filtering. 4x, 8x and 16x raise the minimum on surfaces that already use anisotropic filtering, keeping textures sharper at an angle. Defaults to 16x. Needs a restart.
- **Skip intro** — On by default: the game starts without the Ubisoft and NVIDIA logo movies and the legal screen, and the main menu comes up in seconds. Off shows them as in the original game. Needs a restart.
- **Skip menu** — Off by default: the game stops at the main menu. On continues the last save right away. Without a save the main menu is shown. Needs a restart.

---

## Settings and hub

The fix creates `bin/plugins/WatchDogs2.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Vanilla shows the logo movies and the legal screen; Recommended and Enhanced skip them. Only Enhanced continues the last save without the main menu. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the `bin` folder, preserving the folders in the archive.
3. Launch the game as usual. The fix starts the game without EasyAntiCheat, which otherwise stops it from starting with plugins; `-eac_launcher` is not needed in the launch options. Online play needs EasyAntiCheat, so it is not available with the fix installed.

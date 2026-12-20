<div align="center">

**Watch Dogs: Legion Fusion Fix** skips the startup logo movies and the photosensitivity warning, and can continue the last save without stopping at the main menu.

[Website](https://thirteenag.github.io/wfp#watchdogslegion) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/WatchDogsLegion.FusionFix/dllmain.cpp)

</div>

---

## Options

- **Skip intro** — On by default: the game starts without the Ubisoft and NVIDIA logo movies and the photosensitivity warning. The notice that the game is a work of fiction stays on screen while the game signs in to Ubisoft Connect. Off shows them as in the original game. Needs a restart.
- **Skip menu** — Off by default: the game stops at the main menu. On opens the campaign and continues the last save right away. Without a save the campaign menu is shown, with New Game. Needs a restart.

Both options work with the DirectX 12 and the DirectX 11 version of the game.

---

## Settings and hub

The fix creates `bin/plugins/WatchDogsLegion.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Vanilla shows the logo movies and the warning; Recommended and Enhanced skip them. Only Enhanced continues the last save without the main menu. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the `bin` folder, preserving the folders in the archive.
3. Launch the game as usual.

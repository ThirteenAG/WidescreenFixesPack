<div align="center">

**Grand Theft Auto V Legacy Fusion Fix** skips the startup logo movie and the legal screen, and makes cutscenes, the minimap and the pause menu smooth at high frame rates.

[Website](https://thirteenag.github.io/wfp#gtav) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTAV.FusionFix/dllmain.cpp)

</div>

---

## Fixes

Always active:

- **Cutscenes** — Characters and cameras move evenly at any frame rate and stay in step with the sound.
- **Minimap** — The map, its markers and the north sign turn smoothly with the camera instead of one whole degree at a time.
- **Pause menu** — Removes pauses of the picture while the game waits for its sound engine, most noticeable in the pause menu at high frame rates.

---

## Options

- **Skip intro** — On by default: the game starts at the loading screen, past the Rockstar Games logo movie and the legal screen. Off shows them as in the original game. Needs a restart.

---

## Settings and hub

The fix creates `plugins/GTAV.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Vanilla shows the logo movie and the legal screen; Recommended and Enhanced skip them. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `GTA5.exe`, preserving the folders in the archive.
3. Launch the game as usual.

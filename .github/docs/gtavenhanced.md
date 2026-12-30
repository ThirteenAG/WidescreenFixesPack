<div align="center">

**Grand Theft Auto V Enhanced Fusion Fix** smooths out cutscenes and minimap rotation, skips the startup logo movie and the legal screen, and can start Story Mode without the landing page.

[Website](https://thirteenag.github.io/wfp#gtavenhanced) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTAVEnhanced.FusionFix/dllmain.cpp)

</div>

---

## Fixes

Always active:

- **Cutscenes** — Characters and cameras move evenly at any frame rate and stay in step with the sound.
- **Minimap** — The map, its markers and the north sign turn smoothly with the camera instead of one whole degree at a time.

| Cutscenes | Minimap |
|---|---|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtavenhanced/cutscenes.webp" alt="Timing of a cutscene before and after the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtavenhanced/minimap.webp" alt="Heading of the minimap before and after the fix"> |

---

## Options

- **Skip intro** — On by default: the game starts at the loading screen, past the Rockstar Games logo movie and the legal screen. Off shows them as in the original game. Needs a restart.
- **Skip menu** — Off by default: the game shows the landing page where you choose between Story Mode and GTA Online. On starts Story Mode right away, as GTA V Legacy does; it never starts GTA Online. A landing page opened later from the pause menu shows as usual. Needs a restart.

---

## Settings and hub

The fix creates `plugins/GTAVEnhanced.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Vanilla shows the logo movie and the legal screen; Recommended and Enhanced skip them. Only Enhanced skips the landing page. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `GTA5_Enhanced.exe`, preserving the folders in the archive.
3. Launch the game as usual.

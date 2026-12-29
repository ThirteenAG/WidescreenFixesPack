<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sonicheroes/main.webp" width="760" alt="Sonic Heroes at 16:9">

**Sonic Heroes Fusion Fix** brings the game to any resolution and aspect ratio, with the HUD at the screen edges, a skippable intro, window modes and controller support.

[Website](https://thirteenag.github.io/wfp#sonicheroes) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SonicHeroes.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - any resolution, the desktop resolution by default, also with Windows display scaling above 100%
- **Widescreen** - the 3D view keeps its height and shows more at the sides
- **HUD** - score, time, rings and lives sit at the left edge, the team, the Team Blast gauge and the formation buttons at the right edge. In two-player split screen each player has them at the edges of their own half. Menus, results and messages keep their centred 4:3 layout
- **Lens flare, Extras windows and staff roll** - have the right size and place at any aspect ratio
- **Movies** - shown whole in their own 4:3 shape. The story scenes are movies too
- **Frame pacing** - an even 60 frames per second, the speed of the game. Two-player modes draw every frame instead of every second one
- **Controller** - XInput controllers work with the layout of the button letters the game shows
- **No disc needed** - the retail game runs without its disc
- **Window icon** - the window and its taskbar button show the icon of the game

---

## New Options

The Options screen of the main menu has a fourth entry, **Plugins**, with the fix and the other installed plugins. It works with the keyboard, the mouse and a controller, and says when a setting needs a restart.

**Picture**

- **Window mode** - Fullscreen, Windowed (resizable if you want) or Borderless, which covers the monitor, fits the chosen aspect ratio or shows the chosen resolution in the middle
- **Field of view** - 0.5 to 2.0; the HUD stays as it is
- **HUD Aspect Ratio Constraint** - Auto keeps the HUD at the screen edges; 4:3, 16:9, 21:9 or 32:9 keep it in a centred area of that shape
- **Shadows** - the original PC size of the character shadows or the larger one of the GameCube, and the shadow resolution: 1024 by default, 256 in the original
- **Object distance** - shows objects from farther away, with less pop-in. On in Enhanced
- **Switch flash effect** - Original or the PlayStation 2 versions of the flash in the castle and mansion stages

**Game**

- **Skip intro** - starts at the title screen, without the SEGA logo and the entrance of the title. On by default
- **Skip Press Start** - goes on from the title screen to the game data by itself. On by default
- **Controller buttons** - Xbox, PlayStation or Nintendo names in the hints of Omochao and in the Game Data messages while a controller is in use
- **Ignore the mouse** - a stray click or move doesn't affect the game. On by default
- **Attract demos, quit dialog, loading screens and subtitles** - restores the attract demos, closes the game without asking, removes the minimum time of the loading screens, hides the subtitles. All off by default
- **Save folder** - keeps saves and settings of the game in a folder inside the game folder
- **Confine cursor** - keeps the cursor inside the game window until you leave or move it
- **Check for updates** - off by default. On shows a notice at the title and in the main menu when a newer version is out

Resolution, minimum aspect ratio, clip range, save folder and the fine settings of the object distance are on the advanced pages. The fix has the presets Vanilla, Recommended and Enhanced. The texts of the fix are in English, French, German, Italian and Spanish.

<details>
<summary>Controller layout</summary>

| Button | Action |
|---|---|
| Left stick, D-pad | Move |
| Right stick, LT, RT | Turn the camera |
| A | Jump, confirm |
| X | Action, cancel |
| Y, B | Change formation |
| LB, RB | Team Blast |
| Start | Pause |

The buttons can be changed in the Button Configuration of the game. PlayStation and Nintendo controllers work through Steam Input or DS4Windows.

</details>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sonicheroes/before.webp" alt="The original 4:3 picture"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sonicheroes/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the stage at the sides, the HUD at the edges |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: full width | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sonicheroes/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sonicheroes/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

---

## Known limits

- Some menu decorations, such as the sliding background of the title and the "SONIC HEROES" banner, reach past the 4:3 menu area on wider screens; nothing is stretched
- The game keeps running in the background, as the original does
- The frame rate stays at 60 FPS: a higher one would make the whole game faster

---

## Supported version

- The retail `Tsonic_win.exe`
- The modified `Tsonic_win2.exe`; the fix replaces its own widescreen camera

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders of the archive.
3. Launch the game. Change the settings under **Options > Plugins** in the main menu, on fusionfix.io or in FusionFixHub. The fix creates `scripts/SonicHeroes.FusionFix.cfg` on its first start.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `winmm.dll` and `dinput8.dll` that come with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="winmm,dinput8=n,b"
```

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `winmm` and `dinput8` and check that the list shows both with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

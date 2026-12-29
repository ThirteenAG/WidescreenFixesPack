<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/paradisecracked/main.webp" width="760" alt="Paradise Cracked at 16:9">

**Paradise Cracked Fusion Fix** runs the game at any resolution and aspect ratio, keeps the menus and movies in shape, corrects the game speed and adds window modes and settings inside the game.

[Website](https://thirteenag.github.io/wfp#paradisecracked) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ParadiseCracked.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - any resolution, the desktop resolution by default, from 5:4 to 32:9. The mission view keeps its height and shows more at the sides
- **Mission interface** - the squad and weapon panels sit at the left edge, the journal and its button at the right edge, dialogs in the middle. Nothing is stretched
- **Menus and loading screens** - keep their picture centred and fit it to the screen; the cursor and the buttons stay aligned with it
- **Movies** - never cut off or stretched
- **Game speed** - the game runs at its intended speed. In the original it often ran several percent slow and lost more time the longer a session lasted
- **Frame rate** - steady instead of jumping between about 70 and 100
- **Mouse** - high polling rate mice move the cursor smoothly and as far as slower ones
- **Windows** - correct size at any display scaling, no rounded corners. The window keeps its size between menus, movies and missions and isn't minimized when another window becomes active

---

## New Options

The Options screen, in the main menu and in the game, has a new **plugins** tab with the fix and your other installed plugins. Click a row to select it and again to change it, or use the arrow keys, Enter and Esc, or a controller.

| Option | Values | Default |
|---|---|---|
| Display mode | Fullscreen, Windowed or Borderless (restart) | Fullscreen |
| Resolution | 0 is the desktop resolution, or any size from 800x600 up; in FusionFixHub or the settings file (restart) | 0 |
| HUD Aspect Ratio Constraint | Auto (whole screen width), 4:3, 16:9, 21:9, 32:9 or a custom ratio, which keeps the panels in a centred area | Auto |
| Frame rate limit | 30 to 1000, Monitor refresh rate or Unlimited | Monitor refresh rate |
| Movie framing | Fill shows the whole movie as large as the screen allows, Original inside the 4:3 picture of the game | Fill |
| Field of view factor | 0.5 to 2.0; larger values show more of the mission | 1.0 |
| Skip intro | Skips the publisher and studio logos and the title movie, which can still be watched in the **Video** menu (restart) | On |
| Pause in background | Off keeps the game running while another window is active | On |
| Confine cursor | Keeps the cursor inside the active game window | On |
| Check for updates | A new version is announced at the main menu. Off makes no network request | Off |
| Text language | Auto, English, French, German, Italian or Spanish, for the texts of the fix | Auto |

**Presets**: Vanilla shows the intro and the movies as the game does; Recommended and Enhanced skip the intro and use Fill.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/paradisecracked/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/paradisecracked/main.webp" alt="With the fix"> |
| 16:9: the picture is stretched | Correct proportions and more of the street at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/paradisecracked/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/paradisecracked/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

<div align="center">

| Movie framing: Original | Movie framing: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/paradisecracked/movie-original.webp" alt="The movie inside the 4:3 picture"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/paradisecracked/movie-fill.webp" alt="The movie as large as the screen allows"> |

</div>

---

## Known limits

- The interface keeps its pixel size: at very high resolutions, such as 4K, the mission panels, inventory, journal and dialogs are small. A lower resolution makes them larger; Fullscreen and Borderless then scale the picture to the screen
- The window size is set at startup; the window can't be resized while playing, and Alt+Enter isn't supported
- With a HUD Aspect Ratio Constraint, the tabs of empty squad slots stay at the screen edge
- The game is played with the mouse; a controller works only in the plugins tab
- The story is told in movies and dialogs, so there are no cutscene border options

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside `game.exe`, keeping the folders of the archive.
3. Launch the game. Change the settings in the **plugins** tab of the Options screen, on fusionfix.io or in FusionFixHub. The fix creates `scripts/ParadiseCracked.FusionFix.cfg` on its first start.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `ddraw.dll` that comes with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="ddraw=n,b"
```

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `ddraw` and check that the list shows it with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

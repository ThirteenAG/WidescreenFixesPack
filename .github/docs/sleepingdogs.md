<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/main.webp" width="760" alt="Sleeping Dogs: Definitive Edition">

**Sleeping Dogs: Definitive Edition Fusion Fix** corrects the picture and the HUD on wide screens, makes the mouse and the controller sticks precise, and adds field of view, frame rate, window and filtering settings to the game's own options.

[Website](https://thirteenag.github.io/wfp#sleepingdogs) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SleepingDogs.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Widescreen** - screens wider than 16:9 show more at the sides and keep the whole height of the picture; the game cut off the top and the bottom
- **HUD** - the minimap, health, weapons, money, phone and objective text are at the sides of the screen, and objective markers use the whole screen. Menus keep their 16:9 layout
- **Mouse** - fast turns go as far as the hand moved, and the camera no longer jumps when the cursor leaves the window
- **High polling rates** - mice up to 8,000 Hz no longer slow the game down or keep the camera turning after they have stopped
- **Raw Mouse off** - the camera follows the cursor in slow and fast movements
- **Controller** - the sticks react earlier; the game ignored more than a third of their way. Full tilt is as fast as before
- **Window** - the picture has the size of the window in real pixels with Windows display scaling, and a window as large as the screen is no longer squeezed above the taskbar
- **Refresh rates** - the resolution list has every refresh rate of the monitor, not only the highest one

---

## New Options

The settings are in the game under **Options > Plugins**.

<table>
<tr>
<td width="58%" valign="middle">

- **Field of View** - multiplies the field of view on foot and in vehicles (0.5 to 2.0). Aiming and cutscenes keep theirs
- **HUD Aspect Ratio Constraint** - Auto uses the whole screen (default); 4:3, 16:9, 21:9 or 32:9 keeps the HUD in a centred area of that shape
- **Cutscene Borders** - cutscenes stay 16:9 on wider screens (default) or fill the whole screen
- **Window Mode** - Borderless (default) or Windowed (centred), while the game's Fullscreen option is off
- **Frame Rate Limit** - unlimited by default; a number up to 1,000 FPS, or the refresh rate of the monitor

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/fov.webp" width="360" alt="Field of view from 0.7 to 1.6">

Field of View: 0.7, 1.0, 1.3 and 1.6

</td>
</tr>
</table>

- **Anisotropic Filtering** - roads, pavements and walls stay sharp at flat angles. 16x by default; Game follows the overall graphics quality. Needs a restart
- **Skip Intro** - no logo video and no notice about automatic saving at startup. On by default; needs a restart
- **Skip Title Prompt** - the title goes on to the main menu. On by default; needs a restart
- **Mouse Sensitivity** - multiplies the game's own setting (0.1 to 5.0)
- **Confine Cursor** - keeps the cursor inside the window while the game is in front. On by default
- **Check for Updates** - shows a line on the Plugins page when a newer version is out. Off by default

The texts of the fix are in English, French, German, Italian and Spanish.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/before-21x9.webp" alt="21:9 without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/after-21x9.webp" alt="21:9 with the fix"> |
| 21:9: the top and the bottom are cut off, the minimap is away from the edge | The full height, more at the sides and the minimap at the edge |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 16:9 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/hud-auto.webp" alt="HUD Aspect Ratio Constraint Auto on a 32:9 screen"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/hud-16x9.webp" alt="HUD Aspect Ratio Constraint 16:9 on a 32:9 screen"> |

</div>

<div align="center">

| Cutscene Borders: Pillarbox | Cutscene Borders: Off |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/cutscene-pillarbox.webp" alt="A cutscene in 16:9 on a 32:9 screen"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/cutscene-off.webp" alt="A cutscene across a 32:9 screen"> |

</div>

<div align="center">

| Anisotropic Filtering: Game, at low quality | Anisotropic Filtering: 16x |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/filtering-game.webp" alt="A road with low texture filtering"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sleepingdogs/filtering-16x.webp" alt="The same road with 16x filtering"> |

</div>

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside `sdhdship.exe`, keeping the folders of the archive.
3. Launch the game. Change the settings in **Options > Plugins**, on fusionfix.io or in FusionFixHub. The fix creates `plugins\SleepingDogs.FusionFix.cfg` on its first start.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `dinput8.dll` that comes with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="dinput8=n,b"
```

In Steam, open the properties of the game and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="dinput8=n,b" %command%`.

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `dinput8` and check that the list shows it with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/sleepingdogs)** - raindrops on the camera while it rains in Sleeping Dogs.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/sleepingdogs)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/SleepingDogs.FusionRainDroplets/MAIN.Enabled.1.full.webp" width="760" alt="Sleeping Dogs with Fusion Rain Droplets">

</div>

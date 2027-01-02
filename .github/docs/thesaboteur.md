<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/main.webp" width="760" alt="The Saboteur at 21:9">

**The Saboteur Fusion Fix** corrects the widescreen camera and HUD, keeps the game steady at any frame rate and adds window modes, console graphics options and settings inside the game.

[Website](https://thirteenag.github.io/wfp#thesaboteur) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TheSaboteur.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Widescreen** - the camera keeps its original vertical view and shows more at the sides, on foot and in vehicles
- **HUD** - sits at the screen edges; the frame, map and markers of the minimap stay together
- **High resolutions** - map markers, the interface, fonts and the cursor display correctly above 1080p
- **Frame rate** - clock and driving behave the same at any frame rate
- **Mouse camera** - the camera turns directly with the mouse, by the same angle at any frame rate, without smoothing
- **Windows** - windows have exactly the selected resolution at any display scaling, with square corners
- **Closing the game** - audio no longer stutters

---

## New Options

The game has a new page: **Settings > Plugins > The Saboteur Fusion Fix**, in the main and the pause menu. Help for the selected row is under the list; F1 shows the full description.

<table>
<tr>
<td width="58%" valign="middle">

- **Window Mode** - Fullscreen, Windowed with a frame, or Borderless
- **Resolution** - 0 is the desktop resolution
- **Frame Rate Limit** - 30 to 1000, monitor refresh rate or unlimited. 60 by default
- **SMAA** - smooth edges. On by default
- **Console Gamma** - the stronger contrast of the Xbox 360 version. On in Enhanced

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/menu.webp" width="360" alt="The Settings page with the Plugins entry">

Plugins in the Settings menu

</td>
</tr>
</table>

- **Field of View** - 0.5 to 2.0 for the gameplay camera, at most 150 degrees across. Aiming, zoom, scripted and special cameras keep their own view
- **HUD Aspect Ratio Constraint** - keeps the HUD inside a centred area of the chosen shape. Auto uses the whole width. Menus, subtitles and reticles keep their own layout
- **Cutscene Borders** - Both keeps the original 16:9 picture on every screen, Letterbox and Pillarbox only the named borders, Off fills the screen
- **Animated Cutscene Borders** - the bars slide as in the original, or appear at once
- **Movie Framing** - Fill fits the whole video to the screen, Original to a centred 4:3 area
- **Controller Icons** - Xbox (Auto), PlayStation or Nintendo
- **Skip Intro Videos** - skips the startup logos and the title trailer; story scenes stay. On by default
- **Pause in Background** and **Confine Cursor** - apply at once
- **Check for Updates** - off by default. On shows a notice in the Plugins menu
- **Preset** - Vanilla keeps the intros and the original graphics with all fixes active, Recommended (default) adds SMAA, Enhanced also Console Gamma. All use 60 FPS

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/main.webp" alt="With the fix"> |
| 21:9: the view is cut off above and below, the timer is outside the screen | The whole view, with the HUD at the edges |

</div>

### Options compared

<div align="center">

| Console Gamma: Off | Console Gamma: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/gamma-off.webp" alt="Cellar with the original colours"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/gamma-on.webp" alt="The same cellar with stronger contrast"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 16:9 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/hud-auto.webp" alt="32:9 with the minimap at the screen edge"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/hud-169.webp" alt="32:9 with the minimap inside a 16:9 area"> |

</div>

<div align="center">

| Field of View: 1.0 | Field of View: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/fov-10.webp" alt="Field of View 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/fov-15.webp" alt="Field of View 1.5"> |

</div>

<div align="center">

| Controller Icons: Xbox | Controller Icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/menu.webp" alt="Menu with Xbox buttons"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesaboteur/icons-playstation.webp" alt="Menu with PlayStation buttons"> |

</div>

---

## Known limits

- **60 FPS is recommended**: above it, some missions and physics may not behave as intended
- Window Mode and Resolution need a restart; the window can't be resized while playing, and Alt+Enter doesn't switch modes
- Controller Icons needs a restart

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside `Saboteur.exe`, keeping the folders of the archive.
3. Launch the game. Change the settings under **Settings > Plugins**, on fusionfix.io or in FusionFixHub. The fix creates `scripts/TheSaboteur.FusionFix.cfg` on its first start.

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

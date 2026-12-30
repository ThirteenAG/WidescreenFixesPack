<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mercenaries2/main.webp" width="760" alt="Mercenaries 2: World in Flames">

**Mercenaries 2: World in Flames Fusion Fix** adds ultrawide support, borderless and windowed modes, field of view, SMAA and frame rate settings, direct mouse input and modern controller controls.

[Website](https://thirteenag.github.io/wfp#mercenaries2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mercenaries2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - the resolution list includes ultrawide modes
- **HUD** - the radar and prompts stay near the edges of the screen, with the same margins as at 16:9
- **Menus** - menus and the PDA stay centred
- **Movies** - always keep their aspect ratio
- **Destruction effects** - billboards release smoke and debris when they break apart
- **Button icons** - controller prompts use the game's Xbox button icons

---

## New Options

<table>
<tr>
<td width="58%" valign="middle">

- **In-game menu** - open **Options > Plugins** from the main menu or the pause menu. Each plugin has its own presets
- **Window Mode** - fullscreen (default), windowed or borderless. Needs a restart; Alt+Enter switches between windowed and borderless while playing. The window can be resized and starts at the size set by `ScrW` and `ScrH` in `Mercs2.ini`
- **Frame Rate Limit** - 60 FPS by default; 30 to 1,000 FPS, the refresh rate of the monitor, or unlimited
- **Skip Intro** - skips the EA and Pandemic logos; the story introduction still plays. On by default; needs a restart
- **Movie Framing** - Fill fits the complete movie to the screen (default), Original Aspect fits it into a centred 4:3 area

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mercenaries2/menu.webp" width="360" alt="The Plugins page in the options of Mercenaries 2">

</td>
</tr>
</table>

<table>
<tr>
<td width="58%" valign="middle">

- **Field of View** - values above 1.0 widen the view during play (0.5 to 2.0)
- **HUD Aspect Ratio Constraint** - Auto keeps the HUD near the edges; 4:3, 16:9, 21:9 or 32:9 keeps it inside a centred area of that shape
- **SMAA** - smooths edges before the HUD is drawn. Off by default; turn off the game's own anti-aliasing when you use it
- **Anisotropic Filtering** - up to 16x (default), as far as the graphics card supports it. Needs a restart

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mercenaries2/fov.webp" width="360" alt="Field of view from 0.75 to 2.0">

Field of View: 0.75, 1.0, 1.5 and 2.0

</td>
</tr>
</table>

- **Mouse** - Raw Input turns the camera by the movement of the mouse itself, also at high polling rates (on by default, needs a restart). Confine Cursor keeps the cursor inside the active game window during play
- **Modern Controls** - the controller triggers accelerate and brake in vehicles, the bumpers use the weapons. On by default
- **Controller** - camera speed (0.1 to 5.0), a dead zone for each stick against drift (0 to 0.5) and vibration on or off
- **Vehicle keys** - Accelerate, Brake, Steer Left and Steer Right can have keys of their own, apart from the controls on foot: a letter, a digit or an arrow key. Default follows the game's keyboard binding

---

## HUD aspect ratio constraint

<div align="center">

| Auto: the radar at the edge of a 21:9 screen | 16:9: the radar inside a centred 16:9 area |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mercenaries2/hud-auto.webp" alt="HUD at the edges of a 21:9 screen"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mercenaries2/hud-16x9.webp" alt="HUD in a centred 16:9 area"> |

</div>

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside `Mercenaries2.exe`, keeping the folders of the archive.
3. Launch the game. Change the settings in **Options > Plugins**, on fusionfix.io or in FusionFixHub. The fix creates `plugins\Mercenaries2.FusionFix.cfg` on its first start.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `dinput8.dll` that comes with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="dinput8=n,b"
```

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `dinput8` and check that the list shows it with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/mercenaries2)** - raindrops on the camera while it rains in Mercenaries 2.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/mercenaries2)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rain-droplets/mercenaries2.webp" width="760" alt="Mercenaries 2 with Fusion Rain Droplets">

</div>

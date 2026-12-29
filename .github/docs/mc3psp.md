<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/main.webp" width="760" alt="Midnight Club 3: DUB Edition">

**Midnight Club 3: DUB Edition Fusion Fix (PPSSPP)** widens the 3D view without stretching, keeps the race HUD at the screen edges, and adds 60 FPS races, a right-stick camera and a settings page in the pause menu.

[Website](https://thirteenag.github.io/wfp#mc3psp) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/MidnightClub3.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - wider screens keep the original vertical view and show more at the sides; 4:3 shows a little less at the sides
- **HUD** - the minimap, speedometer, timer, lap counter and position sit at the edges of the screen in their original proportions
- **Menus** - menus, the garage, the navigation map, loading screens and prompts stay centred in their original proportions; panels and backgrounds reach the edges of the screen
- **Loading screens** - black bars at the sides, no longer the last 3D frame
- **Movies** - shown whole, with bars where the shape of the screen differs

---

## New Options

<table>
<tr>
<td width="58%" valign="middle">

- **In-game menu** - press Start during a race or free roam and choose **Plugins**. The first row opens the settings, **Help** explains each of them. Cross changes the selected value
- **FOV Factor** - scales the 3D view (0.5 to 2.0)
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges (default); 4:3, 16:9, 21:9 or 32:9 keeps the HUD in a centred area
- **HUD Scale** - resizes the HUD (0.5 to 1.5)
- **Cutscene Borders** - the camera flight before a race: Pillarbox adds bars at the sides of wide screens, Letterbox above and below on narrow ones, Both does both (default), Off fills the screen with a wider view
- **Frame Rate** - 30 FPS is the original rate of races. 60 FPS draws races and free roam at double the rate, with the game speed unchanged
- **Skip Intro** - skips the Rockstar, developer and opening videos at startup. On by default; needs a restart

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/menu.webp" width="360" alt="The settings of the fix in the pause menu">

</td>
</tr>
</table>

<table>
<tr>
<td width="58%" valign="middle">

FOV factor, HUD aspect ratio constraint, HUD scale, cutscene borders, frame rate and camera speed apply at once; Skip Intro and the dual analog camera need a restart.

**Vanilla** keeps the intro, the original camera controls and 30 FPS. **Recommended** skips the intro and turns on the right-stick camera. **Enhanced** also runs races at 60 FPS. Presets keep your HUD aspect ratio constraint, FOV factor, HUD scale and camera speed.

The texts follow the system language of the PSP: English, French, German, Italian or Spanish. `TextLanguage` in the `.cfg` file or in FusionFixHub selects another one after a restart.

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/hud-scale.webp" width="360" alt="HUD scale from 0.6 to 1.3">

HUD Scale: 0.6, 0.8, 1.0 and 1.3

</td>
</tr>
</table>

---

## Dual analog camera

The right stick turns the camera around the car, and pulling it back looks behind. Shortly after you release the stick, the camera eases back behind the car. **Camera Speed** sets how fast it turns (0.5 to 2.0). The first-person view and the game's own camera buttons stay as they are. On by default.

<div align="center">

| The camera behind the car | Turned around the car with the right stick |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/camera-behind.webp" alt="The camera behind the car"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/camera-turned.webp" alt="The camera turned around the car with the right stick"> |

</div>

---

## Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 16:9 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/hud-auto.webp" alt="HUD at the edges of a 32:9 screen"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/hud-16x9.webp" alt="HUD in a centred 16:9 area"> |

</div>

<div align="center">

| Cutscene Borders: Pillarbox | Cutscene Borders: Off |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/cutscene-pillarbox.webp" alt="The camera flight before a race with bars at the sides"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/cutscene-off.webp" alt="The same camera flight across the whole screen"> |

</div>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mc3psp/fov.webp" width="760" alt="FOV factor from 0.8 to 1.5">

FOV Factor: 0.8, 1.0, 1.25 and 1.5

</div>

---

## Known limits

- Cutscene borders apply to the camera flight before a race; other scripted scenes use the widened view.
- Button prompts keep the PSP artwork.

---

## Supported version

Midnight Club 3: DUB Edition for PSP:

- USA, ULUS10021

---

## Installation

1. Extract the archive into the folder that contains the `memstick` folder of PPSSPP, keeping its folders. `plugin.ini` stays next to the plugin.
2. Enable plugins in PPSSPP.
3. Start the game. Change the settings in the pause menu, on fusionfix.io, in FusionFixHub or in the `.cfg` file, also while the game runs. The fix creates `memstick/PSP/PLUGINS/MidnightClub3.PPSSPP.FusionFix/MidnightClub3.PPSSPP.FusionFix.cfg` on its first start.
4. Set the display layout you want in PPSSPP (stretched to the window or screen); the fix follows its shape. **Aspect Ratio** in FusionFixHub or in the `.cfg` file can force a `W:H` value instead.

Resolution, anti-aliasing, window size and controller bindings are settings of PPSSPP. If no right-stick action is bound there, the fix reads the right stick of the controller directly.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

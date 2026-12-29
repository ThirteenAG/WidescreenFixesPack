<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/main.webp" width="760" alt="Fireteam Bravo 3">

**SOCOM: U.S. Navy SEALs Fireteam Bravo 3 Fusion Fix (PPSSPP)** adds widescreen camera and HUD layouts, settings menus inside the game, dual analog controls, controller icons and a 60 FPS mode.

[Website](https://thirteenag.github.io/wfp#fireteambravo3) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SOCOM.FireteamBravo3.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - the camera keeps its vertical view and shows more at the sides
- **HUD** - sits at the screen edges; map, markers, subtitles and text backdrops follow
- **Menus and loading screens** - keep the proportions of the PSP screen
- **Movies** - shown whole at their own aspect ratio, including subtitles, with black bars at the sides on wider screens

---

## New Options

Open **Profile Settings > Settings > Plugins** in the main lobby or **Options > Plugins** in the pause menu. Triangle shows help, Circle goes back.

### Controls and start

<table>
<tr>
<td width="58%" valign="middle">

- **Controller icons** - Xbox (Auto), PlayStation or Nintendo buttons in the HUD and menus. PlayStation keeps the PSP originals
- **Dual analog controls** - left stick moves, right stick looks and aims. Xbox-compatible controllers need no extra mapping in PPSSPP for Windows. Inversion and binocular sensitivity follow the settings of the game
- **Reduced camera smoothing** - needs dual analog controls

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/icons-xbox.webp" width="360" alt="The Command HQ menu with an Xbox button">

Controller icons: Xbox

</td>
</tr>
</table>

- **Skip intro** - skips startup logos and notices; story movies and real choices stay
- **Skip press start** - passes the title screen; profile creation stays
- **Faster loading** - runs the emulator without its speed limit while the game loads

### Picture

- **Force aspect ratio** - Auto follows the display shape of PPSSPP, a ratio such as `21:9` overrides it
- **Field of view** - 0.5 to 2.0. Aiming, binoculars and scripted cameras keep their own angles
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; 4:3, 16:9, 21:9, 32:9 or your own ratio in the settings file keep the HUD in a centred area
- **HUD scale** - 0.5 to 1.5
- **Cutscene borders** - Off, Letterbox, Pillarbox or Both. Both keeps the original framing on narrow and wide screens, Off fills the screen
- **Colour grading** - Original keeps the grey grading of the game, Off shows full colours
- **Frame rate** - 30 or 60 FPS. Effects, camera shake and texts keep their speed

**Presets**: Vanilla keeps the original intros, title screen, controls, PSP icons, 30 FPS and grading, with letterbox borders. Recommended and Enhanced turn on the startup, control and loading options above, use Xbox icons, 60 FPS and both borders and turn colour grading off. Field of view, HUD, aspect ratio and language keep your values.

Startup and control options apply after restarting the emulated game, the others at once. The texts are in English, French, German, Italian and Spanish; Auto follows the language of the PSP.

---

## Options compared

<div align="center">

| HUD Aspect Ratio Constraint: full width | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/hud-full.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| HUD scale: 0.5 | HUD scale: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/scale-05.webp" alt="HUD scale: 0.5"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/scale-15.webp" alt="HUD scale: 1.5"> |

</div>

<div align="center">

| Field of view: 0.75 | Field of view: 1.25 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/fov-075.webp" alt="Field of view: 0.75"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/fov-125.webp" alt="Field of view: 1.25"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: Nintendo |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo3/icons-nintendo.webp" alt="Controller icons: Nintendo"> |

</div>

---

## Known limits

- The original colour grading can leave a ghosted double image of characters and buildings on PPSSPP's hardware renderers (Vulkan, Direct3D, OpenGL). The software renderer draws it correctly; or turn colour grading off
- Controller icons change the pictures only, the drawing of the PSP itself stays. Bindings are set in PPSSPP, also those of mouse and keyboard
- Resolution, rendering scale, anti-aliasing, window modes and display scaling are PPSSPP's own settings
- If the game data isn't recognized, the original menu or button icon stays and a notice says so

---

## Supported versions

UCUS98716, UCES01242, ULES01242, UCKS45128 and NPHG00032

---

## Installation

1. Extract the archive beside PPSSPP's `memstick` folder, keeping its folders.
2. Turn on plugins in PPSSPP and start the game once.
3. Change the settings on the Plugins page, on fusionfix.io, in FusionFixHub or in the settings file. Restart the emulated game after editing the file. The fix creates `memstick/PSP/PLUGINS/SOCOM.FireteamBravo3.PPSSPP.FusionFix/SOCOM.FireteamBravo3.PPSSPP.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

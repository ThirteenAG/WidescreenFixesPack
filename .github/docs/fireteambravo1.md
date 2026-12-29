<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/main.webp" width="760" alt="Fireteam Bravo at 16:9">

**SOCOM: U.S. Navy SEALs Fireteam Bravo Fusion Fix (PPSSPP)** adds widescreen framing, HUD controls, right-stick controls, intro skipping, and faster loading.

[Website](https://thirteenag.github.io/wfp#fireteambravo1) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SOCOM.FireteamBravo.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - wider screens show more of the scene at the sides, narrower ones more above and below
- **HUD** - moves to the screen edges or into the chosen area
- **Menus and message boxes** - stay whole and centred at their original shape
- **Scope views** - get black bars outside the scope picture
- **Movies** - shown whole at their own aspect ratio, with black bars at the sides on wider screens

---

## New Options

Pause a mission and select **PLUGINS**. The shoulder buttons change pages, Triangle shows help.

<table>
<tr>
<td width="58%" valign="middle">

- **Controller icons** - Xbox, PlayStation or Nintendo buttons. Auto uses Xbox; PlayStation keeps the PSP originals
- **Dual analog controls** - right-stick support. On by default
- **Skip intro** - confirms the opening sequence of one-button notices. On by default
- **Loading** - runs the emulator without its speed limit during loading screens. On by default

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/icons-xbox.webp" width="360" alt="The title screen with an Xbox button">

Controller icons: Xbox

</td>
</tr>
</table>

- **Field of view** - of the gameplay camera
- **Force aspect ratio** - Auto follows the display shape of PPSSPP; a ratio such as `21:9` overrides it
- **HUD Aspect Ratio Constraint and HUD scale** - keep the HUD inside a centred area of a fixed aspect ratio and change its size
- **Cutscene borders** - the sides on which scripted scenes may use borders
- **Frame rate** - 30 or 60 FPS
- **Presets** - in the Plugins menu and in FusionFixHub

Display, HUD, icon, menu language and frame rate changes apply during gameplay. Skip intro, dual analog controls and loading apply after restarting the emulated game. The texts of the fix are in English, French, German, Italian and Spanish.

---

## Options compared

<div align="center">

| HUD Aspect Ratio Constraint: full width | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/hud-full.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| HUD scale: 0.5 | HUD scale: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/scale-05.webp" alt="HUD scale: 0.5"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/scale-15.webp" alt="HUD scale: 1.5"> |

</div>

<div align="center">

| Field of view: 0.75 | Field of view: 1.25 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/fov-075.webp" alt="Field of view: 0.75"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/fov-125.webp" alt="Field of view: 1.25"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: Nintendo |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo1/icons-nintendo.webp" alt="Controller icons: Nintendo"> |

</div>

---

## Known limits

- Resolution, rendering scale, anti-aliasing, window modes and controller bindings are PPSSPP's own settings
- The team-command wheel stops growing at 120% HUD scale so its labels remain readable
- If a movie can't be fitted, a notice appears and the game shows its movies as usual for the rest of the session
- At 1x rendering resolution, PPSSPP's Linear screen scaling can show a one-pixel coloured line on the outside of cutscene bars. Select **Nearest** under **Display layout & effects > Screen scaling filter** for fully black edges

---

## Installation

1. Extract the archive beside PPSSPP's `memstick` folder, keeping its folders.
2. Turn on plugins in PPSSPP and start the game once.
3. Change the settings in the pause menu, on fusionfix.io or in FusionFixHub. The fix creates `memstick/PSP/PLUGINS/SOCOM.FireteamBravo.PPSSPP.FusionFix/SOCOM.FireteamBravo.PPSSPP.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

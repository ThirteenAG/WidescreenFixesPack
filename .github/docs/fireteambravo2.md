<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/main.webp" width="760" alt="Fireteam Bravo 2 at 16:9">

**SOCOM: U.S. Navy SEALs Fireteam Bravo 2 Fusion Fix (PPSSPP)** adds widescreen camera and HUD layouts, a settings menu inside the game, dual analog controls, controller icons, 60 FPS and faster loading.

[Website](https://thirteenag.github.io/wfp#fireteambravo2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SOCOM.FireteamBravo2.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - the camera keeps its vertical view and shows more at the sides, with the terrain and objects there fully drawn
- **HUD** - the groups at the sides, including the compass, sit at the screen edges; world markers stay on their targets
- **Menus** - menus, loading screens, the profile keyboard and scope masks keep their proportions; dimming and fades cover the whole screen
- **Movies** - shown whole at their own aspect ratio

---

## New Options

During gameplay, press Start and choose **Plugins**. Left and Right change values, Cross selects, Triangle shows help, Circle goes back.

<table>
<tr>
<td width="58%" valign="middle">

- **Controller icons** - Xbox (Auto), PlayStation or Nintendo buttons
- **Dual analog controls** - move with one stick, look and aim with the other. Works with Xbox-compatible right sticks in PPSSPP for Windows and with your own right-analog mappings
- **Skip intro** - passes the publisher titles, the start prompt and startup notices. Profile creation and real choices stay
- **Faster loading** - runs PPSSPP without its speed limit while the game loads

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/icons-xbox.webp" width="360" alt="The main lobby with an Xbox button">

Controller icons: Xbox

</td>
</tr>
</table>

- **Field of view** - 0.5 to 2.0; aiming and scripted cameras keep their own zoom
- **Force aspect ratio** - Auto follows the display layout of PPSSPP, `W:H` or a decimal ratio overrides it
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; 4:3, 16:9, 21:9 or 32:9 keep the HUD in a centred area
- **HUD scale** - changes the size of texts and pictures together
- **Cutscene borders** - keep the original framing on narrow screens, wide screens or both; Off shows the wider camera view
- **Frame rate** - 30 or 60 FPS
- **Presets** - Vanilla keeps the original titles, controls and PSP icons, 30 FPS and letterbox borders. Recommended and Enhanced turn on Skip intro, dual analog controls and faster loading and use Xbox icons, 60 FPS and both borders. All presets use Auto for the HUD; other settings keep your values

Skip intro, dual analog controls and faster loading apply after restarting the emulated game, everything else during gameplay. The texts follow the language of the PSP system or use English, French, German, Italian or Spanish.

---

## Options compared

<div align="center">

| HUD Aspect Ratio Constraint: full width | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/hud-full.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| HUD scale: 0.5 | HUD scale: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/scale-05.webp" alt="HUD scale: 0.5"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/scale-15.webp" alt="HUD scale: 1.5"> |

</div>

<div align="center">

| Field of view: 0.75 | Field of view: 1.25 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/fov-075.webp" alt="Field of view: 0.75"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/fov-125.webp" alt="Field of view: 1.25"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: Nintendo |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/fireteambravo2/icons-nintendo.webp" alt="Controller icons: Nintendo"> |

</div>

---

## Known limits

- Resolution, anti-aliasing, window modes, display scaling, frame skipping and controller and mouse bindings are PPSSPP's own settings
- If a movie can't be fitted, a notice appears and the game shows its movies as usual for the rest of the session
- If the game data isn't recognized, the original menu, startup or button icons stay and a notice says so

---

## Installation

1. Extract the archive beside PPSSPP's `memstick` folder, keeping its folders.
2. Turn on plugins in PPSSPP, keep the supplied `plugin.ini` beside the plugin and start the game once.
3. Change the settings on the Plugins page, on fusionfix.io, in FusionFixHub or in the settings file. The fix creates `memstick/PSP/PLUGINS/SOCOM.FireteamBravo2.PPSSPP.FusionFix/SOCOM.FireteamBravo2.PPSSPP.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

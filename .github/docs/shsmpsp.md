<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/main.webp" width="760" alt="Silent Hill: Shattered Memories">

**Silent Hill: Shattered Memories Fusion Fix (PPSSPP)** widens the 3D view without stretching, keeps text, menus, the phone and movies in proportion, adds dual analog controls and skips the startup screens.

[Website](https://thirteenag.github.io/wfp#shsmpsp) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SilentHillShatteredMemories.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - wider screens show more at the sides, narrower ones more above and below
- **Text, menus and phone** - prompts, menus, the phone, the map and printed pages keep their proportions in the middle of the screen. Fades, tape noise and other full-screen effects reach the edges
- **Lens flare and light glows** - keep their shape and stay at their light
- **Movies** - shown whole and in proportion
- **Processor speed** - the game no longer lowers the speed of the PSP in menus and movies to save the battery

---

## New Options

<table>
<tr>
<td width="58%" valign="middle">

- **FOV Factor** - scales the 3D view (0.5 to 2.0)
- **HUD Scale** - makes text, prompts and menus smaller (0.5 to 1.0)
- **Cutscene Borders** - Letterbox keeps the original bars above and below, Pillarbox the original 16:9 picture with bars at the sides, Both combines them (default), Off fills the screen
- **Animated Cutscene Borders** - the bars slide as in the original (default) or appear at once

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/hud-scale.webp" width="360" alt="The pause menu at HUD scale 0.5 to 1.0">

HUD Scale: 0.5, 0.65, 0.8 and 1.0

</td>
</tr>
</table>

<table>
<tr>
<td width="58%" valign="middle">

- **Controller Icons** - prompts, menus and the keys of Harry's phone show Xbox, PlayStation or Nintendo buttons. Applies at the next start of the game
- **Skip Intro** - goes straight to the title screen, past the notices and logo videos. On by default
- **Faster loading** - PPSSPP runs without its speed limit while the title menu loads; works together with Skip Intro
- **Dual Analog Controls** - the left stick walks and sidesteps, the right stick turns Harry and aims the camera and the flashlight. On by default; needs a restart

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/icons.webp" width="360" alt="Xbox, PlayStation and Nintendo button icons in the map">

Controller Icons: Xbox, PlayStation and Nintendo

</td>
</tr>
</table>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/before.webp" alt="21:9 without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/after.webp" alt="21:9 with the fix"> |
| 21:9: the picture and the prompt are stretched | Correct proportions and more of the scene at the sides |

</div>

### Options compared

<div align="center">

| Cutscene Borders: Both | Cutscene Borders: Off |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/cutscene-both.webp" alt="Cutscene borders on all sides"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/cutscene-off.webp" alt="The same scene across the whole screen"> |

</div>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmpsp/fov.webp" width="760" alt="FOV factor from 0.5 to 2.0">

FOV Factor: 0.5, 0.75, 1.0, 1.5 and 2.0

</div>

---

## Supported version

Silent Hill: Shattered Memories for PSP:

- USA, ULUS10450

---

## Installation

1. Extract the archive into the folder that contains the `memstick` folder of PPSSPP, keeping its folders. `plugin.ini` stays next to the plugin.
2. Enable plugins in PPSSPP.
3. Start the game. Change the settings on fusionfix.io, in FusionFixHub or in the `.cfg` file. The fix creates `memstick/PSP/PLUGINS/SilentHillShatteredMemories.PPSSPP.FusionFix/SilentHillShatteredMemories.PPSSPP.FusionFix.cfg` on its first start.
4. Set the display layout you want in PPSSPP (stretched to the window or screen); the fix follows its shape. **Aspect Ratio** in FusionFixHub or in the `.cfg` file can force a `W:H` value instead.

FOV factor, HUD scale, cutscene borders and aspect ratio apply while playing; Skip Intro, dual analog controls and controller icons need a restart of the game.

Resolution, anti-aliasing, window size and controller bindings are settings of PPSSPP. If no right-stick action is bound there, the fix reads the right stick of the controller directly.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/ppsspp)** - flakes on the camera while it snows in Shattered Memories. One plugin for several games in PPSSPP.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/ppsspp)

</div>

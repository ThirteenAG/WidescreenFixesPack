<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/main.webp" width="760" alt="Silent Hill: Shattered Memories">

**Silent Hill: Shattered Memories Fusion Fix (PCSX2F)** widens the 3D view without stretching, keeps text, menus, the phone and movies in proportion and skips the startup screens.

[Website](https://thirteenag.github.io/wfp#shsmps2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SilentHillShatteredMemories.PCSX2F.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - turns on the game's own 16:9 mode on wide screens and extends it: wider screens keep the vertical view and show more at the sides
- **Text, menus and phone** - prompts, menus, the phone, the map and printed pages keep their proportions in the middle of the screen. Fades, tape noise and other full-screen effects reach the edges
- **Lens flare** - keeps its shape and stays at its light
- **Movies** - shown whole and in proportion
- **Pauses between areas** - opening a door holds the game up for a much shorter time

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

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/hud-scale.webp" width="360" alt="The pause menu at HUD scale 0.5 to 1.0">

HUD Scale: 0.5, 0.65, 0.8 and 1.0

</td>
</tr>
</table>

<table>
<tr>
<td width="58%" valign="middle">

- **Controller Icons** - prompts, menus and the keys of Harry's phone show Xbox, PlayStation or Nintendo buttons. Applies at the next start of the game
- **Skip Intro** - goes straight to the title screen, past the notices and logo videos. On by default
- **Unthrottled loading** - the emulator runs without its speed limit while the game loads. On by default

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/icons.webp" width="360" alt="Xbox, PlayStation and Nintendo button icons in the map">

Controller Icons: Xbox, PlayStation and Nintendo

</td>
</tr>
</table>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/before.webp" alt="21:9 without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/after.webp" alt="21:9 with the fix"> |
| 21:9: the picture and the prompt are stretched | Correct proportions and more of the scene at the sides |

</div>

### Options compared

<div align="center">

| Cutscene Borders: Both | Cutscene Borders: Off |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/cutscene-both.webp" alt="Cutscene borders on all sides"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/cutscene-off.webp" alt="The same scene across the whole screen"> |

</div>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/shsmps2/fov.webp" width="760" alt="FOV factor from 0.5 to 2.0">

FOV Factor: 0.5, 0.75, 1.0, 1.5 and 2.0

</div>

---

## Supported version

Silent Hill: Shattered Memories for PlayStation 2:

- **SLUS-21899** (crc: **61A7E622**)

---

## Installation

1. Get [PCSX2F](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest) (PCSX2 Fork With Plugins).
2. Download the `.zip` from this release and extract it into the emulator folder, keeping its `PLUGINS` folder.
3. Set the aspect ratio or the window size in the emulator, then start the game.
4. Change the settings on fusionfix.io, in FusionFixHub or in `PLUGINS/SilentHillShatteredMemories.PCSX2F.FusionFix.cfg`, which the fix creates on its first start. Display settings apply during play within about a second; Skip Intro and Controller Icons apply at the next start of the game.

> [!TIP]
> The game aims for 60 frames per second and drops to 30 in busy places, as on the console. For a steady 60, set the **EE Cycle Rate** of the emulator to 130% for this game.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/pcsx2f)** - flakes on the camera while it snows in Shattered Memories. One plugin for several games in PCSX2F.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/pcsx2f)

</div>

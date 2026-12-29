<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/main.webp" width="760" alt="Splinter Cell: Double Agent at 16:9">

**Splinter Cell: Double Agent Fusion Fix (PCSX2F)** corrects the widescreen picture and keeps the HUD, menus, cutscenes, videos and loading screens in proportion.

[Website](https://thirteenag.github.io/wfp#scdaps2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCellDoubleAgent.PCSX2F.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - follows the aspect ratio or window size of the emulator, at any width, and shows more at the sides instead of stretching
- **HUD** - the stealth meter, the weapon panel, messages and the rest of the HUD sit at the screen edges in their original proportions. In co-op each player has them in their own half
- **Menus** - memory card notices, the title, Game Mode and the menus of the game keep their 4:3 proportions in the middle of the screen
- **Cutscenes** - single-player cutscenes keep their original picture at any aspect ratio
- **Videos** - startup logos, the teaser, the menu background and story videos are shown whole and in proportion
- **Loading** - the artwork and the progress bar keep their proportions, and loading runs without the speed limit of the emulator
- **Single-player start** - the switch from the launcher to the single-player game works; without the fix it fails in PCSX2F

---

## New Options

- **Field of View** - 0.5 to 2.0 for the gameplay camera. Cutscenes, scripted scenes, aiming, first-person and gadget views keep their own framing
- **HUD Scale** - 0.5 to 1.5
- **HUD Aspect Ratio Constraint** - keeps the HUD inside a centred area on wide screens: 4:3, 16:9, 21:9, 32:9 or a custom ratio. Auto (default) uses the whole screen
- **Cutscene Borders** - Both (default) keeps the original 4:3 picture with its bars, Letterbox the bars above and below, Pillarbox the picture with bars at the sides only, Off fills the screen
- **Animate Cutscene Borders** - the bars slide as in the original, or appear at once
- **Video framing** - Fill (default) shows the whole video as large as the screen allows, Original inside the 4:3 picture of the game
- **Display Aspect Ratio** - sets an aspect ratio instead of following the emulator
- **Skip Intro** - skips the logo movies at startup; memory card notices and the title screen stay. On by default
- **Preset** - Vanilla shows the startup logos, the original letterbox bars and the original video size. Recommended (default) and Enhanced turn on the defaults above. Presets keep your field of view, HUD scale, aspect ratio and bar animation

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/main.webp" alt="With the fix"> |
| 16:9: the picture and the HUD are stretched | Correct proportions and more of the scene at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

<div align="center">


</div>

<div align="center">

| Video framing: Original | Video framing: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/movie-original.webp" alt="The video inside the 4:3 picture"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/movie-fill.webp" alt="The video as large as the screen allows"> |

</div>

<div align="center">

| Field of View: 1.0 | Field of View: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/fov-10.webp" alt="Field of View 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scdaps2/fov-15.webp" alt="Field of View 1.5"> |

</div>

---

## Known limits

- The settings are changed outside the game: the fix adds no settings page to its menus
- Co-op cutscenes keep the presentation of the game
- Button prompts show the PlayStation 2 buttons
- The game runs at its original frame rate
- Resolution, anti-aliasing and window modes are handled by the emulator

---

## Supported versions

Splinter Cell: Double Agent for PlayStation 2:

- **SLUS-21356** (crc: **C0498D24**)
- **SLES-53827** (crc: **ABE2FDE9**)

---

## Installation

1. Get [PCSX2F](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest) (PCSX2 Fork With Plugins).
2. Download the `.zip` from this release and extract it into the emulator folder, keeping its `PLUGINS` folder.
3. Set the aspect ratio or the window size in the emulator, then start the game.
4. Change the settings on fusionfix.io, in FusionFixHub or in `PLUGINS/SplinterCellDoubleAgent.PCSX2F.FusionFix.cfg`, which the fix creates on its first start. Display settings apply during play within about a second; Skip Intro applies at the next start of the game. The settings are described in English, French, German, Italian and Spanish.

> [!NOTE]
> If an older `PLUGINS/SplinterCellDoubleAgent.PCSX2F.WidescreenFix.elf` is still there, delete it. It is part of this Fusion Fix now; while it is installed, the Fusion Fix stays off and says so on screen.

> [!TIP]
> Keep the FMV aspect ratio switch of PCSX2F off; the fix fits the videos itself.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

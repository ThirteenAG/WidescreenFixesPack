<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/main.webp" width="760" alt="Burnout 3: Takedown at 16:9">

**Burnout 3: Takedown Fusion Fix (PCSX2F)** makes the game widescreen without stretching, keeps the HUD, menus and videos in proportion, runs it at 60 FPS and adds camera and split screen options.

[Website](https://thirteenag.github.io/wfp#burnout3) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Burnout3.PCSX2F.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - follows the aspect ratio or window size of the emulator, from 5:4 to 32:9. Wider screens keep the original vertical view and show more at the sides
- **HUD** - position, lap, speed and boost meter sit at the screen edges in their original size, and move at once when the aspect ratio or window size changes during a race
- **Menus** - menus, dialogs, the Crash Nav map and loading screens keep their 4:3 proportions in the middle of the screen; the menu frame and its bands reach the screen edges
- **Videos** - startup videos, the menu background and training videos are shown whole and in proportion
- **60 FPS** - with races, timers and videos at their normal speed

---

## New Options

The game has a new page: **Plugins** in the main menu. Left and right change a value, Triangle goes back.

<table>
<tr>
<td width="58%" valign="middle">

- **Side-by-side split screen** - the views of the two players beside each other instead of one above the other
- **Camera look** - the right stick looks around while driving and the view returns when you release it, with **Gamepad Camera Speed** and **Invert Gamepad Y**
- **Mouse camera** - looks around with the mouse while driving, with **Mouse Sensitivity** and **Invert Mouse Y**
- **Field of View** - widens or narrows the driving camera (0.5 to 2.0). Replays and crash cameras keep their own framing

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/split-on.webp" width="360" alt="Two player race with the views side by side">

Side-by-side split screen

</td>
</tr>
</table>

- **HUD Aspect Ratio Constraint** - keeps the HUD inside a centred area on wide screens: 4:3, 16:9, 21:9, 32:9 or a custom ratio. Auto (default) uses the whole screen
- **HUD Size** - 0.5 to 1.5
- **Display Aspect** - sets an aspect ratio instead of following the emulator
- **Movies** - Fill (default) shows the whole video as large as the screen allows, Original inside the 4:3 picture of the game
- **Frame Rate** - 60 FPS (default) or Original, the rate of the game
- **Skip Intro** - skips the legal notice, the Criterion logo and the opening video. On by default
- **Skip Press START** - goes on to the profile selection when a controller is connected. On by default
- **Preset** - Vanilla shows the startup videos and the Press START screen, plays videos as the game does and keeps the original frame rate. Recommended (default) and Enhanced turn on the options above. Presets keep your HUD Aspect Ratio Constraint
- **Language** - the texts of the fix are in English, French, German, Italian and Spanish. Auto follows the language of the game

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/main.webp" alt="With the fix"> |
| 16:9: the picture is stretched | Correct proportions and more of the road at the sides |

</div>

### Options compared

<div align="center">

| Side-by-side split screen: Off | Side-by-side split screen: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/split-off.webp" alt="Split screen with one view above the other"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/split-on.webp" alt="Split screen with the views side by side"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

<div align="center">

| Field of View: 1.0 | Field of View: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/fov-10.webp" alt="Field of View 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/burnout3/fov-15.webp" alt="Field of View 1.5"> |

</div>

---

## Known limits

- Burnout 3 has no story cutscenes, so there are no cutscene border options
- Button prompts show the PlayStation 2 buttons
- Resolution, anti-aliasing and window modes are handled by the emulator

---

## Supported version

Burnout 3: Takedown for PlayStation 2:

- **SLUS-21050** (crc: **BEBF8793**)

---

## Installation

1. Get [PCSX2F](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest) (PCSX2 Fork With Plugins).
2. Download the `.zip` from this release and extract it into the emulator folder, keeping its `PLUGINS` folder.
3. Set the aspect ratio or the window size in the emulator, then start the game.
4. Change the settings under **Plugins** in the main menu, on fusionfix.io, in FusionFixHub or in `PLUGINS/Burnout3.PCSX2F.FusionFix.cfg`, which the fix creates on its first start. Display settings apply during play within about a second; Skip Intro, Skip Press START and Frame Rate apply at the next start of the game.

> [!NOTE]
> If an older `PLUGINS/Burnout3.PCSX2F.WidescreenFix.elf` is still there, delete it. It is part of this Fusion Fix now; while it is installed, the Fusion Fix stays off and says so on screen.

> [!TIP]
> Keep the FMV aspect ratio switch of PCSX2F off; the fix fits the videos itself. With the aspect ratio of the emulator on Stretch, the fix follows the shape of the window.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

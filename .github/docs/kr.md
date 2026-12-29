<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr/main.webp" width="760" alt="Knight Rider: The Game at 16:9">

**Knight Rider: The Game Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling and field of view for widescreen displays.

[Website](https://thirteenag.github.io/wfp#kr) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/KnightRider.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - Any resolution, also wider than the original limit of 2048 pixels. The 3D view keeps its height and shows more at the sides.
- **HUD** - Side elements follow the chosen HUD Aspect Ratio Constraint, centred elements stay in the middle. The normal HUD and cockpit retain their proportions. The cockpit view widens at the sides like the other views: the roof lining and the doors continue past the original dashboard, with the side windows between them. The cockpit's own displays stay on its windscreen and dashboard.
- **Frame rate** - An adjustable limit replaces those of the game, and the game keeps its speed at higher frame rates.
- **Window modes** - Fullscreen, framed windowed and borderless modes. Resolution and mode changes require restarting, and the window can't be resized by dragging its edges.
- **Intro skip** - Skips the startup logos and legal screen. Story scenes remain available.
- **Start-up abort** - Fixes the start-up abort on systems where the game's mouse setup fails.

---

## New Options

- **Field of view factor** - 0.5–2.0, live; 1.0 preserves the intended gameplay view. Scripted shots use their own framing.
- **Resolution width / height** - 0 selects the desktop resolution; restart required.
- **Window mode** - Fullscreen, Windowed or Borderless; restart required. Borderless uses the desktop resolution.
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; 4:3, 16:9, 21:9 or 32:9 limits the HUD to a centered box. Applies live.
- **Frame rate limit** - Choose Monitor, Unlimited or a cap from 30 to 1000 FPS. Default 60 FPS. Applies live.
- **Cutscene borders** - Off, Letterbox, Pillarbox or Both; applies live. Letterbox keeps the original strips above and below, Pillarbox keeps the original 4:3 story framing with black bars at the sides, Both combines them, Off fills the screen.
- **Pause when unfocused** - Pauses gameplay while another window is active; applies live.
- **Confine cursor** - Keeps the cursor inside the focused game window; applies live.
- **Skip intro** - Enabled by default; restart required.
- **Skip press start** - Automatically continues past the startup Press Start screen; restart required.
- **Controller icons** - Auto, Xbox, PlayStation or Nintendo button labels; applies live. Auto uses Xbox labels because XInput does not identify the controller family.
- **Text language** - Auto, English, French, German, Italian or Spanish for the fix's settings and help.
- **Check for updates** - Optional update notice at the main menu; disabled by default.

Recommended is the default preset. Vanilla and Enhanced are also available; no preset changes the resolution.

---

## Controller

XInput controllers work out of the box; PlayStation and Nintendo controllers through Steam Input or DS4Windows.

| Button | Action |
|---|---|
| Left stick | Steer |
| RT, LT | Accelerate, brake |
| A | Turbo Boost |
| B | Reverse |
| X | Super Pursuit Mode |
| Y | Scan |
| LB, RB | Ski left, right |
| Right stick click | Night vision |
| Left stick click | Reset KITT |
| D-pad left, right | Scan target |
| View, Menu | Camera, pause or start a mission |

In menus the D-pad moves, A confirms and B returns. The Controls page and the menus show the labels of the device used last.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr/after.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the desert at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

---

## Known limits

- The fix adds no settings page inside the game; change the settings on fusionfix.io or in FusionFixHub
- The game has fixed camera positions, no free-look camera and no vibration

---

## Installation

1. Extract the fix archive beside the game executable, keeping its folders.
2. Start the game. Change the settings on fusionfix.io or in FusionFixHub. The fix creates `scripts/KnightRider.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

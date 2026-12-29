<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr2/main.webp" width="760" alt="Knight Rider 2: The Game at 16:9">

**Knight Rider 2: The Game Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, field of view and video scaling for widescreen displays.

[Website](https://thirteenag.github.io/wfp#kr2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/KnightRider2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - Any resolution, also wider than the original limit of 2048 pixels. The view keeps its height and shows more at the sides.
- **HUD** - Auto places the HUD near the screen edges; a HUD Aspect Ratio Constraint keeps it inside a centred area. The cockpit view widens at the sides like the other views: the roof lining and the doors continue past the original dashboard, with the side windows between them; its instruments stay on the dashboard. Menu artwork keeps its original proportions.
- **Videos** - Original fits the whole video in the original 4:3 presentation. Fill removes the encoded black borders from the intro and keeps the full picture for videos that use it, including the flash in New Game.
- **Frame rate** - An adjustable limiter replaces the native limits, and game time follows real time.
- **Window modes** - Choose fullscreen, framed windowed or borderless. Resolution and mode changes require a restart.
- **Intro skip** - Skips the startup logos and legal screens; mission scenes remain available.
- **Start-up abort** - Fixes the start-up abort on systems where the game's mouse setup fails.

---

## New Options

- **Field of view factor** - 0.5–2.0, live; 1.0 keeps the intended gameplay view. Story shots keep their own framing.
- **Resolution width / height** - 0 uses the desktop resolution; restart required.
- **Window mode** - Fullscreen, Windowed or Borderless; restart required. Borderless uses the desktop resolution.
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; 4:3, 16:9, 21:9 or 32:9 places the HUD inside a centered box. Applies live.
- **Frame rate limit** - Choose Monitor, Unlimited or a cap from 30 to 1000 FPS. Default 60 FPS. Applies live.
- **Cutscene borders** - Change during a story scene. Off opens the view to fill the screen. Letterbox keeps the original top and bottom strips. Pillarbox keeps the original 4:3 framing with side borders on wider screens. Both combines the two.
- **Pause when unfocused** - Pauses gameplay while another window is active; applies live.
- **Video framing** - Original or Fill, as described above.
- **Confine cursor** - Keeps the cursor inside the focused game window; applies live.
- **Skip intro / Skip press start** - Enabled by default; restart required.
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
| A, B, X, Y | Laser, plasma, rockets, no weapon |
| RB | Fire the selected gadget |
| LB | Jump |
| Left stick click | Reset the car |
| Right stick click | Scan |
| Right stick | Shield, micro jammer, target and camera |
| D-pad | Super Pursuit Mode, targets, ski modes |
| View, Menu | Camera, pause |

In menus the D-pad moves, A confirms and B goes back; in the quit question A answers yes and B no. The Controls page and the menus show the labels of the device used last.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr2/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr2/after.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the scene at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr2/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr2/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr2/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/kr2/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

---

## Known limits

- The fix adds no settings page inside the game; change settings on fusionfix.io or in FusionFixHub.
- Resolution and window mode changes need a restart.
- Auto controller labels are Xbox labels, because XInput does not tell which controller family is connected.
- The in-game pause, quit, retry and loading boxes show no controller button pictures; their keyboard key pictures are hidden while a pad is used.

---

## Installation

1. Extract the fix archive beside the game executable, keeping its folders.
2. Start the game. Change the settings on fusionfix.io or in FusionFixHub. The fix creates `scripts/KnightRider2.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

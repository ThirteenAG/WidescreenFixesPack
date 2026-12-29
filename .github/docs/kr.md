<div align="center">

<img src="https://thirteenag.github.io/screens/kr/main2.jpg" width="760" alt="Knight Rider: The Game Fusion Fix">

**Knight Rider: The Game Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling and field of view for widescreen displays.

[Website](https://thirteenag.github.io/wfp#kr) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/KnightRider.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** — Supports custom resolutions, including render targets wider than the original 2048-pixel limit. The 3D view widens at the sides while keeping its original height, and visibility follows the corrected camera.
- **HUD** — Side elements follow the chosen HUD box while centered elements stay centered. The normal HUD and cockpit retain their proportions. The cockpit view widens at the sides like the other views: the roof lining and the doors continue past the original dashboard, with the side windows between them. The cockpit's own displays stay on its windscreen and dashboard.
- **Frame rate** — Replaces both native frame caps with one adjustable limiter. Game time follows real time at higher frame rates.
- **Window modes** — Fullscreen, framed windowed and borderless modes, with a DPI-aware client area. Resolution and mode changes require restarting, and the window can't be resized by dragging its edges.
- **Intro skip** — Skips the startup logos and legal screen. Story scenes remain available.
- **Start-up abort** — Fixes the start-up abort on systems where the game's mouse setup fails.

## Options

- **Field of view factor** — 0.5–2.0, live; 1.0 preserves the intended gameplay view. Scripted shots use their own framing.
- **Resolution width / height** — 0 selects the desktop resolution; restart required.
- **Window mode** — Fullscreen, Windowed or Borderless; restart required. Borderless uses the desktop resolution.
- **HUD aspect ratio constraint** — Auto uses the screen edges; 4:3, 16:9, 21:9 or 32:9 limits the HUD to a centered box. Applies live.
- **Frame rate limit** — Choose Monitor, Unlimited or a cap from 30 to 1000 FPS. Default 60 FPS. Applies live.
- **Cutscene borders** — Off, Letterbox, Pillarbox or Both; applies live. Letterbox keeps the original strips above and below, Pillarbox keeps the original 4:3 story framing with black bars at the sides, Both combines them, Off fills the screen.
- **Pause when unfocused** — Pauses gameplay while another window is active; applies live.
- **Confine cursor** — Keeps the cursor inside the focused game window; applies live.
- **Skip intro** — Enabled by default; restart required.
- **Skip press start** — Automatically continues past the startup Press Start screen; restart required.
- **Controller icons** — Auto, Xbox, PlayStation or Nintendo button labels; applies live. Auto uses Xbox labels because XInput does not identify the controller family.
- **Text language** — Auto, English, French, German, Italian or Spanish for the fix's settings and help.
- **Check for updates** — Optional update notice at the main menu; disabled by default.

Settings can be changed on fusionfix.io or in FusionFixHub. Live settings apply while the game runs; other changes show a restart requirement. Recommended is the default preset. Vanilla and Enhanced are also available; no preset changes the resolution.

## Controller

The archive includes Xidi for the game's native DirectInput controls. Connect an XInput controller, or expose a PlayStation or Nintendo controller through Steam Input or DS4Windows.

Use the left stick to steer, RT to accelerate and LT to brake. A activates Turbo Boost, B reverses, X activates Super Pursuit Mode, Y scans, LB/RB ski left/right, the right-stick button toggles night vision and the left-stick button resets KITT. View/Back changes camera, Menu/Start pauses or starts a mission, and d-pad left/right selects the scan target. Menus use the d-pad, A to confirm and B to return. The Controls page and the OK/Yes and Back/No labels of the front-end menus switch their button labels with the last device used.

The PC engine has fixed camera positions and no free-look camera or force-feedback effects. No separate camera-speed, invert-look or vibration option is needed. The game uses rendered story scenes and contains no separate video movies requiring a playback-mode option.

## Installation

1. Extract the fix archive beside the game executable, preserving its folders and the included Xidi files.
2. Start the game once to create `scripts/KnightRider.FusionFix.cfg`.
3. Change settings in FusionFixHub or on fusionfix.io.

The original options pages use fixed scene assets. Configure the fix through FusionFixHub.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

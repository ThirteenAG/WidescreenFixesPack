<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/main.webp" width="760" alt="Enter the Matrix at 16:9">

**Enter the Matrix Fusion Fix** brings a wider view, a HUD at the screen edges and whole movies to widescreen displays, and adds cutscene borders, window modes, a frame rate limit and the console controller layout.

[Website](https://thirteenag.github.io/wfp#enterthematrix) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/EnterTheMatrix.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - MatrixOptions lists every display mode. The desktop resolution is used when none is saved
- **Aspect ratio** - wide screens show more at the sides, and nothing disappears there
- **HUD** - Health, Focus and the weapon display sit at the screen edges in their original size and shape
- **Menus and 2D screens** - menus, pause and loading screens, subtitles and messages keep their 4:3 layout in the middle of the screen; on screens narrower than 4:3 they get black bars above and below instead of being cut off
- **Movies** - every movie is shown whole and undistorted
- **Cutscenes** - keep their original 16:9 framing with black borders, or fill the screen
- **Window** - windowed mode starts at the chosen resolution; drag the frame to resize the game
- **Display scaling** - the game is sharp on scaled (high-DPI) desktops
- **Mouse** - no movement is lost

---

## New Options

The game has a new page: **Options > Plugins** in the title menu. Changes apply at once unless the table says restart. FusionFixHub and fusionfix.io change the same settings.

| Setting | What it does |
|---|---|
| HUD Aspect Ratio Constraint | Auto puts the HUD at the screen edges, a ratio keeps it in a centred area |
| Field of view factor | 0.5–2.0. Cutscenes, sniper scopes and binoculars keep their original framing |
| Cutscene borders | Both (default) always keeps the original 16:9 picture; Letterbox keeps only the bars above and below, Pillarbox only those at the sides; Off fills the screen |
| Movie framing | Original aspect shows the whole movie inside the centred 4:3 frame, Fill as large as the screen allows, without cutting anything off |
| Frame rate limit | 30–1000 FPS, the refresh rate of the monitor, or Off. The game or VSync may set a lower limit |
| Window mode | Fullscreen, Windowed at the resolution chosen in MatrixOptions, or Borderless at that of the monitor |
| Skip intro | Skips the logo movies and the copyright notice; restart |
| Pause in background | In Windowed and Borderless the game pauses while another window is active |
| Confine cursor | Keeps the cursor inside the active game window |
| Controller buttons | Xbox, PlayStation or Nintendo names on the Controls pages; Auto uses Xbox names |
| Check for updates | Shows a notice on the title screen; off by default |

### Presets

| Preset | Cutscene borders | Movies | Intro | Frame rate |
|---|---|---|---|---|
| Vanilla | Letterbox | Original aspect | Shown | That of the game |
| Recommended (default), Enhanced | Both | Fill | Skipped | 60 FPS |

---

## Controller

An Xbox-style controller has the console layout by default, also with settings saved earlier.

| Button | On foot | Driving |
|---|---|---|
| A | Jump | Emergency brake |
| X | Punch, fire | |
| B | Kick | Fire |
| Y | Action | |
| LB | Focus | |
| LT, RT | Strafe | Brake, accelerate |
| Right stick click | Toggle weapon | |
| D-pad up, down | Zoom | |
| Back | Weapon select | |
| Start | Pause menu | |

- The second column of the Controls pages (Fighting, Driving, Hovercraft) changes the buttons and names them (A, LB, D-pad Up) instead of "Joy Button" numbers
- In the menus the D-pad moves, A accepts and Start goes back

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the hall, the HUD at the screen edges |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view factor: 1.0 | Field of view factor: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/fov-10.webp" alt="Field of view factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/fov-15.webp" alt="Field of view factor: 1.5"> |

</div>

<div align="center">

| Movie framing: Original aspect | Movie framing: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/movie-original.webp" alt="Movie framing: Original aspect"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/enterthematrix/movie-fill.webp" alt="Movie framing: Fill"> |

</div>

---

## Known limits

- Alt+Enter switching is not supported; change Window Mode in the menu instead.
- Tips name actions (JUMP, ACTION, ...), not keys or buttons.
- In Fill, the subtitles of the story movies are shown over the bottom of the picture instead of below it.

---

## Supported versions

`Matrix.exe` (1.0), `Matrix12.exe` and the `Matrix.exe` of the DVD release (1.2), `MatrixOptions.exe` and `MatrixOptions12.exe`.

---

## Installation

1. Download the fix archive from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders in the archive.
3. Start the game once to create `scripts/EnterTheMatrix.FusionFix.cfg`.
4. Change settings in the title menu under Options > Plugins, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

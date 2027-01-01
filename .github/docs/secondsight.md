<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/main.webp" width="760" alt="Second Sight at 16:9">

**Second Sight Fusion Fix** corrects resolution handling, aspect ratio and field of view for widescreen displays, adds window modes, a frame rate limit, HUD and cutscene framing options, and skips the startup logos.

[Website](https://thirteenag.github.io/wfp#secondsight) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SecondSight.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - The game's Graphics Options list every resolution the monitor offers (each at its highest refresh rate) instead of five 4:3 modes, and the game starts at the resolution chosen there.
- **Aspect ratio and field of view** - Correct widescreen projection for gameplay, cutscenes and the 3D menus, with the original tuned framing; it follows a resolution change.
- **Menus** - The menus stay in their 4:3 frame in the middle of the screen.
- **Display scaling** - The game gets the full resolution on scaled desktops.
- **Windowed mode** - At desktop resolution the picture fills the monitor and the taskbar stays behind the game.
- **Mouse** - the same movement always turns the view by the same angle, at any speed and frame rate, and slow movements are no longer lost. This applies to the view behind the player, to first person and to aiming. The mouse sensitivity of the game still applies
- **Frame rate** - The game no longer drops to a few frames per second when the PC has been running for many days.

---

## New Options

The game has a new page: **Options > Plugins**, in the main menu and in the PDA. The description of a setting says when it needs a restart. FusionFixHub and fusionfix.io can change the settings too, also while the game runs.

- **Window mode** - Fullscreen, Windowed or Borderless, then restart. Windowed gives a centred window whose picture area is exactly the chosen resolution. A window as big as the monitor puts its frame outside the screen. Borderless covers the monitor and renders at its resolution. The selected game resolution applies again in Windowed or Fullscreen mode.
- **Frame rate limit** - The monitor's refresh rate (default), off, or a number of frames per second; applies at once.
- **HUD Aspect Ratio Constraint** - Auto keeps the HUD at the screen edges; a ratio such as 16:9 keeps it in a centred area of that shape. Applies at once.
- **Cutscene borders** - Letterbox keeps the game's bars above and below cutscenes; Pillarbox keeps the picture at 4:3 between side bars on wider screens; Both (default) does both and shows the original framing; Off fills the screen. Applies at once.
- **Movie framing** - How the logo videos at the start are shown on wider screens: the whole video inside the game's centred 4:3 frame (Original) or fitted to the screen (Fill, default); nothing is cut off.
- **Field of view** - A multiplier (0.5–2.0, default 1.0) on the gameplay camera, limited to 150 degrees horizontally; applies at once. Cutscenes keep their own.
- **Skip intro** - On by default: the game starts at the title screen, past the logo videos and the copyright screen. Needs a restart.
- **Pause in background** - In a window mode, On pauses the game while another window is active. Off keeps it running. Applies at once. Closing the window while the game is paused quits it.
- **Raw mouse input** - On by default. Reads the mouse directly, so slow movements and mice with a high polling rate lose nothing. Off reads it through DirectInput. Needs a restart.
- **Mouse sensitivity** - A multiplier (0.1–5.0, default 1.0) on the mouse speed set in the game's options, for looking and aiming. Applies at once.
- **Confine cursor** - Keeps the mouse cursor inside the game window while the game is active.
- **Check for updates** - Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and names it in one line under the game's logo on the title screen; FusionFixHub opens when you close the game.
- **Resolution width / height** - Only in the cfg and FusionFixHub's text editor: override the resolution chosen in the game. 0 uses the game's choice.

| Preset | Intro | Cutscenes | Logo videos | Frame rate |
|---|---|---|---|---|
| Vanilla | Shown | Bars of the game | With black bars | As in the original |
| Recommended, Enhanced | Skipped | Also bars at the sides | Fitted to the screen | Refresh rate of the monitor |

Presets don't change the window, resolution and input settings. The texts are in English, French, German, Italian and Spanish.

---

## Controller

The PC version reads only the keyboard and mouse. The fix comes with Xidi, which turns an Xbox-compatible controller into the default keys and mouse of the game. Keep the default controls of the game for it; the layout is in `Xidi.ini`.

| Button | Action |
|---|---|
| Left stick, right stick | Move, look |
| RT, LT | Fire, aim |
| A, B, X, Y, LB, RB, D-pad | As on the consoles |
| Stick clicks | Crouch and zoom |
| Start | In-game menu |

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the room at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/secondsight/fov-15.webp" alt="Field of view: 1.5"> |

</div>

---

## Known limits

- Button prompts name the keyboard keys also when a controller is used.
- The menu logo may still sit partly above the top edge in some views.
- Wider views (field of view above 1.0) can show through-wall rendering in some locations.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/SecondSight.FusionFix.cfg` with every setting.
4. Pick the resolution in the game's Graphics Options and configure the fix under Options > Plugins, in FusionFixHub or on fusionfix.io. Restart when an option requires it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

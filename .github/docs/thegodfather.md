<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thegodfather/main.webp" width="760" alt="The Godfather at 16:9">

**The Godfather Fusion Fix** corrects resolution handling, HUD scaling and field of view for widescreen displays.

[Website](https://thirteenag.github.io/wfp#thegodfather) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TheGodfather.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Windowed mode** - At desktop resolution the picture fills the monitor and the taskbar stays behind the game.
- **Resolution** - the Video Resolution list of the game has every mode of your display, sorted by size and with the highest refresh rate. Choose one and press OK
- **HUD** - health, cash, weapon and radar sit at the screen edges and keep their size and proportions
- **Menus** - keep a centred 4:3 layout on wide screens and fit inside narrower windows. Character creation shows the whole character
- **Mouse** - looking around, aiming and the view from behind a wall follow the mouse exactly: the same movement always turns the view by the same angle, at any speed and frame rate. The sensitivity and the inverted axis of the game still work
- **Window** - can be resized by dragging its border, in menus and while playing; the size is kept for the next start. The shadow under the character stays intact after that and after switching to another program
- **Crash** - the game no longer crashes when another program takes over the screen
- **Closing the window** - ends the game at once; a save that is being written is finished first

---

## New Options

The game has a new page: **Options > Video > Plugins > The Godfather Fusion Fix**. With a controller, press Y on the Video page. F1 shows the whole description of a setting. A notice says when a restart is needed. FusionFixHub and fusionfix.io change the same settings.

### Picture

- **Window Mode** - Fullscreen, Windowed or Borderless. Needs a restart
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; 4:3, 16:9, 21:9 or 32:9 keep the HUD in a centred area
- **Field of View Factor** - 1.0 keeps the view of the game, larger values widen it
- **Cutscene Borders** - Both shows the original 16:9 picture as large as the screen allows. Letterbox keeps the original bars above and below, Pillarbox limits the picture to its 4:3 frame, Off fills the screen with a wider view. **Animated Cutscene Borders** keeps the sliding bars of the game; Off shows and removes them at once
- **Movie Framing** - Original Aspect shows the whole movie in the centred 4:3 frame of the game, Fill fits it to the screen
- **Frame Rate Limit** - 30–1000 FPS, Unlimited (0) or Monitor Refresh Rate (-1)
- **Vertical Synchronization** - can hold the frame rate at the refresh rate of the display; turn it off for a higher limit. Needs a restart

### Controls

- **Raw Mouse Input** - on by default; loses nothing with a high polling rate. Needs a restart
- **Mouse Sensitivity** - multiplies the speed set in the game, from 0.1 to 5
- **Controller Icons** - Automatic (Xbox), Xbox, PlayStation or Nintendo
- **Controller Camera Speed**, **Invert Controller Y Axis** and **Vibration** - for the right stick and the rumble. Rumble stops while the game is paused or in the background
- **Confine Cursor** - keeps the cursor inside the active game window, on by default

### Game

- **Skip Intro** - skips the startup logos
- **Pause When Unfocused** - pauses the game while another window is active
- **Check for Updates** - off by default. On checks once for a newer version and shows a notice in Plugins

The presets are Vanilla, Recommended and Enhanced; the fixes stay on in all of them. Recommended uses 60 FPS without vertical synchronization.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thegodfather/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thegodfather/main.webp" alt="With the fix"> |
| The picture is stretched to 16:9 | Correct proportions, more of the room at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thegodfather/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thegodfather/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view factor: 1.0 | Field of view factor: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thegodfather/fov-10.webp" alt="Field of view factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thegodfather/fov-15.webp" alt="Field of view factor: 1.5"> |

</div>

---

## Known limits

- A small part of the original tab border remains visible on the Plugins pages
- Antialiasing is the one built into the game

---

## Installation

1. Extract the archive beside the game executable, keeping its folders.
2. Launch the game. The settings are saved in `scripts/TheGodfather.FusionFix.cfg`.
3. Change them in the game, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

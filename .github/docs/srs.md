<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/srs/main.webp" width="760" alt="Street Racing Syndicate at 16:9">

**Street Racing Syndicate Fusion Fix** corrects resolution handling, aspect ratio, HUD, menus, movies and field of view for widescreen displays and adds window modes.

[Website](https://thirteenag.github.io/wfp#srs) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/StreetRacingSyndicate.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Taskbar** - The taskbar stays behind the game when its window covers the monitor.
- **Resolution** - The game's own Resolution option (Options > Display) lists the monitor's modes in the common shapes (4:3, 16:10, 16:9, 21:9 and the desktop's own), not only 4:3 ones, and the chosen one applies after a restart, as the game says. Until one is chosen the game renders at the desktop resolution. A width and height set in FusionFixHub or the settings file take priority.
- **Field of view** - Wide screens show more at the sides, the height of the original 4:3 picture stays.
- **HUD** - The timers, lap and position, the minimap, the rev counter, speed and gear can sit at the screen edges or inside a centred area, also for both players in two-player split screen.
- **Menus** - Menus, loading screens, the pause pages and the title keep their 4:3 layout without stretching; fades and dimming cover the whole screen. On 5:4 screens it gets black bars above and below, so nothing is cut off.
- **Movies** - The story movies are 16:9 pictures; Original shows them as the game does, inside the 4:3 frame, and Fill shows them as large as the screen allows. Nothing is cropped.
- **Scripted camera moments** - The start of street events and other scripted camera moments keep their 16:9 framing with borders by your choice.
- **Frozen picture** - The game keeps drawing after another program changes the display mode or takes over full screen.
- **Window modes** - Fullscreen, Windowed or Borderless; a window has a picture area of exactly the chosen resolution, also at high display scaling. In window modes the game is no longer minimized when another window is active.
- **Display scaling** - The game stays sharp on scaled (high-DPI) desktops.

---

## New Options

The game has a new page: **Options > Plugins**. FusionFixHub and fusionfix.io change the same settings.

- **Preset** - Vanilla, Recommended (default) or Enhanced.
- **Display mode** - Fullscreen, Windowed or Borderless (restart). Borderless uses the desktop resolution.
- **HUD Aspect Ratio Constraint** - Auto or a centred area (4:3, 16:9, 21:9, 32:9); applies at once.
- **Movie display** - Original (Vanilla) or Fill (Recommended, Enhanced); applies at once.
- **Cutscene borders** - Off, Letterbox (Vanilla), Pillarbox or Both (Recommended, Enhanced); applies at once. In events whose whole race uses the 16:9 framing, Pillarbox and Both also frame the race, and the HUD stays on the picture.
- **Animated borders** - The cutscene borders slide as in the original game. Turn this off to show them at once.
- **Skip intro** (restart) - Skips the Namco logo and the studio logo movie. The legal screens shown while the game loads stay, and the opening movie still plays (Enter skips it). Vanilla off, Recommended and Enhanced on.
- **Skip title screen** (restart) - Continues past "Please press ENTER to begin" once at startup. Vanilla off, Recommended and Enhanced on.
- **Text language** - Auto, English, French, German, Italian or Spanish for the fix's settings; change it in FusionFixHub or the settings file, then reopen Plugins.
- **Pause when inactive** - In Windowed and Borderless modes the game stops while another window is active; turn it off to keep it running. Fullscreen always minimizes and pauses as before.
- **Field of view** - 0.5–2.0 while driving; 1.0 keeps the intended framing. Scripted camera moments keep theirs. Applies at once.
- **Confine cursor** - Keeps the pointer inside the active game window; applies at once.
- **Gamepad icons** - While a controller is in use, the Enter, Esc, Space, Backspace and arrow key pictures in prompts show the controller's buttons: Automatic (Xbox), Xbox, PlayStation or Nintendo; applies at once. Keyboard or mouse input brings back the keys. With the included controller chosen under **Options > Controls**, the controls screen names its buttons and sticks (A, LB, LS Left...) in the same set instead of button numbers.
- **Check for updates** - Optional notice at the main menu, off by default.
- **Resolution width/height** are in FusionFixHub and the settings file; 0 uses the game's Resolution option.

Defaults are the Recommended preset. No preset changes the resolution or the display mode.

---

## Controller

An Xbox-style controller works without setup for player 1, next to the keyboard:

| Button | Action | Button | Action |
|---|---|---|---|
| RT | Accelerate | LT | Brake / Reverse |
| Left stick, D-pad | Steer, menus | A | NOS, menu select |
| B | Rear view, menu back | X | Hand brake |
| Y | Change view | RB / LB | Gear up / down |
| LS | Clutch | RS | High beam |
| Back | View map | Start | Pause |

Both triggers are analog and can be held together. Choosing the controller under **Options > Controls** gives the game's own controller layout instead, which can be changed there.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/srs/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/srs/after.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the track at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/srs/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/srs/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

---

## Known limits

- On monitors with very many modes the Resolution list leaves out the smallest ones
- A new window size needs a restart
- The frame rate stays at 60 FPS. The cars move in steps of 1/60 of a second, at least one for every frame, so a higher frame rate would make the game faster

---

## Installation

1. Download the fix archive from this release.
2. Extract it into the game folder, keeping the folders in the archive (the fix goes to `Bin`).
3. Start the game once to create `Bin/scripts/StreetRacingSyndicate.FusionFix.cfg`.
4. Change settings in the game under Options > Plugins, in FusionFixHub or on fusionfix.io.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

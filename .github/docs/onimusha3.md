<div align="center">



<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/main.webp" width="760" alt="Onimusha 3 at 16:9">



**Onimusha 3: Demon Siege Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, field of view and video scaling for widescreen displays.



[Website](https://thirteenag.github.io/wfp#onimusha3) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Onimusha3.FusionFix/dllmain.cpp)



</div>

---

## Fixes

- **Resolution** - uses the size of the desktop, also with Windows display scaling above 100%. Choose another one in the Resolution row of the game or set a width and height on fusionfix.io or in FusionFixHub; it applies at once
- **HUD** - sits at the screen edges and keeps its proportions
- **Videos** - always show the whole picture
- **Frame rate** - the game keeps its original 60 updates per second at any limit
- **Saves** - stay in the `SAVE` folder of the game. If it can't be written, `Saved Games\Onimusha 3\SAVE` is used, and an existing save is copied there once

---

## New Options

The game has a new page: **Options > Plugins > Onimusha 3 Fusion Fix**. **Details** shows the whole help text. A warning appears when a change needs a restart.

- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; 4:3, 16:9, 21:9, 32:9 or your own ratio keep the HUD in a centred area
- **FOV Factor** - field of view of the normal gameplay camera, 1.0 by default
- **Cutscene Borders** - Off, Letterbox, Pillarbox or Both. **Animated Cutscene Borders** keeps the fade of the game; off shows them at once
- **Video Mode** - Original keeps the whole 4:3 picture with black bars. Fill enlarges it past the bars stored in the videos until the wide picture fits the screen, nothing is cut off
- **Frame Limit** - unlimited, the refresh rate of the monitor or 30-1000 FPS
- **Window Mode** - fullscreen, a resizable window or a borderless window; applies at once. At desktop resolution the taskbar stays behind the game.
- **Pause on Focus Loss** and **Confine Cursor** - for windowed play
- **Skip Intro** - removes the startup logos and the startup logo movie; story and attract movies still play. **Skip Press Start** goes directly to the title menu. Both need a restart
- **Game Language** - texts and fonts of the game, after a restart. **Text Language** - language of the Plugins page: English, French, German, Italian or Spanish
- **Check for Updates** - optional, shows a notice on the Plugins page

| Preset | Cutscene borders | Videos | Frame rate |
|---|---|---|---|
| Vanilla | Letterbox | Original | 60 FPS |
| Recommended | Both | Fill | 60 FPS |
| Enhanced | Both | Fill | Unlimited |

Presets don't change the resolution or the window mode.

---

## Controller

XInput controllers work out of the box, PlayStation controllers through Steam Input or DS4Windows. The settings offer PlayStation icons and Nintendo letters.

The training pages, scrolls and target practice rules show the selected controller buttons or the default keys when you use the keyboard.

| Button | Action |
|---|---|
| A | Interact |
| B | Absorb souls, cancel |
| X, Y | Attack, magic |
| LB, RB | Guard, ready the weapon |
| LT, RT | Map, turn around |
| Left stick click | Transform |
| Right stick click | Firefly jump |
| Back, Start | Inventory, pause |

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/after.webp" alt="With the fix"> |
| The original 4:3 picture with black bars | 16:9: more of the scene at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| FOV factor: 1.0 | FOV factor: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/fov-10.webp" alt="FOV factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/onimusha3/fov-15.webp" alt="FOV factor: 1.5"> |

</div>

---

## Known limits

- Backgrounds and menus keep their centred 4:3 design

---

## Installation

1. Extract the archive into the game folder, keeping its folders.
2. Launch the game. Change the settings on the Plugins page, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

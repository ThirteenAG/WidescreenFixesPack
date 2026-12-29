<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/main.webp" width="760" alt="Silent Hill 3 at 16:9">

**Silent Hill 3 Fusion Fix** brings the game to any resolution and aspect ratio, with an optional modern over-the-shoulder camera, gamepad support, higher quality effects and its settings in the game's own Options screen.

[Website](https://thirteenag.github.io/wfp#sh3) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SilentHill3.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - the desktop resolution by default. The Configuration page of the game lists the sizes your display supports. Borderless uses the desktop size
- **Widescreen** - the view shows more at the sides. Text, menus, items and map markers stay in a centred 4:3 area; fog, haze, blood, lens flares and fades cover the whole screen. The mouse follows the menus
- **Movies** - shown whole at their 14:9 shape, replacement movies at their own
- **Window** - no white border, and a window keeps the chosen size on scaled desktops. Alt+Enter switches between fullscreen and the last window mode
- **Stability** - no registry needed, no "safe mode" reset of the display settings after a crash, no long freeze each time Options opens, a steady 60 FPS
- **Sound and models** - sound effects that went missing on some systems (#421), Father Vincent's glasses (#758)
- **Controllers** - a modern layout, analog sticks without doubled dead zones, button pictures and rumble

---

## Modern camera

<table>
<tr>
<td width="58%" valign="middle">

- **Camera** - the classic fixed angles or a free camera over the shoulder, turned with the right stick or the mouse
- Its speed, inversion, distance and field of view can be set
- The Vanilla preset uses the classic camera, Recommended and Enhanced use the modern one

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/camera-modern.webp" width="360" alt="Heather in the bookshop, seen over her shoulder">

The modern camera

</td>
</tr>
</table>

---

## New Options

The game has a fourth Options page: **Plugins** (LB/RB, Page Up/Down or the title arrows). Open it from the title menu. F1 or the Map button shows the whole description of a setting. Most changes apply at once; a line at the bottom says when a restart is needed. FusionFixHub and fusionfix.io change the same settings.

- **HUD Aspect Ratio Constraint** - Auto keeps the low-health cross in the corner of the screen; a ratio puts it in the corner of a centred area of that shape
- **Field of view** - widens the gameplay view, up to 150 degrees across. Scripted cameras and aiming keep their own framing
- **Cutscene borders** - Letterbox keeps the game's bars above and below, Pillarbox keeps the original 4:3 picture with bars at the sides, Both keeps the original framing exactly, Off fills the screen and shows more at the sides. Changes apply at once, also during a cutscene.
- **Movies** - Original keeps them inside the centred 4:3 frame, Fill fits them to the screen. Both show the whole picture
- **Full-screen pictures** - notes and pictures keep their original framing by default. Fill Screen crops them to fit the display
- **Effects** - Adjust the resolution of soft shadows, depth of field, blur and the Inventory scene preview. Finer fog and anisotropic filtering are also available.
- **Window mode** - fullscreen, windowed or borderless at startup
- **Frame Rate** - 60 FPS by default. 30 FPS, a higher limit, the refresh rate of the monitor or Unlimited can be chosen; the speed of the game stays the same
- **Intro** - Start at the title menu without the logos, the content warning and the opening movie (the opening movie still plays when the title menu is left idle).
- **Silent Hill 2 references** - Keeps the Silent Hill 2 references of the PC release in new games, also without Silent Hill 2 installed. On in Recommended and Enhanced.
- **Controller Icons** - Auto and Xbox, PlayStation or Nintendo. The controller is read through XInput; others work with Steam Input or DS4Windows
- **Pause in background** - pauses the game while its window is inactive
- **Confine cursor** - keeps the pointer inside the game window, on by default. It is released when you leave the game, drag its window or open a system menu
- **Check for Updates** - off by default. On shows available updates on the Options screen

Presets: Vanilla, Recommended or Enhanced; accept twice to confirm.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the scene at the sides |

</div>

### Options compared

<div align="center">

| Camera: Classic | Camera: Modern |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/camera-classic.webp" alt="Camera: Classic"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/camera-modern.webp" alt="Camera: Modern"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Full-screen pictures: Original | Full-screen pictures: Fill Screen |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/images-original.webp" alt="Full-screen pictures: Original"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/images-fill.webp" alt="Full-screen pictures: Fill Screen"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh3/icons-playstation.webp" alt="Controller icons: PlayStation"> |

</div>

---

## Known limits

- The low-health cross is the only part of the HUD in a corner; messages, menus and the inventory keep their centred 4:3 layout
- Cutscenes in the engine of the game stay at 60 FPS, also with a higher limit
- Button pictures are shown on the controller page and in the hint for Extra Options; the other texts of the game name actions, not buttons
- Resizing the window by dragging isn't supported. Custom startup and 3D render sizes are set in the `.cfg` file, FusionFixHub or on fusionfix.io and need a restart

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/SilentHill3.FusionFix.cfg`.
4. Optionally change the settings in the game's Options > Plugins, in FusionFixHub, or on fusionfix.io. Restart the game when an option requires it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

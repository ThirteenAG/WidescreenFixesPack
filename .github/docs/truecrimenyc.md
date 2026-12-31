<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/main.webp" width="760" alt="Times Square in True Crime: New York City at 16:9">

**True Crime: New York City Fusion Fix** brings the PC version to any resolution and aspect ratio, restores leaves, lit windows and soft edges from the console versions, and adds a mouse camera, controller support, new picture options and 60 FPS at the correct game speed.

[Website](https://thirteenag.github.io/wfp#truecrimenyc) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TrueCrimeNewYorkCity.FusionFix/dllmain.cpp)

</div>

---

## Fixes

### Picture

- **Any resolution** - the settings dialog of the game (shown on the first start, or with Ctrl held) lists every display mode. In a window any size works
- **Window and full screen** - at desktop resolution the picture fills the monitor exactly and the taskbar stays behind the game
- **Aspect ratio** - wide screens show more at the sides instead of losing the top and bottom of the picture
- **HUD** - health, badge meter, weapon and money stay at the right side of the screen, the radar, crime alerts, button prompts and phone at the left side, the street sign and objectives in the middle. Mission timers and meters keep their side too. Nothing is stretched
- **Menus, map and loading screens** - keep their 4:3 shape in the middle of the screen, with the map markers in place
- **Cutscenes and title scene** - the borders keep the original picture at any resolution and aspect ratio
- **Movies** - the startup movies are shown whole, never stretched or cut off

### Restored from the console versions

- **Tree foliage** - trees and bushes in Central Park and other parks have their leaves again, lit by the time of day as on the PlayStation 2; the PC version showed bare trees
- **See-through leaves** - potted bushes, flags, signs and other cut-out textures get soft edges as on the PlayStation 2 instead of dark outlines
- **Lit windows** - windows and doors glow at night again as on the Xbox and the PlayStation 2; they stayed dark in the PC version

### Game

- **Shadows** - at 60 FPS, character shadows fade as slowly as at 30 when the light changes direction
- **Traffic** - cars no longer appear at the roadside or far ahead only to vanish a moment later. Traffic stays at the sides of a wide picture, and cars and pedestrians fade in and out
- **Window** - correct size at any Windows display scaling, no stretched picture. Switching to another window does not minimize the game
- **Install path** - the game also starts from folders with long names or characters it cannot read. If that is not possible, the fix shows an error at startup.

---

## New Options

Change the settings in FusionFixHub, on fusionfix.io or in `scripts/TrueCrimeNewYorkCity.FusionFix.cfg`. The option pages of the game are fixed, so there is no page in the game.

<table>
<tr>
<td width="58%" valign="middle">

- **Console Gamma** - darker shadows and richer colors, like the Xbox version
- **Distance Blur** - soft backgrounds in cutscenes and in the distance, like the PlayStation 2 version
- **High Resolution Shadows**, **Bloom** and **Anti-Aliasing** (SMAA)

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/gamma-on.webp" width="360" alt="A cutscene with Console Gamma on">

Console Gamma

</td>
</tr>
</table>

### Picture

- **HUD Aspect Ratio Constraint** - Auto uses the whole screen; a ratio such as 16:9 or 21:9 keeps the HUD in a centred area
- **Field of View** - 0.5 to 2.0 for walking and driving. Aiming, cutscenes, scripted views, loading and pause keep their own framing
- **Cutscene Borders** - Both keeps the original picture with borders above and below or at the sides. Letterbox keeps only those above and below and shows more at the sides. Pillarbox limits the picture to the 4:3 frame. Off fills the screen. **Animated Cutscene Borders** lets them slide in and out as in the original
- **Video Aspect Ratio** - Fill shows the startup movies as large as the screen allows, Original in the 4:3 frame of the game
- **Window Mode** - Fullscreen, a window at the resolution chosen in the settings dialog, or borderless at the resolution of the monitor. Needs a restart

### Game

- **Frame Rate** - 30 (original) or 60 FPS with the correct game speed, also while playing. Scenes that need it still run at 30
- **Skip Intro** - skips the logo movies and the legal notice
- **Pause When Unfocused** - pauses the game while another window is active; off keeps it running
- **Confine Cursor** - keeps the cursor inside the game window while it is active
- **Language** - English (US/UK), French, German, Spanish, Italian or Russian, when the files of that language are installed
- **Check for Updates** - asks fusionfix.io once per start whether a newer version is out; with FusionFixHub installed, it opens on the update when you close the game

### Presets

| Preset | Look | Frame rate | Controller layout |
|---|---|---|---|
| Vanilla | Original cutscene borders and intro movies, no added effects | 30 FPS | Console |
| Recommended (default) | Borders on all sides, intro skipped, high resolution shadows, distance blur, bloom and anti-aliasing | 60 FPS | Modern |
| Enhanced | As Recommended, with Console Gamma | 60 FPS | Modern |

All fixes stay on in every preset.

---

## Controls

### Mouse camera

- The mouse turns the camera on foot and in vehicles and moves the map cursor, with its own speed and vertical inversion
- No Windows pointer speed or acceleration, and smooth with high polling rates
- After 5 seconds without mouse movement the camera of the game takes over again. Look Behind always shows the view behind

### Controller

Xbox and other XInput controllers work in the game and in the menus (A selects, B goes back, Start exits). **Modern Controls** chooses the layout, after a restart:

| Button | On foot, modern | Driving, modern | Console layout |
|---|---|---|---|
| A | Jump | Fire | Light attack, accelerate |
| X | Light attack | Reload | Heavy attack, brake |
| B | Heavy attack | Precision aim | Grapple, handbrake |
| Y | Use, enter cars | Get out | Jump, look behind |
| LB | Grapple | Lock on | Use, car door |
| RB | Reload, block | Handbrake | Reload, block |
| LT | Lock on | Brake, reverse | Lock on |
| RT | Fire | Accelerate | Fire |
| Left stick click | | | Crouch |
| Right stick click | | Look behind | Precision aim |
| Back | | | Badge, siren |
| D-pad | | | Combat mode and weapons |

- In the modern layout the left stick only steers while driving
- One pull of RT fires one shot with single-shot weapons, holding it uses the automatic fire of the weapon. LT and RT work at the same time
- While the controller is in use, the title prompt, menus, prompts, lessons and Controller Info name its buttons; the keyboard or mouse brings the key names back. **Controller buttons** picks Xbox, PlayStation or Nintendo names (Auto uses Xbox names)
- On the quit question, A quits and B stays

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/after.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the room at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Console Gamma: Off | Console Gamma: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/gamma-off.webp" alt="Console Gamma: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/gamma-on.webp" alt="Console Gamma: On"> |

</div>

<div align="center">

| Distance Blur: Off | Distance Blur: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/blur-off.webp" alt="Distance Blur: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/blur-on.webp" alt="Distance Blur: On"> |

</div>

---

## Known limits

- The window cannot be resized while the game runs; choose its size in the settings dialog of the game

---

## Supported versions

Version 1.0, both the `True Crime® New York City.exe` of the DVD (20 MB) and the 5.5 MB `True Crime New York City.exe`.

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders of the archive.
3. Launch the game. The fix creates `scripts/TrueCrimeNewYorkCity.FusionFix.cfg` on its first start.

Keep `d3d8.dll` and `d3d8.ini` beside the game executable; the picture options need them. `dinput8.dll`, `Xidi.32.dll` and `Xidi.ini` are the controller support.

---

## Credits

- [@Parallellines0451](https://github.com/Parallellines0451) (for Xbox 360 gamma)
- [@Tervel1337](https://github.com/Tervel1337) (for bloom and depth of field)
- [@ICantReadYourMind](https://github.com/ICantReadYourMind) (for PostFX module)

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/tcnyc)** - raindrops on the camera while it rains in True Crime: New York City.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/tcnyc)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimenyc/rain-droplets.webp" width="760" alt="True Crime: New York City with Fusion Rain Droplets">

</div>

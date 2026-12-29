<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/main.webp" width="760" alt="Silent Hill 4: The Room at 16:9">

**Silent Hill 4: The Room Fusion Fix** adds widescreen support, a modern camera, analog controller movement and settings in the game's Options screen.

[Website](https://thirteenag.github.io/wfp#sh4) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SilentHill4.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Widescreen** - The view shows more at the sides. The interface, text, menus and pictures stay in a centred 4:3 area; blur, depth of field, glow, full-screen fades, the darkening behind an item's description and effects placed in the 3D world cover the whole screen, and the peepholes and the door scope get black sides. Movies fill the screen with their whole picture, without the black bars that are part of the movie files; the credits stay 4:3.
- **Cutscenes** - Play at 30 FPS instead of 15 (the GOG release already does).
- **Sound and shadows** - The game's hardware check no longer fails on current PCs, so sound effects and real-time shadows stay on and the resolution list isn't limited.
- **Stereo** - The Stereo sound setting works; before, sounds played in mono.
- **Languages** - The French, German, Italian and Spanish texts in the game can be chosen in the Options.
- **Stability** - No registry needed, and no reset to 640x480 after a crash.

---

## Modern camera

<table>
<tr>
<td width="58%" valign="middle">

- **Camera** - the classic view or a modern camera outside the apartment
- Its speed, inversion, distance and field of view can be set
- The Vanilla preset uses the classic camera, Recommended and Enhanced use the modern one

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/camera-modern.webp" width="360" alt="Henry in the subway, seen from behind">

The modern camera

</td>
</tr>
</table>

---

## New Options

The game has a fourth Options page: **Plugins > Fusion Fix**. F1 or the map button shows the whole description of a setting. A notice says when a change needs a restart. FusionFixHub and fusionfix.io change the same settings.

- **Display** - fullscreen, a window or borderless. Alt+Enter switches between fullscreen and the last window mode. Gamma also works in a window
- **Resolution** - in the Options of the game, with all resolutions of the monitor. A borderless window always uses the desktop resolution
- **HUD Aspect Ratio Constraint** - moves the health, charge and interaction indicators to the screen edge or into a centred area of the chosen shape
- **Gameplay FOV** - widens the view, up to 150 degrees across. Aiming and scripted camera shots keep their own framing
- **Cutscene borders** - Off fills the screen; Letterbox keeps the original bars above and below; Pillarbox keeps the 4:3 picture on wider screens; Both combines them
- **Texture filtering** - keeps textures sharp when seen at an angle, up to 16x
- **Intro** - skips the startup logos and goes straight to the title screen (default). Needs a restart
- **Controller icons** - Auto and Xbox, PlayStation or Nintendo, on the button pages
- **Pause in background** - pauses the game while its window is inactive
- **Confine cursor** - keeps the pointer inside the game window. It is released when you leave the game, drag its window or open a system menu
- **Check for Updates** - off by default. On shows available updates on the Options screen

### Controller

The left stick moves Henry analog, and the right stick turns the modern camera. Buttons you changed are kept; otherwise a modern layout replaces the original one. The controller is read through XInput; others work with Steam Input or DS4Windows.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the scene at the sides |

</div>

### Options compared

<div align="center">

| Camera: Classic | Camera: Modern |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/camera-classic.webp" alt="Camera: Classic"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/camera-modern.webp" alt="Camera: Modern"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Gameplay FOV: 1.0 | Gameplay FOV: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/fov-10.webp" alt="Gameplay FOV: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/fov-15.webp" alt="Gameplay FOV: 1.5"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sh4/icons-playstation.webp" alt="Controller icons: PlayStation"> |

</div>

---

## Known limits

- HUD Aspect Ratio Constraint moves the indicators only; the inventory and the other parts of the interface stay centred
- Texts of the game that name controller buttons are not changed
- The frame rate stays at 30 FPS. The game moves everything once per frame, so a higher frame rate would make the whole game faster

---

## Supported versions

The original PC release and the GOG release. In the GOG release the `dinput8.dll` of the archive replaces the one from GOG, so controllers work through Xidi; keep the `d3d8.dll` from GOG. The display mode and resolution of the fix take precedence over GOG's DirectX settings (`dxcfg.exe`); the other settings there still apply.

---

## Installation

1. Extract the archive beside `Silent Hill 4.exe`, keeping its folders.
2. Launch the game to create `scripts/SilentHill4.FusionFix.cfg`.
3. Change the settings in the game, in FusionFixHub or on fusionfix.io.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

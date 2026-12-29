<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesuffering/main.webp" width="760" alt="The Suffering at 16:9">

**The Suffering Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, field of view and video scaling for widescreen displays.

[Website](https://thirteenag.github.io/wfp#thesuffering) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TheSuffering.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - The game's own list offers every display mode, also in windowed mode; the disc check is removed. The first start uses the desktop resolution, later ones the resolution you chose.
- **Field of view** - Wide screens show more at the sides.
- **HUD** - In play the HUD sits at the edges of the screen, or in a centred area of the ratio you choose. Menus, pause and loading screens keep their 4:3 layout.
- **Cutscene borders** - Off, the original letterbox bars, side bars that keep the picture at 4:3, or both.
- **Window modes** - Fullscreen, a window at the chosen resolution, or borderless covering the monitor.
- **Background** - The game can keep running while another window is active, and the cursor stays inside the window.
- **Skip intro** - The Midway and Surreal logo movie is skipped at startup; the legal screen follows for about two seconds, then the menu.
- **Level loading hang** - Loading a level could freeze on multi-core processors; fixed.
- **Crashes** - No crash in windowed and borderless modes, and no crash in The Suffering when the game is minimised during the startup movies.
- **Display scaling** - The game gets the full resolution on scaled desktops.

---

## New Options

- **The Suffering** - field of view and cutscene borders are in **Options > Graphics**, everything else in **Options > Plugins > The Suffering**, also in the pause menu
- **Ties That Bind** - every setting is in **Options > Plugins > The Suffering**

| Setting | Values | Default | Applies |
|---|---|---|---|
| Window mode | Fullscreen, Windowed, Borderless | Fullscreen | after a restart |
| Pause in background | On, Off | On | while playing |
| Confine cursor | On, Off | On | while playing |
| Skip intro logos | On, Off | On | after a restart |
| Check for updates | On, Off | Off | while playing |
| Settings language | Language of The Suffering's Plugins page; FusionFixHub/settings file | Automatic | when the menu opens |
| HUD Aspect Ratio Constraint | Auto, 4:3, 16:9, 21:9, 32:9 | Auto | while playing |
| Cutscene borders | Off, Letterbox, Pillarbox, Both | Both | while playing |
| Field of view factor | 0.5–2.0 | 1.0 | while playing |
| Frame rate limit | 30–60 FPS | 60 | while playing |

**Presets**: Vanilla keeps the original bars above and below and shows the intro. Recommended and Enhanced use both border types and skip the intro. All of them use 60 FPS, a field of view factor of 1.0 and HUD Auto.

---

## Controller

The PC version reads only the keyboard and mouse. The fix comes with Xidi, which turns an Xbox-compatible controller into the default keys and mouse of the game. Keep the default keyboard settings for it; the layout is in `Xidi.ini`.

| Button | Action | Button | Action |
|---|---|---|---|
| Left stick | Move | Right stick | Look |
| RT | Fire | LT | Throw |
| A | Jump | B | Use |
| X | Reload | Y | Insanity |
| LB, RB | Previous, next weapon | D-pad left, right | Thrown weapons |
| D-pad up | Flashlight | D-pad down | Health |
| Left stick click | Run / walk | Right stick click | First person |
| Back | Map | Start | Pause |

In the menus the D-pad or left stick picks and A confirms.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesuffering/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesuffering/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the cell at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesuffering/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesuffering/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesuffering/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thesuffering/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

---

## Known limits

- Hold Shift while starting the game to open its setup dialog. If the desktop resolution is unavailable on a first run, the dialog remains open for a manual choice.
- The game is made for 60 FPS; its physics and timing go wrong above that, so the frame rate limit goes up to 60.
- Button prompts and tutorials name the keyboard keys also when a controller is used.

---

## Supported games

The Suffering and The Suffering: Ties That Bind.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/TheSuffering.FusionFix.cfg`.
4. Configure the fix in the game's options, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

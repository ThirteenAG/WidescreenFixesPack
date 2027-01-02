<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/main.webp" width="760" alt="Skydiving over San Esperito">

**Just Cause Fusion Fix** places the HUD at the screen edges, keeps menus, cinematics and videos in proportion and adds a field of view factor, window modes, a frame rate limit and an intro skip.

[Website](https://thirteenag.github.io/wfp#justcause) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/JustCause.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Taskbar** - The taskbar stays behind the game when its window covers the monitor.
- **Resolution** - Settings > Video > Screen Resolution lists the monitor's own resolutions, up to six, the desktop's included; the choice applies after a restart.
- **Field of view** - The view widens with the screen; the field of view factor widens it further, up to 150 degrees across. Cinematics keep their framing.
- **HUD** - The health bar and weapon selector sit at the left edge, the minimap with its markers, the meter beside it and the distance display at the right edge, or in a centred box of the ratio you choose. Objectives, messages and subtitles stay in the central area.
- **Menus and loading screens** - Kept at their original shape in the middle of the screen.
- **Cinematics** - The in-game cinematic bars are kept (Letterbox), the picture is limited to its original 4:3 shape between side bars (Pillarbox), both, or none so the cinematic fills the screen.
- **Videos** - The story videos keep their aspect ratio and are always shown whole, with black bars where needed.
- **Window modes** - Fullscreen, a window with exactly the chosen resolution, or borderless covering the monitor.
- **Background** - The game can keep running while another window is active; the cursor stays inside the game window while the game is active.
- **Skip intro** - The Avalanche and Eidos logo videos are skipped at startup.
- **Frame rate limit** - An even frame rate limit, 60 FPS by default.
- **Mouse camera** - The camera follows fast mouse movements fully and turns by the same angle at every frame rate, on foot and in vehicles. It no longer keeps turning after the mouse stops.
- **Controller** - The PC game reads only keyboard and mouse; the fix adds controller support. The menu key lines, the prompts in play and the Controls page name the buttons or keys of the device used last.
- **Update notice** - With update checks on, a newer version is announced in one line on the game's menu screens.
- **Display scaling** - The game gets the full resolution on scaled desktops.

---

## New Options

The game has a new page: **Settings > Plugins**, in the main and the pause menu. F1 shows long help texts whole.

| Setting | Values | Default | Applies |
|---|---|---|---|
| Window mode | Fullscreen, Windowed, Borderless | Fullscreen | after a restart |
| Pause on focus loss | On, Off | On | while playing |
| Confine cursor | On, Off | On | while playing |
| Skip intro | On, Off | On | after a restart |
| Movie display | Original, Fill | Fill | while playing |
| HUD Aspect Ratio Constraint | Auto, 4:3, 16:9, 21:9, 32:9 | Auto | while playing |
| Frame rate limit | Unlimited, monitor refresh rate, 30–1000 FPS | 60 | while playing |
| Field of view factor | 0.5–2.0 | 1.0 | while playing |
| Cutscene borders | Off, Letterbox, Pillarbox, Both | Both | while playing |
| Controller buttons | Auto (Xbox), Xbox, PlayStation, Nintendo | Auto | while playing |
| Check for updates | On, Off | Off | while playing |
| Text language | Auto, English, French, German, Italian, Spanish | Auto | while playing |

Presets: Vanilla keeps the original cinematic bars, shows the logo videos and leaves the frame rate unlimited; Recommended and Enhanced use both border types, skip the logos and limit the game to 60 FPS. Videos always retain their aspect ratio. Field of view and HUD Aspect Ratio Constraint keep their current values when switching presets; their defaults are 1.0 and Auto.

---

## Controller

The buttons press the keys bound to each action in Controls, so keys you change there apply to the controller too.

| Button | Action |
|---|---|
| Left stick, right stick | Move, look |
| RT, LT | Fire, aim |
| A, B | Use and enter, jump |
| X, Y | Reload, stunt position |
| LB, RB | Walk and climb, grenade |
| D-pad left, right | Weapons |
| D-pad down, up | Zoom out, horn |
| Right stick click | Vehicle camera |
| Back, Start | Map, pause |

In menus the D-pad or left stick moves, A or Start accepts, B goes back, Y restores the default settings.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/after.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the jungle at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view factor: 1.0 | Field of view factor: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/fov-10.webp" alt="Field of view factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/fov-15.webp" alt="Field of view factor: 1.5"> |

</div>

<div align="center">

| Movie display: Original | Movie display: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/movie-original.webp" alt="Movie display: Original"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/justcause/movie-fill.webp" alt="Movie display: Fill"> |

</div>

---

## Known limits

- The number keys for single weapons have no controller button; the D-pad cycles the weapons.

---

## Supported versions

The Steam and GOG versions of the game. Other releases, such as the Polish 1.0 boxed version, are a different build: the fix shows a message that the version is not supported and the game closes.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/JustCause.FusionFix.cfg`.
4. Configure the fix in Settings > Plugins, on fusionfix.io or in FusionFixHub. Restart the game when an option requires it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

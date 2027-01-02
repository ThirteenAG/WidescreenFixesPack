<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psychonauts/main.webp" width="760" alt="Psychonauts at 21:9">

**Psychonauts Fusion Fix** places the HUD at the screen edges, keeps menus and videos in proportion and adds window modes and an in-game settings page.

[Website](https://thirteenag.github.io/wfp#psychonauts) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Psychonauts.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Taskbar** - The taskbar stays behind the game when its window covers the monitor.
- **HUD** - In play every HUD element sits at its edge of the screen (health and lives on the left; rank, figments, cards and powers on the right), or in a centred box of the ratio you choose. Goal messages stay centred; the journal menus and loading screens keep their 4:3 layout.
- **Field of view** - The game keeps its vertical view at every aspect ratio; the field of view factor widens the normal gameplay camera, up to 150 degrees across.
- **Videos** - The intro and story movies keep their aspect ratio and are always shown whole at 4:3 between black bars.
- **Window modes** - Fullscreen, a window with exactly the chosen resolution, or borderless covering the monitor at its own resolution; switched while playing. Alt+Enter switches between fullscreen and the last window mode.
- **Background** - The game can keep running while another window is active, and the cursor stays inside the window while the game is active.
- **Mouse camera** - The camera follows the whole mouse movement and turns by the same angle at every frame rate. It stops when the mouse stops, and slow movements count in full.
- **Mouse and controller** - Mice with a high polling rate don't slow the game down. XInput controllers can connect and reconnect while the game is running, with the game's mappings and vibration. The device you used last plays, so the mouse also turns the camera while a controller is connected.
- **Skip intro** - The Double Fine logo movie is skipped, and the title screen goes to the menu without "Press ... to begin".
- **Display scaling** - The game gets the full resolution on scaled desktops.

---

## New Options

The game has a new page: open the journal (Esc) and choose **Options > Plugins > Psychonauts Fusion Fix**, from the title screen or while playing. The line at the bottom explains the selected setting and says when a change needs a restart.

| Setting | Values | Default | Applies |
|---|---|---|---|
| Preset | Vanilla, Recommended, Enhanced | Recommended | with Apply preset |
| Window mode | Fullscreen, Windowed, Borderless | Fullscreen | while playing |
| Pause when unfocused | On, Off | On | while playing |
| Confine cursor | On, Off | On | while playing |
| Skip intro | On, Off | On | after a restart |
| Skip press start | On, Off | On | while playing |
| Check for updates | On, Off | Off | while playing |
| Settings language | Language of the Plugins page; FusionFixHub/settings file | Automatic | when the menu opens |
| HUD Aspect Ratio Constraint | Auto, 4:3, 16:9, 21:9, 32:9 | Auto | while playing |
| Field of view | 0.5–2.0 | 1.0 | while playing |
| Frame rate limit | Unlimited, monitor refresh rate, 30–1000 FPS | 60 | while playing |

Vanilla shows the logo and the title prompt and leaves the frame rate unlimited. Recommended and Enhanced skip both and limit the game to 60 FPS. The default field of view factor is 1.0 and the default HUD Aspect Ratio Constraint is Auto. Applying a preset in the journal keeps your current field of view and HUD Aspect Ratio Constraint.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psychonauts/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psychonauts/after.webp" alt="With the fix"> |
| The HUD is stretched | The HUD keeps its proportions |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psychonauts/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psychonauts/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psychonauts/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psychonauts/fov-15.webp" alt="Field of view: 1.5"> |

</div>

---

## Known limits

- The story cutscenes are 4:3 movies without letterbox bars, so there's no cutscene-border setting; they're shown whole at 4:3.
- Scripted cameras, zoom, map views and field of view transitions keep their original framing; the factor changes the normal gameplay and ball cameras.
- A custom window size appears alongside the monitor's display modes in Options > Graphics.

---

## Supported versions

The retail and Steam versions of Psychonauts.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/Psychonauts.FusionFix.cfg`.
4. Configure the fix in the game's journal (Options > Plugins), on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

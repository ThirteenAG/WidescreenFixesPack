<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sniperelite/main.webp" width="760" alt="Sniper Elite at 16:9">

**Sniper Elite Fusion Fix** places the HUD at the screen edges, keeps menus, cinematics and videos in proportion and adds window modes, a frame rate limit and an intro skip.

[Website](https://thirteenag.github.io/wfp#sniperelite) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SniperElite.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Taskbar** - The taskbar stays behind the game when its window covers the monitor.
- **Resolution** - Any resolution; 0 uses the desktop's.
- **Field of view** - Wide screens show more at the sides; the field of view factor widens the view further, up to 150 degrees across.
- **HUD** - The compass, health and weapon panels sit at the edges of the screen, or in a centred area of the ratio you choose. Messages follow it; menus, briefings, loading screens and the scope keep their proportions.
- **Cinematics** - Keep the game's original horizontal bars or turn them off for a full-width view. The game uses several bar heights for its different cinematic effects.
- **Videos** - The intro and story movies keep their aspect ratio. Nothing is cut off or stretched.
- **Window modes** - Fullscreen, a window with exactly the chosen resolution, or borderless covering the monitor at its own resolution.
- **Display scaling** - The game gets the full resolution on scaled desktops.
- **Mouse** - No movement is lost, also with a high polling rate.

---

## New Options

The game has a new page: **Options > Plugins**, in the main menu and in the pause menu. The line under the list describes the selected setting. Settings marked * apply after a restart. fusionfix.io and FusionFixHub change the same settings.

| Setting | Values | Default | Applies |
|---|---|---|---|
| Window mode | Fullscreen, Windowed, Borderless | Fullscreen | after a restart |
| Pause in background | On, Off | On | while playing |
| Confine cursor | On, Off | On | while playing |
| Skip intro logos | On, Off | On | after a restart |
| Skip title screen | On, Off | On | at the next start |
| Check for updates | On, Off | Off | while playing |
| Controller buttons | Auto (Xbox), Xbox, PlayStation, Nintendo | Auto | when a screen opens |
| Text language | Automatic, English, French, German, Italian, Spanish; language of the update notice | Automatic | while playing |
| HUD Aspect Ratio Constraint | Auto, 4:3, 16:9, 21:9, 32:9 | Auto | while playing |
| Cutscene borders | Off, Letterbox, Pillarbox, Both | Both | while playing |
| Video mode | Original aspect, Fill | Fill | while playing |
| Field of view factor | 0.5–2.0 | 1.0 | while playing |
| Frame rate limit | Unlimited, monitor refresh rate, 30–1000 FPS | 60 | while playing |
| Resolution (width, height) | pixels; 0 = desktop | 0 | after a restart |

- **Skip intro logos** - skips the legal screen and the Rebellion logo movie. The intro movie still plays; skip it with the button of the game
- **Skip title screen** - goes on to the main menu without waiting for "Start Game"
- **Cutscene borders** - Letterbox keeps the bars above and below on screens narrower than the cinematic picture, Pillarbox adds bars at the sides on wider screens such as 32:9, Both does both, Off fills the screen
- **Video mode** - Original keeps the whole movie in the centred 4:3 frame of the game, Fill fits it to the screen
- **Check for updates** - shows a newer version at the top of the menu screens

### Presets

| Preset | Cutscene borders | Intro and title screen | Videos | Frame rate |
|---|---|---|---|---|
| Vanilla | Letterbox | Shown | Original aspect | Unlimited |
| Recommended, Enhanced | Both | Skipped | Fill | 60 FPS |

Presets don't change the field of view and the HUD Aspect Ratio Constraint.

---

## Controller

The layout follows the console versions. It is in `Xidi.ini`.

| Button | Action | Button | Action |
|---|---|---|---|
| Left stick | Move | Right stick | Look |
| RT | Fire, throw a grenade | LT | Sniping mode, aim a grenade |
| A | Act, confirm | B | Change posture |
| X | Reload | Y | Lower the weapon |
| LB | Binoculars | RB | Empty lung, take or drop an item |
| Left stick click | Walk | Right stick click | Lock the target |
| D-pad up, down | Zoom while sniping or with binoculars, otherwise open the inventory, use the item | D-pad left, right | Previous or next item or weapon |
| Back | Map | Start | Pause |

- In the menus the D-pad or left stick moves, A selects and B goes back
- Redefine Controls, the action prompts and the key lines of the briefing name the buttons while the controller is in use. **Controller buttons** chooses Xbox, PlayStation or Nintendo names
- Move Camera, the chat keys and the weapon number keys stay on the keyboard

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sniperelite/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sniperelite/main.webp" alt="With the fix"> |
| The picture is stretched to 16:9 | Correct proportions, more of the city at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sniperelite/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sniperelite/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view factor: 1.0 | Field of view factor: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sniperelite/fov-10.webp" alt="Field of view factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sniperelite/fov-15.webp" alt="Field of view factor: 1.5"> |

</div>

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive. Keep `dinput8.dll`, `Xidi.32.dll` and `Xidi.ini` next to the executable for controller support.
3. Launch the game once to create `scripts/SniperElite.FusionFix.cfg`.
4. Configure the fix in Options > Plugins, on fusionfix.io or in FusionFixHub. Restart the game when an option requires it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

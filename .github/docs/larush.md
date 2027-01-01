<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/larush/main.webp" width="760" alt="L.A. Rush at 16:9">

**L.A. Rush Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, field of view and video scaling for widescreen displays.

[Website](https://thirteenag.github.io/wfp#larush) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/LARush.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Taskbar** - The taskbar stays behind the game when its window covers the monitor.
- **Resolution** - Renders at the desktop resolution, or at the resolution set in the fix's options (out-of-range values fall back to the desktop).
- **Aspect ratio** - Correct widescreen projection.
- **HUD and menus** - The minimap, speedometer, top indicators and race timer, lap and position can be positioned at the screen edges or inside a centred area. Menus, loading screens, the pause pages and the big map keep their original 4:3 proportions with black sides.
- **Controller** - An Xbox-style controller works out of the box through the bundled Xidi: A confirms, B goes back and Y gives the menus' DEFAULT and RESTART. While the controller is in use, the title prompt and the menus' button legend name its buttons ("Press MENU to Start", "[A] ACCEPT"); keys or the mouse bring back the keyboard texts. The joystick bindings screens of the main and pause menus show controller button names.
- **Videos** - Original fits the whole video in the original 4:3 presentation. Fill shows each whole video as large as the screen allows and zooms past the black bars encoded in the intro movie.
- **Startup** - The game's CD checks for its movies are handled, so the game runs from the hard disk.
- **Display scaling** - The game stays sharp on scaled (high-DPI) desktops.

---

## New Options

The Options list of the main menu and the pause menu have a new **Plugins** entry after Game Options.

- **Skip intro logos** (restart) - Vanilla off, Recommended and Enhanced on. Skips publisher, studio and technology logos and the legal notice. The story intro remains available and can be skipped normally.
- **Skip title prompt** (restart) - Plays the intro movie first, then advances past the initial title prompt. Vanilla off, Recommended and Enhanced on.
- **Resolution width/height** (restart).
- **Window mode** - Fullscreen, Windowed or Borderless (restart). Borderless uses the desktop resolution.
- **Field of view** - 0.5–2.0; 1.0 preserves the intended driving view. The opening special camera retains its framing.
- **HUD Aspect Ratio Constraint** - Auto or a centered aspect-ratio box; applies live.
- **Cutscene borders** - Off fills the screen. Letterbox adds bars above and below on screens narrower than 4:3. Pillarbox adds side bars on wider screens. Both (the default) uses whichever fit the screen needs. Applies live.
- **Frame rate limit** - 30, 60, 90 … 240 frames per second, or Monitor refresh rate (the highest step the display shows); applies live. Races, cars, traffic and the race clock keep their speed at every step. Vanilla 30, Recommended 60, Enhanced 120. The original ran slightly too fast at about 31 frames per second; the fix keeps an exact pace.
- **Menu frame limit** - Applies in menus, including pause, on top of the frame rate limit. 0 disables the additional limit (Vanilla); Recommended and Enhanced use 60. The in-game page offers 0, 30, 60, 120, 144, 165 and 240; in the settings file values from 1 to 29 use 30. Loading and movies keep the game's own timing.
- **Controller labels** - Selects Xbox, PlayStation or Nintendo button names for the title prompt, the menus' button legend and the joystick bindings screen. Auto uses Xbox names; applies live.
- **Pause when unfocused** - Pauses driving while another window is active; applies live.
- **Confine cursor** - Keeps the cursor inside the focused window during gameplay and releases it when the game shows a menu cursor; applies live.
- **Check for updates** - Optional update notice at the main menu; disabled by default.

Recommended is the default preset; no preset changes the resolution.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/larush/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/larush/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the street at the sides |

</div>

### Options compared

<div align="center">

| Cutscene borders: Off | Cutscene borders: Pillarbox |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/larush/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/larush/borders-pillar.webp" alt="Cutscene borders: Pillarbox"> |

</div>

<div align="center">

| Controller labels: Xbox | Controller labels: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/larush/labels-xbox.webp" alt="Controller labels: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/larush/labels-playstation.webp" alt="Controller labels: PlayStation"> |

</div>

---

## Known limits

- The phone shown during story calls is part of the 3D view and keeps its original place left of the center.
- The window size follows the resolution chosen at startup; resizing the window needs a restart.

---

## Installation

1. Download the fix archive from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders in the archive.
3. Start the game once to create `plugins/LARush.FusionFix.cfg`.
4. Change settings in the game under Options > Plugins, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/main.webp" width="760" alt="GUN at 16:9">

**GUN Fusion Fix** corrects resolution handling, aspect ratio, HUD, field of view and mouse for widescreen displays and adds window modes, controller support and settings inside the game.

[Website](https://thirteenag.github.io/wfp#gun) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Gun.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Widescreen** - any resolution and aspect ratio, with more of the scene at the sides
- **HUD** - keeps its proportions: the weapon and health panel at the left edge, the map and instructions at the right edge. Objectives, messages, dialogue and menus stay centred
- **Cutscenes** - keep their original 16:9 frame: bars above and below on narrower screens, at the sides on wider ones
- **Mouse** - looking and aiming follow the mouse exactly: the same hand movement always turns the view by the same angle, and mice with a high polling rate no longer slow the game down
- **Controller** - works out of the box with the Xbox 360 layout of the game; **Options > Controls** changes the buttons. Prompts show the buttons or keys of the device used last
- **Windows** - keep their exact size and aren't minimized when another window becomes active

---

## New Options

The game has a new page: **Options > Plugins > Gun Fusion Fix**, on the retail and digital editions. **Display** also has **Window Mode** and **Field of View**. A notice appears when a change needs a restart.

| Setting | Values | Default |
|---|---|---|
| Resolution width and height | 0 = desktop resolution, or a size, in FusionFixHub or the settings file; restart | 0 |
| Window mode | Fullscreen, Windowed or Borderless; live; Alt+Enter toggles fullscreen and the last window mode | Fullscreen |
| Field of view | 0.5–2.0; larger values widen the gameplay camera view, up to 150° across; live | 1.0 |
| Cutscene borders | Off, Letterbox, Pillarbox or Both; live | Both |
| HUD Aspect Ratio Constraint | Auto for the whole screen width, or 4:3, 16:9, 21:9, 32:9 or a custom ratio; live | Auto |
| Video mode | Original aspect shows the whole frame with its black bars; Fill enlarges the movie past the black bars around the picture until the picture fits the screen, nothing is cut off; live | Fill |
| Pause when unfocused | On pauses while another window is active; live | On |
| Confine cursor | On keeps the cursor inside the active game window; live | On |
| Raw input | Reads the mouse directly for looking and aiming; restart | On |
| Mouse sensitivity | 0.1–5.0, multiplies the mouse speed set in the game's own options; live | 1.0 |
| Gamepad icons | Automatic (Xbox), Xbox, PlayStation or Nintendo button pictures in prompts while the controller is in use; live | Automatic |
| Skip intro | Skip publisher and studio logos while preserving the game's intro; restart | On |
| Check for updates | Off makes no network request; live | Off |

Vanilla shows the logos, keeps the game's own cutscene letterbox and shows videos at their original aspect; Recommended and Enhanced skip the logos, keep the original cutscene frame with borders and fill the screen with video. Texts are available in English, French, German, Italian and Spanish. The in-game menu follows the game's language.

The field of view doesn't change cutscenes. Fullscreen always pauses when another window is active. With **Check for updates** on, a notice appears on the Plugins page when a newer version is available; FusionFixHub opens after the game exits when it is installed.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the place at the sides |

</div>

### Options compared

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Video mode: Original aspect | Video mode: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/video-original.webp" alt="Video mode: Original aspect"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/video-fill.webp" alt="Video mode: Fill"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Gamepad icons: Xbox | Gamepad icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/icons-xbox.webp" alt="Gamepad icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gun/icons-playstation.webp" alt="Gamepad icons: PlayStation"> |

</div>

---

## Known limits

- The game runs and renders at its own fixed 30 frames per second

---

## Installation

1. Download the fix archive from this release.
2. Extract it into the game folder, keeping its folders.
3. Launch the game. Change the settings under **Options > Plugins**, on fusionfix.io or in FusionFixHub. The fix creates `scripts/Gun.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

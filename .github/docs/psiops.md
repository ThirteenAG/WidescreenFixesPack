<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/main.webp" width="760" alt="Psi-Ops at 16:9">

**Psi-Ops: The Mindgate Conspiracy Fusion Fix** corrects widescreen projection, HUD placement, cutscene framing and movie playback, with native in-game settings.

[Website](https://thirteenag.github.io/wfp#psiops) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/PsiOpsTheMindgateConspiracy.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and field of view** - Correct widescreen view, with a field of view setting for gameplay, up to 150 degrees across. Story and zoom views keep their own camera angles.
- **HUD** - Keeps its proportions at the screen edges or inside a narrower centred area.
- **Cutscenes** - Preserve the original framing with borders. Turning borders off expands the view horizontally. The original sliding bars can be replaced with immediate borders.
- **Movies** - The 4:3 movies are shown whole at their own aspect, with black bars where the screen is wider or narrower.
- **Windows** - Fullscreen, Windowed or Borderless. A window has exactly the chosen size, and Windows scaling doesn't blur it. At desktop resolution it fills the monitor and the taskbar stays behind the game.
- **Focus and cursor** - The game can pause while another window is active and keep the cursor inside its window.
- **Frame limiter** - A limit from 30 to 1000 FPS, Unlimited, or the monitor's refresh rate.
- **Skip intro** - Skip publisher, middleware and legal movies; story movies still play.
- **Mouse** - The same mouse movement always turns the view equally far, at any speed and frame rate, and the camera follows at once. Raw input reads the mouse directly, and a sensitivity setting adjusts looking and aiming.
- **Controller** - An Xbox-style controller works without setup, laid out like the console version, and prompts show its buttons while it is in use.
- **Updates** - An optional update notice on the Plugins page, off by default.

---

## New Options

The game has a new page: **Options > Plugins > Psi-Ops Fusion Fix**, in the title and the pause menu. **Field of view factor** is also in **Graphics**. **Details** shows the whole help text. A notice appears when a change needs a restart.

| Setting | Default | Applies |
|---|---|---|
| HUD Aspect Ratio Constraint | Auto | Live |
| Cutscene borders | Both | Live |
| Animated cutscene borders | On | Live |
| Field of view factor | 1.0 | Live |
| Skip intro | On | Restart |
| Window mode | Fullscreen | Live |
| Resolution width / height | Desktop | Restart |
| Confine cursor | On | Live |
| Pause when unfocused | On | Live |
| Raw mouse input | On | Restart |
| Mouse sensitivity | 1.0 | Live |
| Controller buttons | Auto (Xbox) | Live |
| Frame limit | 60 FPS | Live |
| Check for updates | Off | Live |

Vanilla keeps the original letterbox in cutscenes; Recommended and Enhanced also add bars at the sides on wide screens. Presets keep your resolution, window mode and language.

Resolution and language can also be changed on fusionfix.io or in FusionFixHub. A resolution value of 0 uses the desktop.

---

## Controller

An Xbox-style controller works without setup, laid out like the console version. PlayStation and Switch controllers work through Steam Input or DS4Windows.

| Button | Play | Menus |
|---|---|---|
| Left stick | Move | Select |
| Right stick | Look and aim | Cursor |
| RT / LT | Fire / telekinesis | |
| A | Action and jump | Accept |
| B | Wall move | Back |
| X / Y | Melee / lock on | Back (Y) |
| LB / RB | Mind drain / switch weapon | |
| Left / right stick click | Crouch / sniper zoom | |
| D-pad | Up: pyrokinesis, down: mind control, left: remote viewing, right: aura view | Select |
| Back / Start | Inventory / pause | Inventory / back |

- While telekinesis is held, the D-pad raises and lowers the object; through the sniper scope it zooms in and out
- Objectives, tips and menus show the buttons or keys of the device used last. The prompt below a quick tip changes as soon as you switch devices or change **Controller buttons**. PlayStation uses the symbols of the console version
- The controller layout doesn't follow changed key bindings

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/after.webp" alt="With the fix"> |
| The original 4:3 picture with black bars | 16:9: more of the room at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| Field of view factor: 1.0 | Field of view factor: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/fov-10.webp" alt="Field of view factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/psiops/fov-15.webp" alt="Field of view factor: 1.5"> |

</div>

---

## Known limits

- If the installed font lacks an accented letter, menu text uses a readable spelling
- The VSync setting of the game has no effect, the frame limiter of the fix controls the timing
- Resolution changes need a restart. Alt+Enter and resizing the window with the mouse are not supported. The resolution list of the game keeps its old modes; use the resolution settings of the fix for other sizes

---

## Installation

1. Extract the fix archive beside `PsiOps.exe`, preserving its folders.
2. Launch the game once to create `scripts/PsiOpsTheMindgateConspiracy.FusionFix.cfg`.
3. Configure the fix in game, on fusionfix.io or in FusionFixHub. Restart when the menu requests it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thewarriors/main.webp" width="760" alt="The Warriors at 16:9">

**The Warriors Fusion Fix (PPSSPP)** adds widescreen camera and HUD layouts, fitted movies, dual analog controls, optional 60 FPS and faster loading.

[Website](https://thirteenag.github.io/wfp#thewarriors) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TheWarriors.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Camera** - wider screens show more at the sides; narrower screens show more above and below
- **HUD** - the name and health panel, the radar, tutorial and objective messages and the menu prompts sit at the screen edges, without being stretched. On narrow screens the top and bottom rows also move to the edges
- **Menus** - menus and the pause screen keep their proportions
- **Movies** - shown whole at their own proportions, with black bars at the sides on wide screens and above and below on narrow ones
- **Cutscenes** - keep the bars and the framing of the game and show more at the sides on wide screens

---

## New Options

The game has no menu for plugins: change the settings in FusionFixHub, on fusionfix.io or in the `.cfg` file. They apply the next time the emulated game starts.

- **Dual analog controls** - the right stick turns the camera, the left stick moves; the camera inversion of the game still works. Without a right-stick binding in PPSSPP, the right stick of the controller is read directly
- **Skip intro** - skips the startup logos and the opening movie
- **Faster loading** - lets PPSSPP run faster than normal during loading screens
- **Frame rate** - 30 FPS or an experimental 60 FPS mode
- **FOV factor** - 0.5 to 2.0, scales the gameplay camera; 1.0 keeps the view of the game
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; a ratio from 4:3 to 32:9 keeps the HUD in a centred area. An area narrower than the original layout keeps that layout
- **Force aspect ratio** (file and editor only) - Auto follows the display of PPSSPP; `W:H` or a decimal from 1:1 to 4:1 overrides it
- **Text Language** - language of the patch notice; Auto follows the language of the PSP system

**Vanilla** turns off intro skipping, dual analog controls and faster loading. **Recommended** and **Enhanced** turn them on. Frame rate, FOV, HUD and aspect ratio stay as you set them.

The texts are in English, French, German, Italian and Spanish.

---

## Options compared

<div align="center">

| HUD Aspect Ratio Constraint: 21:9 | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thewarriors/hud-219.webp" alt="The HUD at the edges of a 21:9 picture"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thewarriors/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

---

## Settings in PPSSPP

- For **Auto**, turn on **Stretch** in the display layout settings of PPSSPP, so the picture fills the window or screen and the fix can follow its shape
- Controller bindings, rendering resolution, anti-aliasing, window size and frame skipping are set in PPSSPP

---

## Known limits

- The button prompts of the PSP stay
- There is no cutscene border setting. The movies fill the whole PSP picture, so there is no movie zoom setting either
- After resizing the window or switching to full screen, some HUD elements move to their new place at the next loading screen

---

## Installation

1. Extract the fix archive beside PPSSPP's `memstick` folder, preserving its folders.
2. Enable plugins in PPSSPP and keep the supplied `plugin.ini` beside the plugin.
3. Launch the game once to create `memstick/PSP/PLUGINS/TheWarriors.PPSSPP.FusionFix/TheWarriors.PPSSPP.FusionFix.cfg`.
4. Change settings in FusionFixHub, the website settings editor or the `.cfg` file, then restart the emulated game.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

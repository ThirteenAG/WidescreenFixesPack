<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sce/main.webp" width="760" alt="Splinter Cell: Essentials at 16:9">

**Splinter Cell: Essentials Fusion Fix (PPSSPP)** adds a widescreen camera and HUD, menus and movies in their own proportions, right-stick controls, Xbox or Nintendo button icons, analog movement speed, optional 60 FPS and faster loading.

[Website](https://thirteenag.github.io/wfp#sce) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCellEssentials.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Camera and FOV** - Wider screens keep the vertical field of view and show more at the sides; narrower screens keep the full width and show more above and below. Hacking, keypad, lock-picking, computer and optic cable close-ups keep the framing their overlays were made for, in the middle of the screen.
- **HUD** - Sits at the screen edges without being stretched: the light and sound meters, life bar, weapon, ammunition, quick inventory and message icon on the right, the objective box on the left and Lambert's transmissions at the top left.
- **Menus and screens** - Menus, the pause menu, the OPSAT, the mission failed screen, loading screens, mission briefings and the camera gadget view keep their proportions in the middle of the screen. Full-width menu bands span the screen, and screen fades cover it.
- **Window changes** - The view and the HUD follow window resizing and switching to full screen at once.
- **Movies** - The startup and story movies are shown complete at their own proportions, with black bars at the sides on wide screens and above and below on narrow ones.

---

## New Options

The game has no menu for plugins: change the settings in FusionFixHub, on fusionfix.io or in the `.cfg` file.

- **FOV factor** - 0.5 to 2.0, scales the gameplay view; 1.0 keeps that of the game
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; a ratio from 4:3 to 32:9 keeps the HUD in a centred area. An area narrower than the original layout keeps that layout
- **HUD scale** - 0.5 to 1.5
- **Force aspect ratio** (file and editor only) - Auto follows the display of PPSSPP; `W:H` or a decimal from 1:1 to 4:1 overrides it

These need a restart of the emulated game:

- **Frame rate** - 30 or 60 FPS (`MAIN.FPSLimit` in the cfg)
- **Faster loading** - lets PPSSPP run faster than normal during loading screens
- **Skip intro** - skips the first startup movie; the second one is needed by the game
- **Analog movement speed** - the left stick sets the walking and running speed
- **Stick deadzone** - 0 to 0.95, how far a stick moves before it responds
- **Button icons** - menu hints, the interaction list and HUD prompts show Xbox or Nintendo letters on the face buttons, drawn in the style of the game. PlayStation keeps the PSP symbols, Auto uses the Xbox letters

**Vanilla** turns off intro skipping, analog movement speed, faster loading and 60 FPS and keeps the PSP button symbols. **Recommended** (default) and **Enhanced** turn them on and use Auto button icons. Deadzone, FOV, HUD and aspect ratio stay as you set them.

The setting texts are in English, French, German, Italian and Spanish.

---

## Options compared

<div align="center">

| Button icons: Xbox | Button icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sce/icons-xbox.webp" alt="Button icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sce/icons-playstation.webp" alt="Button icons: PlayStation"> |

</div>

---

## Settings in PPSSPP

- For **Auto**, turn on **Stretch** in the display layout settings of PPSSPP, so the picture fills the window or screen and the fix can follow its shape
- Map the **right stick** in the controls of PPSSPP; it turns the camera
- Rendering resolution, anti-aliasing, window size and frame skipping are also set in PPSSPP

---

## Known limits

- The story is told in movies, so there are no cutscene border settings. The movies fill the whole PSP picture, so there is no movie zoom setting either
- Button icons change the face buttons only; the shoulder buttons, Start and Select keep their PSP labels
- The save and load screens of PPSSPP are drawn by the emulator and fill the window

---

## Supported versions

- **USA** - ULUS10070, tested.
- **Europe** - ULES00281, supported, not tested.

Other releases are not supported: PPSSPP does not load the plugin for them.

---

## Installation

1. Extract the fix archive beside PPSSPP's `memstick` folder, preserving its folders.
2. Enable plugins in PPSSPP and keep the supplied `plugin.ini` beside the plugin.
3. Launch the game once to create `memstick/PSP/PLUGINS/SplinterCellEssentials.PPSSPP.FusionFix/SplinterCellEssentials.PPSSPP.FusionFix.cfg`.
4. Change settings in FusionFixHub, the website settings editor or the `.cfg` file.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/ppsspp)** - raindrops on the camera in Splinter Cell: Essentials. One plugin for several games in PPSSPP.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/ppsspp)

</div>

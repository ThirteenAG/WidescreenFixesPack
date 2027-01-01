<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtavcps2/boatMove.webp" width="760" alt="A speedboat approaches a checkpoint with the city skyline across the water.">

**Grand Theft Auto Vice City Fusion Fix** widens the PS2 view in PCSX2F and adds a freely rotating camera, keyboard and mouse controls, and an in-game settings menu.

[Website](https://thirteenag.github.io/wfp#gtavcps2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/tree/master/source/GTAVC.PCSX2F.FusionFix)

</div>

---

## Fixes

- **Widescreen** - The view expands horizontally while the radar stays round and the HUD keeps its proportions.
- **Cutscenes** - The side bars cover the edges on ultrawide screens. Startup movies keep their 4:3 proportions.
- **Weapon sights** - The four parts of the rifle sight meet at the centre of the screen.

## New Options

- **Force aspect ratio** - Leave this on Auto to follow PCSX2F. Select Stretch in the emulator to follow the window as it changes size.
- **Field of view** - Adjust the gameplay view from 0.5 to 2.0. The default of 1.0 preserves the original vertical view.
- **HUD size and HUD Aspect Ratio Constraint** - Change the size of the HUD and limit how far it extends toward the edges. The menu calls the second setting HUD Constraint.
- **Cutscene borders** - Choose horizontal bars, side bars, both or neither. The configuration editor can animate the transition. Subtitle size changes dialogue independently of the HUD.
- **HUD and radar dimensions** - The editor lets you adjust width and height independently. Keep the radar at 90 by 84 game units for a round dial at the default proportions.
- **Fast loading** - Temporarily lift the emulator speed limit during startup, island changes and scripted scene loads. Fades and loading screens still appear.
- **Fullscreen menu background** - Extend the pattern into the side margins. Menu aspect ratio constraint limits the pattern width while the map and text keep their proportions.
- **Smooth radar rim** - Draw a circular border and shadow at the current resolution.
- **Gameplay FPS limit** - The default is 30 FPS. The optional 60 FPS limit needs a fast PC, and frame rates can drop in traffic.
- **Camera shake** - Enable shake in chase view and adjust its strength and speed threshold in the configuration editor. The default threshold is 117 km/h.
- **Text outline** - Choose a thin or thick outline in the configuration editor. Off keeps the original drop shadows.
- **Nearby car light squares** - Enable this in the configuration editor to restore the translucent squares around nearby car lights.
- **Transparent pause menu** - Show the game behind pause options. The map keeps its original background.
- **Menu FPS limit** - Auto follows the gameplay limit. The editor also offers 30 and 60 FPS for menus.
- **Free camera** - Enable this in the editor to rotate the view with the right stick while using classic controls.
- **Disable motion trails** - Removes the trails behind moving objects and keeps the game's color tint.
- **Skip intro** - Takes effect at the next startup.
- **Speed-based field of view** - Enable this in the editor to widen the chase camera above 72 km/h. The default keeps the original camera angle.
- **Lock radio station** - Carry your station to the next ordinary vehicle. Police and special vehicles use their own stations.

<img align="right" width="360" src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtavcps2/finfoot.webp" alt="The keyboard hint shows F to enter the Admiral.">

- **PC controls** - Use WASD to move, F to enter or exit a vehicle, Shift to sprint and Space to jump or use the handbrake. Scroll to change weapons or radio stations.
- **Key bindings** - Enable PC controls and open **Plugins → Key bindings**, then choose a group. Select a slot with left or right, press Enter or Cross, release it and press a new key or mouse button. Delete clears the slot and Escape cancels.

<br clear="both">

## Camera

<img align="left" width="360" src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtavcps2/orbit.webp" alt="The camera turns around a stationary speedboat at the first checkpoint.">

Turn with the right stick under Modern controls or with the mouse under PC controls. On foot the view keeps its heading. In a vehicle it returns behind you after a short delay. Hold vehicle camera extends the delay to two seconds. Turn both control options off to use the original camera.

<br clear="both">

## Before / After

| Original at 16:9 | Fusion Fix at 16:9 |
|---|---|
| ![Washington Beach at 21:20 with the original stretched radar](https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtavcps2/before.webp) | ![Washington Beach at 21:20 with a wider view and round radar](https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtavcps2/after.webp) |
| The stretched view widens the radar and the Admiral. | The radar stays round and the view includes both sides of the alley. |

## Installation

Tested on the US PS2 disc SLUS-20552, version 3.00.

1. Place GTAVC.PCSX2F.FusionFix.elf in the PLUGINS folder beside the PCSX2F executable.
2. Start Vice City, pause and open **Display → Plugins**. Choose a preset or open Graphics, Controls, Advanced or Key bindings. Use Left and Right to change values and Triangle to return to the selected category.
3. Choose Vanilla for the original controls and trails, Recommended for modern controls or Enhanced for the 60 FPS limit and longer camera delay. Changes are saved in PLUGINS/GTAVC.PCSX2F.FusionFix.cfg. Restore defaults also resets key bindings.
4. The Plugins menu follows the game language. To override it, set MAIN.TextLanguage to en, fr, de, it or es in the configuration editor.

With Modern controls and controller setup 1, use these buttons.

| Button | On foot | In a vehicle |
|---|---|---|
| R2 | Fire | Accelerate |
| L2 | Target | Brake or reverse |
| Right stick | Turn camera | Turn camera |

## Support the project


This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

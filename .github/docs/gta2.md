<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/main.webp" width="760" alt="Grand Theft Auto 2 at 16:9">

**Grand Theft Auto 2 Fusion Fix** corrects resolution handling, widescreen and HUD scaling, adds a smooth and rotating camera, modern controls, settings inside the game and a quicksave key.

[Website](https://thirteenag.github.io/wfp#gta2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTA2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **In-game options** - Options in the main menu opens a page inside the game instead of the external GTA2 Manager, with every setting of this fix and of the GTA2 Manager. Most changes apply at once, including the resolution and volumes.
- **Resolution** - Set the output resolution on fusionfix.io, in FusionFixHub or on the in-game Display page, which lists every display mode, not only 4:3 ones.
- **Field of view** - Widescreen keeps the original vertical view and extends it sideways; the map is drawn out to the screen edges. **Field of view** (0.5 to 2.0) shows more of the world around the player, or less; 1.0 is the original view. Pedestrians appear as densely as in the original 4:3 view at any width, field of view or camera rotation, so streets and Kill Frenzies aren't emptier on a wider screen.
- **HUD** - Correct HUD scaling for widescreen. **HUD Aspect Ratio Constraint** keeps the HUD in a centred box of an aspect ratio such as 16:9, its elements at the box's sides; 4:3 keeps the original layout in the middle, Auto uses the whole screen.
- **Window mode** - Fullscreen (the default), Windowed at the selected resolution or Borderless at the resolution of the monitor; changes apply at once, and Alt+Enter switches between Windowed and Borderless. Windows scaling doesn't blur or crop the picture. **Pause on Focus Loss** (off by default) pauses when another window is active, **Confine cursor** keeps the mouse inside the window.
- **Startup** - Missing renderer and control settings are filled in automatically.
- **Frontend colours** - Menu artwork keeps its expected colours.
- **Movies** - The intro movie keeps its 4:3 shape, centred with black bars at the sides, also in windowed mode: never cut off or stretched. **Skip intro** skips it.
- **Target arrows** - Arrows next to a nearby target stay at the right distance when the camera is higher than default.
- **Exit** - With **Skip credits**, quitting skips the credits, both from the Quit item and with Escape.
- **Updates** - **Check for updates** (off by default) asks fusionfix.io once per start whether a newer version is out and tells you on the main menu; with FusionFixHub in the game's folder, the hub opens on the update when you close the game. Off makes no network request.

---

## Camera

- **Rotating camera** - Like Chinatown Wars, the view turns so the player's vehicle faces the top of the screen. On foot the view keeps its last orientation by default. Movement controls follow the turned view, and the HUD stays upright. **Rotation smoothing** sets how quickly the view catches up; C toggles the rotation (the key can be changed).
- **Smooth follow** - Like GTA3's top-down camera, the view stays on the player while the game's look-ahead and speed-dependent height are smoothed in real time.

---

## Options

<table>
<tr>
<td width="58%" valign="middle">

- **Quicksave** - Save with a configurable hotkey, or Back + Start on a controller.
- **Manual zoom** - Use the configured plus/minus keys, or Back + D-pad up/down on a controller.
- **Recovery** - R, or Back + Y on a controller, returns a stuck player to ground level at the current position.
- **Frontend background** - Shows the complete artwork with side bars by default, or fills the screen by cropping the art.

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/background-whole.webp" width="360" alt="The main menu with the whole artwork">

Frontend background: whole artwork

</td>
</tr>
</table>

---

## Controls

Modern controls are on by default for single-player. The keys can be changed in Controls, on fusionfix.io or in FusionFixHub.

| Action | Keyboard/mouse | Controller |
|---|---|---|
| Move, steer | WASD | Left stick or D-pad |
| Aim while standing | Mouse | Right stick |
| Fire | Left mouse button | X, or RT on foot |
| Enter, exit | F | Y |
| Jump, brake | Space | A |
| Special action | Shift | B |
| Look around |  | Hold left stick click, move the stick |
| Previous, next weapon | Q, E | LB, RB |
| Accelerate, reverse | W, S | RT, LT |
| Pause | P | Start |
| Replay the message |  | Right stick click |
| Quit question |  | Back |

<details>
<summary>More buttons</summary>

| Action | Controller |
|---|---|
| Quicksave | Back + Start |
| Zoom | Back + D-pad up, down |
| Recover a stuck player | Back + Y |
| Rotating camera | Back + right stick click |
| Name entry | A accepts, X deletes a letter, B goes back; letters come from the keyboard |

</details>

- **Prompts** - name the keys or the buttons of the device used last. **Gamepad buttons** picks Xbox (Auto), PlayStation or Nintendo names
- **Vibration** - when you are hurt and when your vehicle takes damage. On by default
- **Stick Throttle** - accelerates and brakes with the stick or D-pad instead of the triggers. Off by default
- Turn off **Modern controls** or **Gamepad** to use the original controls. Multiplayer, recording and replay always use them

While playing, pause with **P** or **Start** and press **Enter** or **A** on **Advanced Options** for the settings.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the street at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Frontend background: whole artwork | Frontend background: fills the screen |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/background-whole.webp" alt="Frontend background: whole artwork"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta2/background-fill.webp" alt="Frontend background: fills the screen"> |

</div>

---

## Known limits

- The font of the game has a limited alphabet; other characters show as a question mark.
- Button names instead of button pictures (the game's sprite fonts have no symbols for them).
- The game runs its simulation and drawing in 30 Hz steps with the frame limiter (Graphics page); without it the whole game runs faster. The fix keeps this, so the frame rate stays at 30.
- Presets don't change the resolution or the keys.

---

## Supported version

`gta2.exe` version 9.6. Other versions start without the fix.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, keeping its folders.
3. Launch the game. Change the settings in its menu, on fusionfix.io or in FusionFixHub. The fix creates `scripts/GTA2.FusionFix.cfg` on its first start.

Changes from FusionFixHub or a preset apply at once where the options of the game do, the others after a restart. The texts follow the language of the game; choose another one in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

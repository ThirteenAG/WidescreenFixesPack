<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/main.webp" width="760" alt="Grand Theft Auto at 16:9">

**Grand Theft Auto Fusion Fix** brings any resolution, widescreen, window modes, a smooth and rotating camera, modern controls and settings inside the game.

[Website](https://thirteenag.github.io/wfp#gta1) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTA1.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Taskbar** - The taskbar stays behind the game when its window covers the monitor.
- **In-game options** - The Options screen has a new Plugins item with every setting of this fix and the language and keyboard controls of the original setup program. Most changes apply at once, including the resolution. During gameplay, Esc or Back on a controller opens a pause menu with Resume, Plugins and Quit Game.
- **Resolution** - Set the width and height, or leave either at 0 to follow the desktop, also with Windows display scaling above 100%. The in-game resolution list (F11) offers modern modes. Resolutions up to 7680×4320 are supported.
- **HUD** - Text, portraits, weapon icons and messages scale independently of the world. The HUD keeps a small inset from the screen edges, and **HUD Aspect Ratio Constraint** keeps the HUD in a centred box of an aspect ratio such as 16:9 (Auto: the whole screen); world arrows and floating labels keep their camera projection.
- **Frontend** - The original 640×480 menus are centered and scaled without stretching.
- **Window mode** - The game starts on current Windows instead of stopping with "Cannot find the default display mode". Fullscreen (the default) uses the resolution of the game, Windowed shows it in a framed window, Borderless covers the monitor with the picture scaled to fit. Alt+Enter switches between Windowed and Borderless. Windows scaling doesn't blur or crop the picture. **Confine cursor** keeps the mouse inside the window while the game is active.
- **Pause on Focus Loss** - pauses gameplay when the game window loses focus.
- **Frame pacing** - The simulation keeps its original speed with a precise timer.
- **Updates** - **Check for updates** (off by default) asks fusionfix.io once per start whether a newer version is out and tells you in the menus; with FusionFixHub in the game's folder, the hub opens on the update when you close the game. Off makes no network request.
- **Startup** - Missing language and control settings are supplied automatically. A configuration program is not needed.

---

## Camera

<table>
<tr>
<td width="58%" valign="middle">

- **Overhead camera** - Like GTA3's top-down camera, the view stays on the player while the game's look-ahead and height changes are smoothed in real time. **Field of view** widens the view (1.0, the original, by default); the extra zoom fades out as the game raises the camera with vehicle speed. On wider screens, pedestrians and traffic appear and disappear outside the picture instead of popping up at its sides, and pedestrians are as dense as in the original 4:3 view.
- **Rotating camera** - Like Chinatown Wars, the view turns so the player's vehicle faces the top of the screen, with arrows and labels turning with the world and the HUD staying upright. On foot the view keeps its last orientation by default. Movement controls follow the turned view. **Rotation smoothing** sets how quickly the view catches up; C or the right stick button (R3) toggles the rotation (the key can be changed; F6 is the game's own pause key).

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/rotate-on.webp" width="360" alt="The rotated view on foot">

The view turned with the player

</td>
</tr>
</table>

---

## Controls

Modern controls are on by default and can be turned off in Controls. The keys can be changed there, on fusionfix.io or in FusionFixHub.

| Action | Keyboard/mouse | XInput controller |
|---|---|---|
| Move on foot / steer in vehicles | WASD | Left stick or D-pad |
| Aim while stationary | Hold a mouse button | Right stick |
| Fire | Left mouse button | X, or right trigger on foot |
| Enter/exit vehicle | F | Y |
| Jump/brake | Space | A |
| Special action | Shift | B |
| Previous/next weapon | Q / E | LB / RB |
| Accelerate/reverse | W / S | RT / LT |
| Pause | P | Start |

- **Prompts** - name the keys or the buttons of the device used last. **Gamepad buttons** picks Xbox (Auto), PlayStation or Nintendo names
- **Vibration** - when you lose a life or armour and when your car takes damage. On by default, for the Rockstar Classics and Steam executables
- **Stick Throttle** - accelerates and reverses with the stick or D-pad instead of the triggers. Off by default
- In the quit question, A confirms and B or Back cancels
- Modern controls work in single-player, outside recording and replay

---

## Options compared

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Rotating camera on foot: Off | Rotating camera on foot: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/rotate-off.webp" alt="Rotating camera on foot: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/rotate-on.webp" alt="Rotating camera on foot: On"> |

</div>

<div align="center">

| Gamepad buttons: Xbox | Gamepad buttons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/icons-xbox.webp" alt="Gamepad buttons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta1/icons-playstation.webp" alt="Gamepad buttons: PlayStation"> |

</div>

---

## Known limits

- Button names instead of button pictures (the game's fonts have no symbols for them).
- The font of the game has a limited alphabet; other characters show as a question mark.
- The F11 list of the game holds a limited number of modes; the Display page lists all.
- No skip intro option: the game starts at its menu without logos or an intro video (the Rockstar Classics and London executables have the intro video switched off).
- No frame rate limit option: the game draws one frame per step of its simulation, which runs at its original 23.3 steps per second (three ticks of its 70 Hz timer); more frames would only repeat the same picture.
- London's chapter-select high-score panel still overlaps its header artwork.

---

## Supported versions

- Rockstar Classics GTA1 and London 1969/1961 (WINO)
- The original GTA1 retail executable
- The original London 1969 and 1961 retail executables (unprotected or no-CD)

Executables wrapped by copy protection (SafeDisc and similar) are not supported. Any other executable starts without the fix.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game's installation folder, keeping its folders. The included files belong under `WINO`.
3. Launch the game. Change the settings in its menu, on fusionfix.io or in FusionFixHub. The fix creates `WINO/scripts/GTA1.FusionFix.cfg` on its first start.

Changes from FusionFixHub or a preset apply while the game runs, except the resolution and the original setup values, which apply after a restart. Presets don't change the resolution or the keys. The texts follow the language of the game; choose another one in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

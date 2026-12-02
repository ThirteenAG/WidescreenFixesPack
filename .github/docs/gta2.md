<div align="center">

<img src="https://thirteenag.github.io/screens/gta2/main2.jpg" width="760" alt="Grand Theft Auto 2 Fusion Fix">

**Grand Theft Auto 2 Fusion Fix** corrects resolution handling and HUD scaling, adjusts the camera view, and adds a configurable quicksave hotkey.

[Website](https://thirteenag.github.io/wfp#gta2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTA2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **In-game options** — The main menu's Options item opens an in-game page instead of the external GTA2 Manager. It holds every setting of this fix and those of the GTA2 Manager: display, graphics, sound, camera, modern and classic controls, language and game settings. Changes are saved at once and most apply immediately, including the resolution and volumes.
- **Resolution** — Set the output resolution on fusionfix.io, in FusionFixHub or on the in-game Display page, which lists every display mode, not only 4:3 ones.
- **Field of view** — Widescreen keeps the original vertical view and extends it sideways; the map is drawn out to the screen edges. **Field of view** (0.5 to 2.0) shows more of the world around the player, or less; 1.0 is the original view. Pedestrians appear as densely as in the original 4:3 view at any width, field of view or camera rotation, so streets and Kill Frenzies aren't emptier on a wider screen.
- **HUD** — Correct HUD scaling for widescreen. **HUD aspect ratio** keeps the HUD in a centred box of an aspect ratio such as 16:9, its elements at the box's sides; 4:3 keeps the original layout in the middle, Auto uses the whole screen.
- **Window mode** — Fullscreen (the default) is the game's exclusive mode. Windowed uses the selected resolution in a centred framed window; Borderless uses the monitor's resolution and covers it without a frame. Mode changes apply at once through the game's video reset. Alt+Enter switches between Windowed and Borderless. At the desktop's size, a windowed frame lies outside the screen. Window modes have square corners on Windows 11 and keep running on focus loss unless **Pause on Focus Loss** is on (off by default), which pauses gameplay when the window loses focus. **Confine cursor** keeps the mouse inside the active window. DPI awareness keeps Windows scaling from blurring or cropping the picture.
- **Startup** — Missing renderer and control settings are filled in from the installed values or the defaults. Options are saved to the fix's settings file; the fix doesn't write the registry.
- **Frontend colours** — Menu artwork keeps its expected colours.
- **Movies** — The intro movie keeps its 4:3 shape, centred with black bars at the sides, also in windowed mode: never cut off or stretched. **Skip intro** skips it.
- **Target arrows** — Arrows next to a nearby target stay at the right distance when the camera is higher than default.
- **Exit** — With **Skip credits**, quitting skips the credits, both from the Quit item and with Escape.
- **Updates** — **Check for updates** (off by default) asks fusionfix.io once per start whether a newer version is out and tells you on the main menu; with FusionFixHub in the game's folder, the hub opens on the update when you close the game. Off makes no network request.
- **Supported executable** — gta2.exe version 9.6; other versions start without the fix.

## Camera

- **Rotating camera** — Like Chinatown Wars, the view turns so the player's vehicle faces the top of the screen. On foot the view keeps its last orientation by default. Movement controls follow the turned view, and the HUD stays upright. **Rotation smoothing** sets how quickly the view catches up; C toggles the rotation (the key can be changed).
- **Smooth follow** — Like GTA3's top-down camera, the view stays on the player while the game's look-ahead and speed-dependent height are smoothed in real time.

## Options

- **Quicksave** — Save with a configurable hotkey, or Back + Start on a controller.
- **Manual zoom** — Use the configured plus/minus keys, or Back + D-pad up/down on a controller.
- **Recovery** — R, or Back + Y on a controller, returns a stuck player to ground level at the current position.
- **Frontend background** — Shows the complete artwork with side bars by default, or fills the screen by cropping the art.

## Controls

Modern single-player input is enabled by default: WASD movement, mouse aim while stationary, left mouse fire, F enter/exit, Space jump/brake, Shift special action, Q/E weapons and P pause. These gameplay keys can be changed in Controls, on fusionfix.io or in FusionFixHub.

XInput maps movement to the left stick/D-pad, stationary aim to the right stick, fire to X (or RT on foot), enter/exit to Y, jump/brake to A, special action to B, the look-around key (Special 2: held, the stick moves the view) to the left-stick click, weapons to LB/RB, vehicle acceleration/reverse to RT/LT, pause to Start and message replay to right-stick click. Back (pressed and released alone) opens the native quit prompt, A confirms and B/Back cancels. Held, Back is the modifier for the fix's extras: Back + Start quicksaves, Back + D-pad up/down zooms, Back + Y recovers a stuck player and Back + right-stick click toggles the rotating camera. Gameplay actions are suppressed in that prompt. Menus support controller navigation and WASD. In the name entry, A accepts the name, X deletes a letter and B goes back; letters still come from the keyboard.

**Prompts follow the last device:** while the pad is used, the game's key hints (the frontend's footer, the quit question, the pause screen's Plugins hint) name the pad's buttons instead of ENTER, ESC, DEL and BACKSPACE; they switch back as soon as a key is pressed or the mouse moves. **Gamepad buttons** picks the names: Auto uses Xbox names; choose PlayStation or Nintendo manually. The game's fonts have no button symbols, so the buttons are written as words (A, B, CROSS, CIRCLE...).

**Vibration** (on by default): the pad vibrates when you are hurt and when your vehicle takes damage; it stops while paused, in menus and when the game loses focus.

Vehicle stick/D-pad up and down do not accelerate or brake by default. Enable **Stick Throttle** in Controls to use them instead of RT/LT. Keyboard W/S is available in either mode. Score pop-ups follow the rotated world while keeping their digits facing the screen.

Turn off **Modern controls** and/or **Gamepad** to use the native controls. Modern gameplay input is excluded from multiplayer and recording/replay.

## Settings and hub

The settings also include the GTA2 Manager's options. Game-language choices are limited to installed text files. Changes from FusionFixHub or a preset apply at once where the in-game options apply them at once, the others after a restart.

Advanced Options keeps the original setup pages and adds one **Plugins** entry. Every row shows its help text in the footer. Plugins lists this fix first, followed by other plugins with settings. Each plugin has its own preset, remaining settings and **Restore Defaults**, applied with confirmation. Settings already on a setup page stay there. A long list scrolls a row at a time; Page Up/Page Down and the shoulder buttons move further, Home/End go to its ends, and Esc returns to the row you came from. Long help continues in the footer on timed pages; a notice identifies changes that need a restart. Choose the menu language in FusionFixHub; Automatic follows the game.

Pause with **P/Start**, then press **Enter/A** on **Advanced Options**. Arrows, D-pad or stick navigate; Left/Right change a value and Enter/A confirms. Back/Escape returns to the pause screen; P/Start resumes the game. Setup options that require the main menu are disabled while paused.

## Known limits

- Unsupported font characters use a visible question mark; the native alphabet does not cover arbitrary Unicode.
- Button names instead of button pictures (the game's sprite fonts have no symbols for them).
- The game runs its simulation and drawing in 30 Hz steps with the frame limiter (Graphics page); without it the whole game runs faster. The fix keeps this, so the frame rate stays at 30.
- Resolution and bindings stay outside built-in presets. The Display picker includes reported ultrawide modes.

## Notes

The fix targets GTA2 9.6.

The default window mode is the original exclusive fullscreen mode.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/GTA2.FusionFix.cfg`.
4. Configure the fix on fusionfix.io, in FusionFixHub or in the game's menu. Hub changes apply at once where the in-game options apply them at once, the others after a restart.



<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="http://thirteenag.github.io/screens/truecrimenyc/main2.jpg" width="760" alt="True Crime: New York City Fusion Fix">

**True Crime: New York City Fusion Fix** makes the PC version work at any resolution and aspect ratio: a wider view instead of a cut-off one, the HUD at the screen's sides, menus and movies at their own shape, cinematic borders that keep the original framing, window modes, a mouse camera, gamepad support and 60 FPS with the correct game speed. A separate fix for the PlayStation 2 version is described below.

[Website](http://thirteenag.github.io/wfp#truecrimenyc) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TrueCrimeNewYorkCity.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Any resolution** — The game's startup settings dialog (shown on the first start, or with Ctrl held) lists every display mode. In a window any size works.
- **Field of view** — The view widens with the screen (Hor+) instead of being cut off at the top and bottom.
- **HUD** — The health silhouette, badge meter, weapon and money stay at the right side of the screen, the radar, crime alerts, button prompts and phone at the left side, the street sign and objectives in the middle; nothing is stretched. Other HUD parts, such as mission timers and meters, also go to the side of the screen they had on a 4:3 screen.
- **Menus, map and loading screens** — Kept at their 4:3 shape in the middle of the screen, with the map markers in place.
- **Cutscene and title scene borders** — The cinematic borders are sized for the screen's height instead of a fixed size, and keep the original picture at any aspect ratio.
- **Movies** — The startup movies are shown whole at their own shape, never stretched or cut off.
- **Window and focus** — Correct window size at any Windows display scaling, square window corners, no stretched picture from the window frame. Switching to another window pauses the game (or keeps it running, see below) without minimizing it.
- **Gamepad** — Xbox and other XInput controllers work through the included Xidi, in the game and in the menus (A select, B back, Start exit). Each trigger is a button of its own: LT locks on and RT fires, also both at once; one pull fires one shot with single-shot weapons, holding fires the weapon's own automatic fire, and a trigger at rest never fires. Every press counts, also while the sticks move. While the controller is in use, the title prompt, the menu legends, prompts and lessons name its buttons, sticks and d-pad ('A' accept, 'LT': Auto-Target, 'Right stick': Aim, ...) instead of keys; keyboard or mouse input brings the key names back. **Controller buttons** picks Xbox, PlayStation or Nintendo names (Auto uses Xbox names). While the controller is in use, the on-foot and driving pages of Controller Info in Options list its buttons for the layout in use instead of the keyboard and mouse picture. On the quit question, A quits and B stays.
- **Tree foliage** — The leaves of the trees and bushes in Central Park and other parks are drawn again, lit by the time of day like on the PlayStation 2; the PC version showed bare trees.
- **See-through leaves** — Potted bushes, flags, signs and other cut-out textures get soft, see-through edges like on the PlayStation 2 instead of dark outlines.
- **Lit windows** — At night, lit windows and doors glow in the buildings again like on the Xbox and the PlayStation 2; they stayed dark in the PC version.
- **Shadows** — At 60 FPS, character shadows fade as slowly as at 30 when the light changes direction.
- **Traffic** — Cars no longer appear at the roadside or far ahead only to vanish a moment later. Traffic stays at the sides of a wide picture instead of disappearing there, and cars and pedestrians fade in and out rather than popping.
- **Install path** — The game loads the Data folder next to the executable. The fix uses a short Windows path if the full folder name exceeds the game's path limit or uses characters the game cannot read. If neither path fits, the fix shows an error at startup.

## Options

- **HUD Aspect Ratio** — Auto spreads the HUD across the whole screen. A ratio such as 16:9 or 21:9 keeps it in a centered box of that shape; elements keep their place relative to the box.
- **Field of View** — 0.5 to 2.0 times the corrected view for walking and driving. Aiming, cutscenes, scripted views, loading and pause keep their own framing.
- **Cutscene Borders** — Both (default) keeps the original cinematic picture with borders above and below or at the sides. Letterbox keeps only the original borders above and below and shows more at the sides. Pillarbox limits the picture to the 4:3 frame without the borders above and below. Off fills the screen. **Animated Cutscene Borders** lets them slide in and out like the original.
- **Video Aspect Ratio** — Fill shows the startup movies as large as the screen allows at their own shape; Original shows them in the 4:3 frame the game used.
- **Window Mode** — Fullscreen, a window at the resolution chosen in the game's settings dialog, or borderless at the monitor's resolution. The window size is fixed while the game runs. Needs a restart.
- **Pause When Unfocused** — Pauses the game while another window is active; off keeps it running.
- **Confine Cursor** — Keeps the cursor inside the game window while it is active.
- **Skip Intro** — Skips the logo movies and the legal notice at startup.
- **Frame Rate** — 30 (original) or 60 FPS with the correct game speed; scenes that need it still run at 30. It can be changed while playing.
- **Language** — The game's language (English US/UK, French, German, Spanish, Italian, Russian) when its files are installed.
- **Modern Controls** — The controller layout (restart after changing it). Off is the console layout: A light attack or accelerate, X heavy attack or brake, B grapple or handbrake, Y jump or look behind, LB use or car door, RB reload or block, LT lock on, RT fire, Back badge or siren, left stick click crouch, right stick click precision aim, d-pad combat mode and weapons. On is a modern layout. On foot: A jump, X light attack, B heavy attack, Y use and enter cars, LB grapple, RB reload or block, LT lock on, RT fire. Driving: RT accelerate, LT brake or reverse, RB handbrake, A fire, LB lock on, Y get out, X reload, B precision aim, right stick click look behind; the left stick only steers. Prompts name the buttons of the layout in use.
- **Mouse camera** — The mouse turns the camera on foot and in vehicles and moves the map cursor, with its own speed and vertical inversion on top of the game's settings; both apply while playing. It uses the mouse's own movement, without Windows pointer speed or acceleration, and is read every drawn frame, so fast and slow moves of the same distance turn the camera equally and high polling rate mice stay smooth. After 5 seconds without mouse movement the game's camera takes over again; Look Behind always shows the game's view behind and then returns to the game's camera.
- **High Resolution Shadows**, **Distance Blur** (out-of-focus backgrounds in cutscenes and in the distance, like the PlayStation 2 version), **Bloom**, **Anti-Aliasing** (SMAA) and **Console Gamma** (darker shadows and richer colors, like the Xbox version).
- **Check for Updates** — Once per start, asks fusionfix.io whether a newer version of the fix is out; with FusionFixHub installed, it opens on the update when you close the game.

Presets: Recommended is the default. Vanilla keeps the original look (original cutscene borders, intro movies, 30 FPS, no added effects, the console controller layout) with all fixes applied; Recommended and Enhanced use Modern Controls; Enhanced adds console gamma.

Change the settings in FusionFixHub, on fusionfix.io or in `scripts/TrueCrimeNewYorkCity.FusionFix.cfg`. The game's own options are fixed menu pages, so the fix adds no page there.

## Known limits

- The window can't be resized while the game runs; choose its size in the game's settings dialog.

## Installation

Compatible versions: version 1.0, both the DVD's `True Crime® New York City.exe` (20 MB) and the 5.5 MB `True Crime New York City.exe`.

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game. The fix creates `scripts/TrueCrimeNewYorkCity.FusionFix.cfg` on its first start.

The included ASI loader (`d3d8.dll` with `d3d8.ini`) also provides the Direct3D 8 to 9 conversion used by the effects; keep both beside the game executable. `dinput8.dll`, `Xidi.32.dll` and `Xidi.ini` are the gamepad support.

Credits:

- [@Parallellines0451](https://github.com/Parallellines0451) (for Xbox 360 gamma)
- [@Tervel1337](https://github.com/Tervel1337) (for bloom and depth of field)
- [@ICantReadYourMind](https://github.com/ICantReadYourMind) (for PostFX module)

## **PCSX2F: True Crime New York City Fusion Fix**

Compatible versions:

- **SLUS-21106** (crc: **42A9C4EC**).
- **SLES-53616** (crc: **7A9D67B8**).
- **SLES-53617** (crc: **77B4F13C**).
- **SLES-53618** (crc: **B1AC3BEB**).

Installation:

- Download and extract [PCSX2F](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest) (PCSX2 Fork With Plugins; the fix does not work in regular PCSX2).
- Download and extract plugin archive to the root directory, where exe is located, keeping its `PLUGINS` folder.
- Change the aspect ratio or window size of the emulator.
- Launch the game.
- If the game reports "Jump to unaligned address" after the logo video, try a BIOS from the disc's region.

### Fixes

- **Aspect ratio** — follows the emulator's aspect ratio or window size, at any width; Display Aspect Ratio sets a ratio instead. The view widens on wide screens without stretching.
- **Field of view** — Field of View (0.5–2.0) widens or narrows the gameplay camera on foot and in vehicles. Cutscenes keep their own framing.
- **HUD** — health, badge, weapon and ammunition, the phone and the help boxes sit at the screen edges in their original proportions. HUD Aspect Ratio (Auto, 4:3, 16:9, 21:9, 32:9 or a custom ratio) keeps them inside a centered area on wide screens; Auto uses the whole screen. Subtitles and centered messages stay centered.
- **Menus** — the memory card notice, the copyright screen, the title screen, main menu, name entry, save and load screens, pause menu and loading screens keep their 4:3 proportions in the middle of the screen; the 3D backgrounds fill the screen.
- **Logo video** — the Activision and Luxoflux video is shown at its 4:3 shape with black bars at the sides, never cut off.
- **Cutscenes** — keep the original framing at any aspect ratio. Cutscene Borders chooses the bars: Off (the cutscene fills the screen), Letterbox (the original bars above and below), Pillarbox (the original 4:3 picture at full height, with bars at the sides) or Both (the original 4:3 picture with its bars, centered). The bars slide in and out like the original unless Animated Cutscene Borders is off.
- **60 FPS** — the game runs at 60 frames per second; the one mission that needs the original speed keeps 30.
- **Faster loading** — the emulator runs at full speed during startup and loading screens.
- **Skip intro** — skips the logo video at startup. The memory card notice stays.
- **Skip Press Start** opens the main menu automatically at startup. Memory card prompts still wait for input.

### Settings

The settings are stored in `PLUGINS/TrueCrimeNewYorkCity.PCSX2F.FusionFix.cfg`, which the fix creates on the first start. Change them in FusionFixHub or on fusionfix.io. The texts are in English, French, German, Italian and Spanish. The game's menus are built from its data files, so the fix adds no settings page inside the game. Display settings apply during play within about a second and after loading a save state. Skip Intro, Skip Press Start, 60 FPS and Faster Loading apply the next time the emulated game starts.

- **Presets** — Vanilla shows the logo video and the Press Start screen and keeps the original letterbox bars, 30 FPS and normal loading speed. Recommended and Enhanced skip the logo video and the Press Start screen, use Both for cutscene borders, and enable 60 FPS and faster loading. All three use Auto for the HUD aspect ratio by default. Switching presets in FusionFixHub keeps your field of view, display and HUD aspect ratios, and bar animation choices.

### Known limits

- The 3D view and HUD scale follow changes to the emulator window. HUD elements move as the game redraws them. If an element stays in its previous position, pause and resume or wait for the next scene to load.
- On screens narrower than 4:3 the HUD and menus are fitted to the screen width.
- Button prompts show the PlayStation 2 buttons.
- Resolution, anti-aliasing and window modes are handled by the emulator.

![truecrimenycpcsx2f](https://github.com/user-attachments/assets/5a34aa37-e4a4-4ceb-89c8-f3a0d49a205e)

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

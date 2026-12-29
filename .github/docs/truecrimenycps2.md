<div align="center">

**True Crime: New York City Fusion Fix (PCSX2F)** corrects the widescreen aspect ratio, field of view, HUD, menus and cutscenes, and adds a 60 FPS mode.

[Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TrueCrimeNewYorkCity.PCSX2F.FusionFix/main.cpp)

</div>

---

## Fixes

- **Aspect ratio** - follows the emulator's aspect ratio or window size, at any width; Display Aspect Ratio (FusionFixHub) sets a ratio instead. The view widens on wide screens without stretching.
- **Field of view** - Field of View (0.5–2.0) widens or narrows the gameplay camera on foot and in vehicles. Cutscenes keep their own framing.
- **HUD** - health, badge, weapon and ammunition, the phone and the help boxes sit at the screen edges in their original proportions. HUD Aspect Ratio Constraint (Auto, 4:3, 16:9, 21:9, 32:9 or a custom ratio) keeps them inside a centered area on wide screens; Auto uses the whole screen. Subtitles and centered messages stay centered.
- **Menus** - the memory card notice, the copyright screen, the title screen, main menu, name entry, save and load screens, pause menu and loading screens keep their 4:3 proportions in the middle of the screen; the 3D backgrounds fill the screen.
- **Logo video** - the Activision and Luxoflux video is shown at its 4:3 shape with black bars at the sides, never cut off.
- **Cutscenes** - keep the original framing at any aspect ratio. Cutscene Borders chooses the bars: Off (the cutscene fills the screen), Letterbox (the original bars above and below), Pillarbox (the original 4:3 picture at full height, with bars at the sides) or Both (the original 4:3 picture with its bars, centered). The bars slide in and out like the original unless Animated Cutscene Borders is off.
- **Frame rate** - choose 30 or 60 FPS; the one mission that needs the original speed keeps 30.
- **Faster loading** - the emulator runs at full speed during startup and loading screens.
- **Skip intro** - skips the Activision and Luxoflux logo video at startup. The launcher keeps the logo video and memory card notice in a centered 4:3 frame when they are shown.
- **Skip Press Start** - opens the main menu automatically at startup instead of waiting on the title screen.

## Installation

1. Download the fix archive from this release.
2. Use [PCSX2 Fork With Plugins](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest).
3. Extract the plugin archive into the emulator folder, preserving its `PLUGINS` directory.
4. Set the emulator's aspect ratio or window size, then launch the game.
5. If an older `PLUGINS/TrueCrimeNewYorkCity.PCSX2F.WidescreenFix.elf` is still there, delete it. It is part of this Fusion Fix now; while it is installed, the Fusion Fix stays off and says so on screen.

## Useful information

- Compatible versions: **SLUS-21106** (crc: **42A9C4EC**), **SLES-53616** (crc: **7A9D67B8**), **SLES-53617** (crc: **77B4F13C**) and **SLES-53618** (crc: **B1AC3BEB**).
- If the game reports "Jump to unaligned address" after the logo, try a BIOS from the disc's region.

## Settings

The settings are stored in `PLUGINS/TrueCrimeNewYorkCity.PCSX2F.FusionFix.cfg`, which the fix creates on the first start. Change them in FusionFixHub or on fusionfix.io. The game's menus are built from its data files, so the fix adds no settings page inside the game. Display settings are read during play within about a second and after loading a save state. Skip Intro, Skip Press Start, frame rate and Faster Loading apply the next time the emulated game starts.

The HUD moves during play as the game redraws it. The radar uses the new position on its next draw. If a widget keeps its previous position, pause and resume or wait for the next scene to load.

- **Presets** - Vanilla shows the logo video and the title screen and keeps the original letterbox bars, 30 FPS and normal loading speed. Recommended and Enhanced skip the logo video and the title screen, use Both for cutscene borders, and enable 60 FPS and faster loading. All three select Auto for the HUD aspect ratio constraint. Field of view, display aspect ratio and bar animation retain your choices.

## Known limits

- Window resizes update the 3D view immediately and the HUD on redraw.
- On screens narrower than 4:3 the HUD and menus are fitted to the screen width.
- Button prompts show the PlayStation 2 buttons.
- Resolution, anti-aliasing and window modes are handled by the emulator.

## Presets and FusionFixHub

- Setting texts: English, French, German, Italian and Spanish.

![truecrimenycpcsx2f](https://github.com/user-attachments/assets/5a34aa37-e4a4-4ceb-89c8-f3a0d49a205e)

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

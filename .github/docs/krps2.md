<div align="center">

**Knight Rider: The Game Fusion Fix (PCSX2F)** corrects the aspect ratio, field of view, HUD, menus, mission start scenes and videos on wide screens.

[Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/KnightRider.PCSX2F.FusionFix/main.cpp)

</div>

---

Compatible version: **SLES-51011** (crc **989192FE**).

## Fixes

- **Aspect ratio** — follows the emulator's aspect ratio or window size, at any width; Display Aspect Ratio sets a ratio instead. The 3D view widens at the sides and keeps its original height, without stretching.
- **Field of view** — Field of View (0.5–2.0) widens or narrows the driving camera, live. The car, the scenery and the sky change together; the camera stays where the game puts it. The scenes at the start of a mission keep their own framing.
- **HUD** — the destination panel with its truck view sits at the left edge, the minimap and the speed and damage display at the right edge, the direction arrow in the middle, all in their original proportions. HUD Aspect Ratio Constraint (Auto, 4:3, 16:9, 21:9, 32:9 or a custom ratio) keeps the panels at the edges of a centered box; Auto uses the whole screen. Full-screen effects such as night vision cover the whole screen.
- **Cockpit view** — the dashboard is a 4:3 model, so the cockpit view shows the original 4:3 picture with black sides on wider screens. Its HUD stays on the dashboard.
- **Menus and loading screens** — text, pictures and models keep their 4:3 proportions in the middle of the screen; the backgrounds fill the width.
- **Mission start scenes** — Cutscene Borders chooses the bars: Off (the scene fills the screen), Letterbox (the original bars above and below), Pillarbox (the original 4:3 framing with bars at the sides) or Both. Subtitles stay in the 4:3 picture with Pillarbox and Both, and move to the left edge with Letterbox and Off.
- **Videos** — Video Display chooses Original (the whole 4:3 frame with its own black bars, with bars at the sides on wider screens) or Fill (the widescreen picture between the bars shown as large as the screen allows); applies live.
- **Skip intro** — skips the Davilex logo and the opening video at startup. The language choice, copyright and memory card screens stay.

## Installation

1. Use [PCSX2F](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest) (PCSX2 Fork With Plugins; the fix does not work in regular PCSX2).
2. Extract the plugin archive into the emulator folder, preserving its `PLUGINS` directory.
3. Set the emulator's aspect ratio (Stretch follows the window) or window size, then launch the game. Keep PCSX2F's FMV aspect ratio switch off; the fix fits the videos itself. Resolution and anti-aliasing are chosen in PCSX2F.

## Settings

The settings are stored in `PLUGINS/KnightRider.PCSX2F.FusionFix.cfg`, which is created on the first start. Change them in FusionFixHub or on fusionfix.io. The game's menus are fixed scene files, so the fix adds no settings page inside the game. Display settings apply during play within about a second and after loading a save state; Skip Intro applies the next time the emulated game starts.

- **Presets** — Vanilla shows the intro, the original letterbox bars and the videos in their original frame; Recommended (the default) and Enhanced skip the intro, use Both for the borders and Fill for the videos. Field of view, HUD aspect ratio constraint and display aspect ratio keep your choice.
- Setting texts: English, French, German, Italian and Spanish.

## Known limits

- Button prompts show the PlayStation 2 buttons.
- The game runs at its original frame rate.
- Window modes, resolution and anti-aliasing are handled by the emulator.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

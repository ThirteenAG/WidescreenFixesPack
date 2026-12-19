<div align="center">

<img src="https://thirteenag.github.io/screens/justcause/main2.jpg" width="760" alt="Just Cause Fusion Fix">

**Just Cause Fusion Fix** places the HUD at the screen edges, keeps menus, cinematics and videos in proportion and adds a field of view factor, window modes, a frame rate limit and an intro skip.

[Website](https://thirteenag.github.io/wfp#justcause) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/JustCause.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** — Settings › Video › Screen Resolution lists the monitor's own resolutions, up to six, the desktop's included; the choice applies after a restart.
- **Field of view** — The view widens with the screen; the field of view factor widens it further, up to 150 degrees across. Cinematics keep their framing.
- **HUD** — The health bar and weapon selector sit at the left edge, the minimap with its markers, the meter beside it and the distance display at the right edge, or in a centred box of the ratio you choose. Objectives, messages and subtitles stay in the central area.
- **Menus and loading screens** — Kept at their original shape in the middle of the screen.
- **Cinematics** — The in-game cinematic bars are kept (Letterbox), the picture is limited to its original 4:3 shape between side bars (Pillarbox), both, or none so the cinematic fills the screen.
- **Videos** — The story videos keep their aspect ratio and are always shown whole, with black bars where needed.
- **Window modes** — Fullscreen, a window with exactly the chosen resolution, or borderless covering the monitor.
- **Background** — The game can keep running while another window is active; the cursor stays inside the game window while the game is active.
- **Skip intro** — The Avalanche and Eidos logo videos are skipped at startup.
- **Frame rate limit** — An even frame rate limit, 60 FPS by default.
- **Controller** — The PC game reads only keyboard and mouse; the fix lets the controller press the keys bound to each action in Controls, so keys you change there apply to the controller too. Layout in play: left stick move, right stick look, RT fire, LT aim, A use and enter, B jump, X reload, Y stunt position, LB walk and climb, RB grenade, D-pad left/right weapons, D-pad down zoom out, D-pad up horn, RS vehicle camera, Back map, Start pause; in menus the D-pad or left stick, A or Start accept, B back, Y default settings. While the controller was used last, the menu key lines, the action prompts in play, the title screen and the Controls page name its buttons; after keyboard or mouse input they name the keys again.
- **Update notice** — With update checks on, a newer version is announced in one line on the game's menu screens.
- **Display scaling** — The game gets the full resolution on scaled desktops.

## Settings

Settings › Plugins, in the main menu and in the pause menu, lists the fix and the other installed plugins. A plugin's page has its preset, a row per category (Display, Camera, Game) and Default settings; a category lists its settings with their values beside them, the current one bright, as on the game's own settings pages. Settings marked * apply after a restart. The line under the list describes the selected setting. Up/Down select (holding repeats), Left/Right change the value, Return opens a category, Escape goes back to the row it came from; Page Up/Page Down and Home/End jump through long lists and the mouse wheel scrolls them. A controller works the same way: d-pad or left stick, A, B, and the shoulder buttons for a page. F1 shows the whole help text when it is longer than two lines. fusionfix.io and FusionFixHub change the same settings. The first launch creates `scripts/JustCause.FusionFix.cfg`.

| Setting | Values | Default | Applies |
|---|---|---|---|
| Window mode | Fullscreen, Windowed, Borderless | Fullscreen | after a restart |
| Pause on focus loss | On, Off | On | while playing |
| Confine cursor | On, Off | On | while playing |
| Skip intro | On, Off | On | after a restart |
| Movie display | Original, Fill | Fill | while playing |
| HUD aspect ratio | Auto, 4:3, 16:9, 21:9, 32:9 | Auto | while playing |
| Frame rate limit | Unlimited, monitor refresh rate, 30–1000 FPS | 60 | while playing |
| Field of view factor | 0.5–2.0 | 1.0 | while playing |
| Cutscene borders | Off, Letterbox, Pillarbox, Both | Both | while playing |
| Controller buttons | Auto (Xbox), Xbox, PlayStation, Nintendo | Auto | while playing |
| Check for updates | On, Off | Off | while playing |
| Text language | Auto, English, French, German, Italian, Spanish | Auto | while playing |

Presets: Vanilla keeps the original cinematic bars, shows the logo videos and leaves the frame rate unlimited; Recommended and Enhanced use both border types, skip the logos and limit the game to 60 FPS. Videos always retain their aspect ratio. Field of view and HUD aspect ratio keep their current values when switching presets; their defaults are 1.0 and Auto.

## Known limits

- The number keys for single weapons have no controller button; the D-pad cycles the weapons.

## Installation

The fix works with the Steam and GOG versions of the game. Other releases, such as the Polish 1.0 boxed version, are a different build: the fix shows a message that the version is not supported and the game closes.

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/JustCause.FusionFix.cfg`.
4. Configure the fix in Settings › Plugins, on fusionfix.io or in FusionFixHub. Restart the game when an option requires it.



<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

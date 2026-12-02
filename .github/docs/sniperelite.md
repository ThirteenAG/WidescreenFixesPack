<div align="center">

<img src="https://thirteenag.github.io/screens/sniperelite/main2.jpg" width="760" alt="Sniper Elite Fusion Fix">

**Sniper Elite Fusion Fix** places the HUD at the screen edges, keeps menus, cinematics and videos in proportion and adds window modes, a frame rate limit and an intro skip.

[Website](https://thirteenag.github.io/wfp#sniperelite) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SniperElite.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** — Any resolution; 0 uses the desktop's.
- **Field of view** — The view widens with the screen (Hor+); the field of view factor widens it further, up to 150 degrees across.
- **HUD** — The compass, health and weapon panels sit at the edges of the screen, or in a centred box of the ratio you choose; their numbers move with them. Messages follow the box; menus, briefings, loading screens and the scope keep their proportions.
- **Cinematics** — Keep the game's original horizontal bars or turn them off for a full-width view. The game uses several bar heights for its different cinematic effects.
- **Videos** — The intro and story movies keep their aspect ratio. Original shows them as the game does, whole inside its centred 4:3 frame with black bars around them; Fill fits the whole movie to the screen. Nothing is cut off or stretched.
- **Window modes** — Fullscreen, a window with exactly the chosen resolution, or borderless covering the monitor at its own resolution.
- **Cursor** — The cursor stays inside the game window while the game is active.
- **Skip intro** — The legal screen and the Rebellion logo movie are skipped at startup; the intro movie still plays and can be skipped with the game's own button. Skip title screen goes on from the title to the main menu without waiting for "Start Game".
- **Cutscene borders** — Cutscenes keep their wide cinematic frame: Letterbox keeps the game's bars above and below on screens narrower than the frame, Pillarbox adds side bars on screens wider than it (for example 32:9), Both does both, Off fills the screen.
- **Frame rate limit** — An even frame rate limit, 60 FPS by default.
- **Controller** — The bundled Xidi layout plays the game like the console versions: left stick moves, right stick looks, RT fires (and throws a grenade), LT enters sniping mode (and aims a grenade), A acts (and confirms), B changes posture, X reloads, Y lowers the weapon, LB binoculars, RB empty lung (and takes or drops an item), LS walks, RS locks the target, D-pad up/down zoom in sniping and binocular mode and otherwise open the inventory and use the item, D-pad left/right pick the previous or next item/weapon, Back shows the map and Start pauses. In the game's menus the D-pad or left stick moves, A selects and B goes back. While the controller is in use, Redefine Controls, the action prompts and the briefing's key lines name its buttons (they show the keys again after a key or mouse button, when a screen opens); **Controller buttons** (Display) picks Xbox, PlayStation or Nintendo names. Move Camera, the chat keys and the weapon number keys stay on the keyboard. The layout is in `Xidi.ini`.
- **Update notice** — With update checks on, a notice at the top of the game's menu screens shows the newer version.
- **Display scaling** — The game gets the full resolution on scaled desktops.
- **Mouse** — Every mouse movement reaches the game, also from mice with high polling rates; the game itself dropped the movement of a frame once more than 64 mouse events came in.

## Settings

Options › Plugins, in the main menu and in the pause menu, lists the fix and the other installed plugins on a page like the game's Game Settings. A plugin's page has its preset, a row per category (Display, Camera) and Restore defaults; a category lists its settings with their values and arrows beside them. Settings marked * apply after a restart. The line under the list describes the selected setting. Up/Down select, Left/Right change the value, Enter opens a category, Escape goes back to the row it came from; Page Up/Page Down and Home/End jump through long lists, and the mouse wheel and the list's arrows scroll them. The mouse selects and clicks rows and the value arrows. A controller works the same way: d-pad or left stick, A, B, and the shoulder buttons for a page. fusionfix.io and FusionFixHub change the same settings. The first launch creates `scripts/SniperElite.FusionFix.cfg`.

| Setting | Values | Default | Applies |
|---|---|---|---|
| Window mode | Fullscreen, Windowed, Borderless | Fullscreen | after a restart |
| Pause in background | On, Off | On | while playing |
| Confine cursor | On, Off | On | while playing |
| Skip intro logos | On, Off | On | after a restart |
| Skip title screen | On, Off | On | at the next start |
| Check for updates | On, Off | Off | while playing |
| Controller buttons | Auto (Xbox), Xbox, PlayStation, Nintendo | Auto | when a screen opens |
| Text language | Automatic, English, French, German, Italian, Spanish; language of the update notice | Automatic | while playing |
| HUD aspect ratio | Auto, 4:3, 16:9, 21:9, 32:9 | Auto | while playing |
| Cutscene borders | Off, Letterbox, Pillarbox, Both | Both | while playing |
| Video mode | Original aspect, Fill | Fill | while playing |
| Field of view factor | 0.5–2.0 | 1.0 | while playing |
| Frame rate limit | Unlimited, monitor refresh rate, 30–1000 FPS | 60 | while playing |
| Resolution (width, height) | pixels; 0 = desktop | 0 | after a restart |

Vanilla keeps the original cinematic bars (Letterbox), shows the intro screens and the title screen, plays videos at their original aspect and leaves the frame rate unlimited. Recommended and Enhanced keep the original cinematic frame on every screen (Both), skip the intro screens and the title screen, fit videos to the screen and limit the game to 60 FPS. Field of view and HUD aspect ratio keep their current values when switching presets. Their defaults are 1.0 and Auto.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive. Keep `dinput8.dll`, `Xidi.32.dll` and `Xidi.ini` next to the executable for controller support.
3. Launch the game once to create `scripts/SniperElite.FusionFix.cfg`.
4. Configure the fix in Options › Plugins, on fusionfix.io or in FusionFixHub. Restart the game when an option requires it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

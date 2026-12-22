<div align="center">

<img src="https://thirteenag.github.io/screens/hd2/main2.jpg" width="760" alt="Hidden &amp; Dangerous 2 Fusion Fix">

**Hidden & Dangerous 2 Fusion Fix** corrects aspect ratio and field of view for widescreen displays, keeps the menus and briefings in their 4:3 frame, puts the HUD at the screen edges, frames cutscenes and movies, and adds window modes and a field of view multiplier.

[Website](https://thirteenag.github.io/wfp#hd2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/HiddenandDangerous2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Aspect ratio and field of view** — The 3D view widens with the screen and keeps the original vertical view (Hor+), also for scripted cameras.
- **Menus, briefings and loading screens** — Shown in their 4:3 frame in the middle of the screen with black sides; the mouse cursor lines up with buttons, sliders, scroll bars and arrows, a button reacts to a click right after a quick pointer move (also with the controller), the cursor keeps its shape and the film preview in the Films menu stays in its panel. On screens narrower than 4:3 they fit the width with bars above and below.
- **HUD** — The soldier panels, the inventory and the message lines (orders, contacts) sit at the left edge of the screen and the weapon panel at the right edge, with their names and numbers; the crosshair stays in the middle. In the inventory, while searching a body and on the tactical screen the pointer reaches the whole screen, so every item and button can be clicked and dragged at any screen shape. The frame of the tactical view is as wide as the screen, with its buttons in the middle. The sniper scope keeps its round view with black sides.
- **Cutscenes** — The game's scripted cutscenes are framed for 16:9; they keep that framing on every screen (see Cutscene borders).
- **Movies** — Shown at their own aspect ratio, never cut off.
- **Display scaling** — The game gets the full resolution on scaled desktops.
- **CD key** — Supplies a CD key when the game finds none.

## Options

- **HUD aspect ratio** — Auto (default) keeps the HUD at the screen edges; a ratio such as 16:9 keeps it in a centred box of that shape. Applies at once.
- **Cutscene borders** — Letterbox keeps the game's bars above and below cutscenes on screens narrower than 16:9; Pillarbox keeps the 16:9 picture between side bars on wider screens; Both (default) does both; Off fills the screen. Applies at once, also during a cutscene.
- **Movie display** — Original shows movies as the game does, inside the centred 4:3 frame; Fill (default) shows the whole movie as large as the screen allows. Applies at once.
- **Damage overlay** — On by default and in every preset: the red overlay that fades in when your soldier is hit, as in the original game, now covering the whole screen instead of the 4:3 middle. Off hides it. Applies at once.
- **Field of view** — A multiplier (0.5–2.0, default 1.0) for the gameplay camera; applies at once. Cutscenes keep their framing.
- **Skip intro** — On by default: the game starts at the main menu, past the logo videos and the intro movie (it stays in the Films menu). Needs a restart.
- **Window mode** — Fullscreen, Windowed or Borderless. When the game runs at the desktop resolution, Windowed and Borderless switch at once; other changes need a restart. Windowed gives a centred window whose picture area is exactly the resolution chosen in the game's setup program; Borderless covers the monitor at its resolution.
- **Frame rate limit** — 30–1000 frames per second, Monitor refresh rate (default) or Unlimited; applies at once. The original game stopped at 100 and dropped the part of a millisecond of every frame, so it ran slower the faster the frames came; the fix keeps the game's time exact at any limit. Vanilla uses 100.
- **Pause on focus loss** — On by default: the game pauses while another window is active, as it always has. Off keeps it running in the background.
- **Confine cursor** — On by default: keeps the cursor inside the game window while it is active. Applies at once.
- **Check for updates** — Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and shows it in the version line of the menus; FusionFixHub opens when you close the game.
- **Text language** — Only in the cfg and FusionFixHub: the language of the fix's texts. Automatic follows the game.

---

## Settings and hub

The fix creates `scripts/HiddenandDangerous2.FusionFix.cfg` on first start. In the game, **Setup → Plugins** (main menu and pause menu) lists the fix and your other installed plugins with their settings, presets and Restore defaults; it works with the mouse and wheel, the keyboard (arrows, Page Up/Down, Home/End, Enter, Esc) and a controller (d-pad or stick, A, B, shoulder buttons). FusionFixHub and fusionfix.io can change the settings too, also while the game runs. Vanilla shows the intro, keeps the game's own cutscene bars and shows movies in the 4:3 frame; Recommended and Enhanced skip the intro, add side bars to cutscenes on wider screens and fit movies to the screen. Window and language settings aren't changed by presets. Texts are available in English, French, German, Italian and Spanish.

## Controller

An Xbox or other XInput controller works out of the box through the bundled Xidi. In play it uses the keys of the game's Standard setup 1 or Standard setup 2 (Setup → Control setup → Key setup), whichever your profile's Move forward key belongs to:

| Button | Action |
|---|---|
| Left stick | Move |
| Right stick | Look |
| RT / LT | Primary fire / secondary action (zoom) |
| A | Action button |
| B | Crouch (hand brake in a vehicle) |
| X | Reload |
| Y | Next weapon |
| LB / RB | Lean left / right |
| Left stick click | Lie down |
| Right stick click | Jump and climb |
| D-pad up / down | Increase / decrease speed |
| D-pad left / right | Throw grenade / switch player |
| Back | Tactical map |
| Start | Game menu |

Previous weapon, drop item, the action menu, game info, the player screen, map, inventory, binoculars, camera and interface mode stay on the keyboard: the game has more actions than a controller has buttons. Soldiers and their orders can also be chosen on the tactical map with the right stick and the triggers.

The game's menus follow the mouse: while a menu is shown the controller moves the pointer with the left stick or D-pad, A clicks (and continues "Press space to continue"), B and Start go back, and the right stick scrolls; on the Plugins page the D-pad and stick select rows. While the controller is in use, Key setup, the training hints and the briefing's "Press A to continue" name its buttons; after a key or mouse button they show the keys again. **Controller buttons** (Plugins → Game) picks Xbox, PlayStation or Nintendo names. Keys you change yourself keep their key names. The layout is in `Xidi.ini`; choose `StandardGamepad` there to bind the controller as a joystick in Key setup instead.

## Known limits

- The resolution is chosen in the game's setup program; a window size change needs a restart.
- Button prompts are the game's own; controller buttons are named in the game's font, there are no icons.
- In Key setup the category arrows and the Standard setup buttons don't react to clicks.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/HiddenandDangerous2.FusionFix.cfg` with every setting.
4. Pick the resolution in the game's setup program and configure the fix in the game's Setup → Plugins, in FusionFixHub or on fusionfix.io. Restart when an option requires it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

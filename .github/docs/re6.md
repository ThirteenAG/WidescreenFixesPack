<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/main.webp" width="760" alt="Local co-op: both players use the whole screen">

**Resident Evil 6 Fusion Fix** adds ultrawide support with the HUD at the screen's edges, fills the screen with local co-op views, makes the variable frame rate cap adjustable, and adds startup, window and controller options with a settings page in the game's own Options menu.

[Website](https://thirteenag.github.io/wfp#re6) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvil6.FusionFix/)

</div>

---

## Fixes

- **Ultrawide HUD** - The HUD keeps its shape at any aspect: the health and ammo gauges, the objective text and the other side elements go to the screen's edges; full-screen overlays (low health, partner waiting, the low health frame) cover the whole screen.
- **Menus** - Menus, records, loading screens and the pause menu stay in a centred 16:9 frame on wider screens.
- **Split screen HUD** - Each player's ammo display is at the edge of their own view, on the side the player has chosen.
- **Objective markers** - The 3D objective markers point at their targets at any resolution, also in split screen.
- **Local co-op** - Each player gets half of the screen (top/bottom, or left/right).
- **Cutscenes** - Keep their framing at any aspect; subtitles stay inside the picture.
- **Film grain** - Keeps its size at high resolutions.
- **Camera** - No clipping into walls next to the camera at wide aspects.
- **Display modes** - No startup crash on monitors with 256 or more display modes; the resolution list keeps all of them, including widths that aren't a multiple of eight.
- **Display loss** - In windowed and borderless mode the game waits while the display is off or asleep, instead of stopping with an error.
- **Frame rate** - The **VARIABLE** frame rate option is capped at the chosen limit instead of 120; the 30 and 60 FPS options stay as they are.
- **Windows settings** - The game no longer turns off the sticky keys, toggle keys and filter keys shortcuts or changes mouse trails and the screen saver setting of Windows; the display stays on while the game runs.

---

## New Options

The game has a new page: **Options > Plugins**. F1 or Y shows the whole help text. The settings can also be changed in FusionFixHub and on fusionfix.io, also while the game runs.

- **HUD Aspect Ratio Constraint** - Auto (default) puts the HUD at the screen's edges; a ratio such as 16:9 or 21:9 keeps it in a centred box of that shape. Applies at once.
- **Field of view** - Multiplier for the normal and vehicle gameplay cameras, also under Options > Camera; scripted, weapon and cinematic cameras keep their framing. Dashing no longer widens a view that is already as wide as the game's own dash view.
- **Cutscene borders** - Off, Letterbox (the original bars), Pillarbox (16:9 with side bars on wider screens) or Both (default). The Prelude opening credits always use Both so the names stay visible.
- **Video framing** - Original centres videos in a 16:9 frame. On wider screens, Fill (default) enlarges the two letterboxed story videos to fit without stretching them. The Prelude opening credits are a real-time cutscene and keep their original framing.
- **Frame rate limit** - What the game's VARIABLE frame rate option is capped at: 120 FPS (default), Unlimited, the refresh rate or a number. Applies at once.
- **Window mode** - Windowed or borderless when the game's own Full Screen option is off. A window as big as the screen has its frame outside the screen.
- **Pause when unfocused** - On by default, also in windowed mode: the game pauses while its window isn't active and continues when you return. Off keeps it running.
- **Confine cursor** - Keeps the mouse cursor inside the game window while the game is active.
- **Skip intro** - Skips the Capcom and engine logos and the startup notices that only need OK ("Load successful." and the auto-save notice); the game starts at the main menu. Needs a restart.
- **Skip title prompt** - Continues past the first Press Start prompt.
- **Responsive menus** - Menu pages and transitions open almost instantly: the fades between pages and the blink of a chosen row take a few frames, and menu sounds and music play as before.
- **Controller icons** - Xbox (Auto), PlayStation or Nintendo button icons.
- **Input change message** - Off (default) hides the message in the middle of the screen that the game shows when you switch between a controller and mouse and keyboard. The button prompts still change to the device you use.
- **Follow camera** - On (default): with a controller, the camera turns along while you walk to the side, so you can go around a corner or in a circle with the left stick alone. Moving the camera yourself takes over at once; aiming, scenes and the mouse are not affected. Applies at once.
- **Mouse smoothing** - Off (default) turns the camera at once with the mouse, also while aiming; on lets it follow with a short delay, as in the original game. The controller camera stays the same. Applies at once.
- **Shadow resolution** - Sharper shadows: the game's High shadow quality uses 2048 or 4096 shadow maps instead of 1024, and the lamps' shadows grow with them. Needs a restart.
- **Split screen layout** - Top and bottom (default) or side by side, which on a 32:9 screen gives each player a 16:9 view; the two views can be swapped.
- **Low health / dying effects, objective marker** - Can be hidden.
- **RGB lighting** - Support for [Logitech G LIGHTSYNC RGB Lighting](https://www.logitechg.com/innovation/lightsync-rgb.html).
- **Check for updates** - Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and tells you in the Plugins page.

Vanilla keeps the original cutscene bars, the intro, the videos in the game's 16:9 frame and the game's shadow size; Recommended and Enhanced skip the intro, fit the story videos to the screen, use both cutscene borders and sharper shadows (2048 and 4096); Enhanced also makes the menus responsive. Vanilla shows the input change message, smooths the mouse and leaves the camera where it points; Recommended and Enhanced hide the message, turn the camera directly with the mouse and along with a walking player. Window and controller icon settings aren't changed by presets. Texts are available in English, French, German, Italian and Spanish.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/main.webp" alt="With the fix"> |
| Local co-op in two small, staggered views | Each player gets half of the screen |

</div>

### Options compared

<div align="center">

| Split screen layout: Top and bottom | Split screen layout: Side by side |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/split-top.webp" alt="Split screen layout: Top and bottom"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/split-side.webp" alt="Split screen layout: Side by side"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Objective marker: shown | Objective marker: hidden |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/marker-on.webp" alt="Objective marker: shown"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/marker-off.webp" alt="Objective marker: hidden"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re6/icons-playstation.webp" alt="Controller icons: PlayStation"> |

</div>

---

## Known limits

- The game's resolution list and full screen option are its own; the fix only adds the window modes for its windowed mode.
- Controller icons replace the game's Xbox button art; a PlayStation or Nintendo pad is read as an Xbox pad (through Steam Input or DS4Windows).
- The display lists support at most 8192 modes, 256 distinct resolutions and 32 refresh rates.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/ResidentEvil6.FusionFix.cfg`.
4. Configure the fix in Options > Plugins, in FusionFixHub or on fusionfix.io. Restart the game when an option requires it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

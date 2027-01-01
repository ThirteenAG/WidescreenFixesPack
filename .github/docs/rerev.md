<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev/main.webp" width="760" alt="Jill on the beach at 21:9">

**Resident Evil Revelations Fusion Fix** lists every display resolution, adds ultrawide support, makes the variable frame rate cap adjustable, and offers FOV and damage-overlay options.

[Website](https://thirteenag.github.io/wfp#rerev) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvilRevelations.FusionFix/)

</div>

---

## Fixes

- **Mouse** - Looking and aiming follow the mouse exactly. The game treats the mouse as a stick: slow and short movements were lost, fast ones were cut off, and the turn depended on the frame rate.
- **Resolution list** - Every display mode of the monitor, including widths the game leaves out, such as 1366x768.
- **Refresh rate** - Every refresh rate the selected resolution has can be chosen. The game offered only the first ones of the monitor's list, for some resolutions a single one like 40 Hz.
- **Display changes** - Changing the refresh rate in windowed or borderless mode no longer stops the game with "ERR09 : Unsupported function".
- **Display loss** - In windowed and borderless mode the game waits while the display is off or asleep, instead of stopping with an error.
- **Ultrawide and narrow screens** - The game renders at the screen's own aspect with the same vertical view (Hor+). Menus, the file viewer and other 2D screens keep their 16:9 shape in the middle of the screen. The darkening behind the pause, options and item menus covers the whole screen.
- **HUD** - The objective, the minimap and the equipment panels sit at the screen edges; button prompts and messages stay centered.
- **Genesis scanner** - Black side panels extend the scanner's bezel across ultrawide displays while the scanner is raised.
- **Cutscenes** - On screens wider than 16:9 cutscenes keep their original 16:9 framing with black bars at the sides (can be turned off).
- **Movies** - Shown whole at their own aspect, with black bars where the screen is wider or narrower; nothing is cut off or stretched.
- **Film grain** - Keeps its size at high resolutions.
- **Frame rate** - The **VARIABLE** frame rate option is capped at the chosen limit instead of 120.
- **Startup** - With **Skip intro** on, the logos are skipped, and so are the notices on the way to the main menu that only offer OK: the autosave notice and the message that the RESIDENT EVIL.NET service is not available. Choices, save handling and the online sign-in itself are kept.
- **Screen saver** - The game no longer turns off the Windows screen saver setting.

---

## New Options

The game has a new page: **Options > Plugins > Resident Evil Revelations Fusion Fix**, the last row of the Options list. **Details** shows the whole help text. A notice appears when a change needs a restart.

| Setting | Values | Default |
|---|---|---|
| Field of view | 0.5–2.0 for the ordinary third-person camera; aiming, scripted views and cutscenes keep theirs; live | 1.0 |
| Cutscene borders | Off or Pillarbox; live | Pillarbox |
| Frame rate limit | Unlimited, the game window's monitor refresh rate, or 1–1000 FPS for the game's VARIABLE option. Live | 120 FPS |
| Window mode | Windowed or Borderless when the game's own Full Screen option is off; restart | Borderless |
| Confine cursor | Keeps the mouse inside the active game window; live | On |
| Controller icons | Auto, Xbox, PlayStation or Nintendo; live | Auto (Xbox) |
| Pause when unfocused | On pauses while another window is active; off keeps the game running in windowed and borderless modes; live | On |
| Skip intro | Skips the logos and the OK-only startup notices; restart | On |
| Skip title prompt | Continues past the first press-start prompt; restart | On |
| HUD Aspect Ratio Constraint | Auto for the whole screen width, or 4:3, 16:9, 21:9, 32:9 or another ratio to keep the HUD in a centred area; live | Auto |
| Hide damage overlay | Hides the low-health overlay; live | Off |
| Hide input change message | Hides the message shown when you switch between controller and keyboard; live | Off |
| Logitech RGB lighting | Shows the player's health on supported Logitech keyboards; restart | On |
| Raw mouse input | Reads the mouse directly for looking and aiming, so slow movements and mice with a high polling rate lose nothing; restart | On |
| Mouse sensitivity | 0.1–5.0, multiplies the mouse speed set in the game's own options; live | 1.0 |
| Modern controls | Free shoulder camera that turns along while you walk to the side with a controller, until you move it yourself; camera-relative movement, walking while aiming, side/back dodges; offline only; live | Off |
| Knife parry | A well-timed knife swing parries ordinary Ooze melee attacks; offline only; live | Off |
| Check for updates | Off makes no network request; live | Off |

Vanilla shows the logos, startup notices and title prompt and cutscenes without side bars; Recommended skips the startup screens and adds the cutscene side bars; Enhanced keeps those choices. Modern controls and Knife parry are set separately. Texts are available in English, French, German, Italian and Spanish.

With **Check for updates** on, the Plugins list shows a notice when a newer version is available; FusionFixHub opens after the game exits when it is installed in the game folder.

The game supports Xbox controllers natively and shows their buttons.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev/main.webp" alt="With the fix"> |
| Black bars on a 21:9 screen | The whole screen is used, with more of the scene at the sides |

</div>

### Options compared

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev/icons-playstation.webp" alt="Controller icons: PlayStation"> |

</div>

---

## Known limits

- The game's own Full Screen option uses exclusive full screen; window sizes follow the game's resolution list.
- PlayStation and Nintendo icons replace the button symbols in on-screen text; controller diagrams and other artwork keep their Xbox labels.

---

## Installation

1. Extract the archive into the game folder, beside `rerev.exe`, keeping its folders.
2. Start the game. Change the settings in its Options, on fusionfix.io or in FusionFixHub. The fix creates `scripts/ResidentEvilRevelations.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

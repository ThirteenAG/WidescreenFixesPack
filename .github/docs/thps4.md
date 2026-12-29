<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps4/main.webp" width="760" alt="Tony Hawk's Pro Skater 4 at 16:9">

**Tony Hawk's Pro Skater 4 Fusion Fix** brings correct proportions, a HUD at the screen edges and a wider view to widescreen displays, and adds window modes, a frame rate limit and controller support with button pictures.

[Website](https://thirteenag.github.io/wfp#thps4) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TonyHawksProSkater4.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - any size from 5:4 to 32:9. Wide screens show more at the sides, the height of the original picture stays. The desktop resolution is used by default, also with Windows display scaling above 100%
- **HUD** - the score, special meter and stance sit at the left edge of the screen, the goal, cash and pro points at the right edge; trick text, the balance meter and messages stay in the middle. Nothing is stretched. In side-by-side split screen the HUD of each player sits in their own half
- **Menus** - menus, level and skater select and dialogs keep their 4:3 layout in the middle of the screen, the button help bar spans the whole width; on screens narrower than 4:3, such as 5:4, they fit the width
- **Movies** - never cut off or stretched. They are 4:3 pictures, so wide screens show black bars at the sides
- **Window** - keeps exactly the chosen size at any Windows display scaling, also a size the monitor does not list. The window is not minimized when another window becomes active
- **Soundtrack** - the random song order works

---

## New Options

The game has a new page: **Options > Plugins > Tony Hawk Pro Skater 4 Fusion Fix**, in the main menu and in the pause menu. FusionFixHub and fusionfix.io change the same settings.

| Setting | Values | Default |
|---|---|---|
| Frame rate limit | 30–60 FPS. The game is made for 60 FPS | 60 |
| Field of view | 0.5–2.0; larger values widen the skating camera | 1.0 |
| HUD Aspect Ratio Constraint | Auto uses the whole screen width; 4:3, 16:9, 21:9, 32:9 or your own ratio keeps the HUD in a centred area | Auto |
| Window mode | Fullscreen, Windowed or Borderless; Alt+Enter switches between fullscreen and the last window mode | Fullscreen |
| Skip intro | Skips the Activision, Aspyr and Neversoft logos and the intro movie; restart | On |
| Gamepad icons | Auto (Xbox), Xbox, PlayStation or Nintendo buttons in prompts | Auto |
| Pause in background | Stops the game while another window is active, as in the original. Off keeps it running | On |
| Resolution width and height | 0 uses the desktop resolution; any size works, also one the monitor does not list. In FusionFixHub or the `.cfg` file, after a restart | 0 |
| Confine cursor | Keeps the cursor inside the active game window. In FusionFixHub or the `.cfg` file | On |
| Check for updates | Asks for a newer version. Off makes no network request | Off |

Changes apply at once unless the table says restart.

**Presets**: Vanilla shows the logos and the intro movie, Recommended and Enhanced skip them. They can still be watched in **Options > Movies**.

The texts are in English, French, German, Italian and Spanish. Automatic follows the language of the game and uses English when it has no translation; **Text Language** in FusionFixHub selects another one.

---

## Controller

Without a controller chosen in the launcher, the first controller belongs to player 1 and a second one to player 2, with the console layout:

| Button | Action | Button | Action |
|---|---|---|---|
| A | Ollie | B | Grab |
| X | Flip | Y | Grind |
| Shoulder buttons | Spins and revert | Start | Pause |

**Options > Control Setup** changes the buttons. Prompts show the buttons of the controller while it is in use and the keyboard keys again after a key press.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps4/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps4/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the street at the sides |

</div>

### Options compared

<div align="center">

</div>

<div align="center">

| Gamepad icons: Xbox | Gamepad icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps4/icons-xbox.webp" alt="Gamepad icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps4/icons-playstation.webp" alt="Gamepad icons: PlayStation"> |

</div>

---

## Known limits

- The window size is set at startup with the resolution; the window cannot be resized while playing
- The game has no letterboxed cutscenes; level intros use the same wider camera as the game

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, keeping the folders of the archive. The files belong beside `Game/Skate4.exe`; keep `d3d8.dll` and `d3d8.ini` together there.
3. Launch the game. Change the settings in **Options > Plugins**, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

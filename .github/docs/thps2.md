<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps2/main.webp" width="760" alt="Tony Hawk's Pro Skater 2 at 16:9">

**Tony Hawk's Pro Skater 2 Fusion Fix** brings correct proportions, a HUD at the screen edges and a wider view to widescreen displays, and adds window modes, movies that fit the screen, 60 FPS and controller support.

[Website](https://thirteenag.github.io/wfp#thps2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TonyHawksProSkater2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - any size from 5:4 to 32:9. Wide screens show more at the sides, the height of the original picture stays. The desktop resolution is used by default, also with Windows display scaling above 100%
- **HUD** - the score and special meter sit at the left edge of the screen, the stance icon and the goal list at the right edge; the timer, trick names and balance meter stay in the middle. In HORSE the shared score stays in the middle. Nothing is stretched
- **Menus** - menus, skater and level select and loading screens keep their 4:3 layout in the middle of the screen; on screens narrower than 4:3, such as 5:4, they get black bars above and below. The level-select globe and the level preview video sit inside their frames
- **Movies** - keep their proportions. Fill also removes the black bars built into the opening movie and the Neversoft logo
- **Window** - keeps exactly the chosen size at any Windows display scaling, also a size the monitor does not list. In window modes the game keeps running in the background and is not minimized when another window becomes active
- **Closing the game** - the close button of the window works on the title screen, during loading, while skating and in the pause menu
- **Other programs taking the screen** - a display mode change or another full-screen program no longer quits the game while it starts, loads a level or plays; it waits and continues

---

## New Options

The game has a new page: **Options > Plugins > Tony Hawk Pro Skater 2 Fusion Fix**, in the main menu and in the pause menu. FusionFixHub and fusionfix.io change the same settings.

| Setting | Values | Default |
|---|---|---|
| Frame rate limit | 30–60 FPS; Vanilla keeps the 30 FPS of the original | 60 |
| Field of view | 0.5–2.0; larger values widen the skating camera | 1.0 |
| HUD Aspect Ratio Constraint | Auto uses the whole screen width; 4:3, 16:9, 21:9, 32:9 or your own ratio keeps the HUD in a centred area | Auto |
| Video aspect | Original aspect keeps movies inside the centred 4:3 area, Fill fits them to the screen | Fill |
| Window mode | Fullscreen, Windowed or Borderless; restart | Fullscreen |
| Skip intro | Skips the publisher and studio logos and the intro movie; restart | On |
| Gamepad icons | Automatic and Xbox, PlayStation (CROSS, CIRCLE, L1...) or Nintendo button names | Automatic |
| Resolution width and height | 0 uses the desktop resolution; any size works, also one the monitor does not list. In FusionFixHub or the `.cfg` file, after a restart | 0 |
| Confine cursor | Keeps the cursor inside the active game window. In FusionFixHub or the `.cfg` file | On |
| Check for updates | Asks for a newer version. Off makes no network request | Off |

Changes apply at once unless the table says restart.

**Presets**: Vanilla shows the logos and the intro movie and keeps 30 FPS. Recommended and Enhanced skip the intro and use 60 FPS. The intro can still be watched in **Options > Movies**.

The texts are in English, French, German, Italian and Spanish; Automatic uses English, **Text Language** in FusionFixHub selects another one.

---

## Controller

An Xbox controller works at once with the default layout of the game:

| Button | Action | Button | Action |
|---|---|---|---|
| A | Jump | B | Grab |
| X | Flip | Y | Grind |
| LB, RB | Spin | LT | Nollie |
| RT | Switch | Start | Pause |

- **Options > Player Controls** changes the buttons; with Control Select on Gamepad it lists the button names of the controller
- The end-of-heat screens of competitions say "Press A to continue" while the controller was used last
- PlayStation and Switch controllers work through Steam Input or DS4Windows set to Xbox controller mode

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps2/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps2/after.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the level at the sides |

</div>

---

## Known limits

- The window size is set at startup with the resolution; the window cannot be resized while playing
- The game has no letterboxed cutscenes, so there is no cutscene border setting; replays keep the cameras of the game
- Button names are shown as words in the font of the game; the game has no button pictures

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, keeping the folders of the archive. The files belong beside `THawk2.exe`.
3. Launch the game. Change the settings in **Options > Plugins**, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

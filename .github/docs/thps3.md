<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps3/main.webp" width="760" alt="Tony Hawk's Pro Skater 3 at 16:9">

**Tony Hawk's Pro Skater 3 Fusion Fix** brings correct proportions, a HUD at the screen edges and a wider view to widescreen displays, and adds window modes, a frame rate limit and controller support.

[Website](https://thirteenag.github.io/wfp#thps3) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TonyHawksProSkater3.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - any size from 5:4 to 32:9. Wide screens show more at the sides, the height of the original picture stays. The desktop resolution is used by default, also with Windows display scaling above 100%
- **HUD** - the score and special meter sit at the left edge of the screen, the stance icon at the right edge; the timer, trick text, balance meter and goal messages stay in the middle. Nothing is stretched
- **Menus** - menus, level select, park editor and goal lists keep their 4:3 layout in the middle of the screen; on screens narrower than 4:3, such as 5:4, they fit the width. The level-select tapes are centred
- **Movies** - never cut off or stretched. They are 4:3 pictures, so wide screens show black bars at the sides
- **Window** - keeps exactly the chosen size at any Windows display scaling, also a size the monitor does not list. In window modes the game keeps running in the background and is not minimized when another window becomes active
- **Soundtrack** - the random song order works

---

## New Options

The game has a new page: **Options > Plugins > Tony Hawk's Pro Skater 3 Fusion Fix**, in the main menu. FusionFixHub and fusionfix.io change the same settings.

| Setting | Values | Default |
|---|---|---|
| Frame rate limit | 30–60 FPS. The game is made for 60 FPS, so higher rates are not offered | 60 |
| Field of view | 0.5–2.0; larger values widen the skating camera | 1.0 |
| HUD Aspect Ratio Constraint | Auto uses the whole screen width; 4:3, 16:9, 21:9, 32:9 or your own ratio keeps the HUD in a centred area | Auto |
| Window mode | Fullscreen, Windowed or Borderless; restart | Fullscreen |
| Skip intro | Skips the publisher and studio logos and the intro movie; restart | On |
| Resolution width and height | 0 uses the desktop resolution; any size works, also one the monitor does not list. In FusionFixHub or the `.cfg` file, after a restart | 0 |
| Confine cursor | Keeps the cursor inside the active game window. In FusionFixHub or the `.cfg` file | On |
| Check for updates | Asks for a newer version. Off makes no network request | Off |

Changes apply at once unless the table says restart.

**Presets**: Vanilla shows the logos and the intro movie, Recommended and Enhanced skip them. The intro can still be watched in **Options > Movies**.

The texts are in English, French, German, Italian and Spanish; Automatic uses English, **Text Language** in FusionFixHub selects another one.

---

## Controller

An Xbox controller works at once with a ready button layout, as the primary controller. **Options > Controller Config > Primary Controller** selects another one.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps3/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps3/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the hall at the sides |

</div>

### Options compared

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps3/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thps3/fov-15.webp" alt="Field of view: 1.5"> |

</div>

---

## Known limits

- The window size is set at startup with the resolution; the window cannot be resized while playing
- The game has no letterboxed cutscenes; the level previews use the same wider camera as the game
- Prompts use the PlayStation button names of the game; other controller icons are not available
- The pause menu has no Plugins entry; change settings in the Options of the main menu, in FusionFixHub or on fusionfix.io

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, keeping the folders of the archive. The files belong beside `Skate3.exe`.
3. Launch the game. Change the settings in **Options > Plugins**, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

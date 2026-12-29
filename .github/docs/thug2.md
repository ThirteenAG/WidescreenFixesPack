<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/main.webp" width="760" alt="Tony Hawk's Underground 2 at 16:9">

**Tony Hawk's Underground 2 Fusion Fix** brings correct proportions, a HUD at the screen edges and a wider view to widescreen displays, and adds cutscenes with their original framing, a mouse camera, window modes and controller support with button pictures.

[Website](https://thirteenag.github.io/wfp#thug2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TonyHawksUnderground2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - any size from 5:4 to 32:9. Wide screens show more at the sides, the height of the original picture stays. The desktop resolution is used by default, also with Windows display scaling above 100%
- **HUD** - the score panel with special meter and stance, the goal points, the phone icon and the chat lines sit at the left edge of the screen, the current goal with its key combo and points at the right edge; trick text, the clock, the balance meter and messages stay in the middle. Nothing is stretched
- **Menus** - menus, level and skater select and the pause menu keep their 4:3 layout in the middle of the screen, the button help bar spans the whole width; on screens narrower than 4:3, such as 5:4, menus and HUD fit the width
- **Movies** - keep their proportions
- **Window** - keeps exactly the chosen size at any Windows display scaling, also a size the monitor does not list. The window is not minimized when another window becomes active
- **Keyboard without the launcher** - an action without a key gets the default key of the launcher
- **Mouse** - turns the camera while skating
- **Controllers** - an Xbox controller works at once; existing assignments and bindings stay. Prompts show its buttons while it is in use and the keyboard keys again after a key press or mouse use
- **Soundtrack** - the random song order works

---

## New Options

The game has a new page: **Game settings > Plugins > Tony Hawk's Underground 2 Fusion Fix**, in the main menu and in the pause menu. FusionFixHub and fusionfix.io change the same settings.

| Setting | Values | Default |
|---|---|---|
| Field of view | 0.5–2.0; larger values widen the skating camera | 1.0 |
| HUD Aspect Ratio Constraint | Automatic uses the whole screen width; 4:3, 16:9, 21:9, 32:9 or your own ratio keeps the HUD in a centred area | Automatic |
| Cutscene borders | None, Top/bottom, Sides or Both | Both |
| Video aspect | Original keeps every clip inside the centred 4:3 frame, Fill fits it to the screen, so wider clips get more room | Fill |
| Frame rate limit | Can only lower the 60 FPS of the game; 0 removes the limit, -1 follows the refresh rate of the monitor | 60 |
| Window mode | Fullscreen, Windowed or Borderless; restart | Fullscreen |
| Skip intro | Skips the Intel, Dolby, Activision, Neversoft and Beenox logos and the intro movie; restart | On |
| Pause in background | Stops the game while another window is active, as in the original. Off keeps it running | On |
| Raw mouse input | The mouse turns the camera while skating, with its own sensitivity and vertical inversion | On, 1.0, Off |
| Gamepad camera speed, invert gamepad Y, vibration | For the controller | 1.0, Off, On |
| Gamepad icons | Automatic (Xbox), Xbox, PlayStation or Nintendo buttons in prompts | Automatic |
| Resolution width and height | 0 uses the desktop resolution; any size works, also one the monitor does not list. In FusionFixHub or the `.cfg` file, after a restart | 0 |
| Confine cursor | Keeps the cursor inside the active game window. In FusionFixHub or the `.cfg` file | On |
| Check for updates | Asks for a newer version. Off makes no network request | Off |

Changes apply at once unless the table says restart.

**Cutscene borders**: the story cutscenes and goal scenes show a wide picture between black bars.

- **Both** - keeps exactly that picture in the middle of the screen
- **Top/bottom** - uses the whole screen width between the bars
- **Sides** - uses the whole screen height, up to the shape of the picture
- **None** - fills the whole screen

Subtitles stay readable in every mode.

**Presets**: Vanilla shows the logos and the intro movie, keeps the movies in the 4:3 frame and gives cutscenes the screen width between their bars. Recommended and Enhanced skip the intro, fit the movies to the screen and keep the original cutscene picture. The logos and the intro can still be watched in **Options > Movies**.

The texts are in English, French, German, Italian and Spanish. Automatic follows the language of the game; **Text language** in FusionFixHub selects another one. With **Check for updates** on, a new version is announced under the Plugins list; FusionFixHub, when installed, opens after the game exits.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the street at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: None | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/borders-off.webp" alt="Cutscene borders: None"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thug2/fov-15.webp" alt="Field of view: 1.5"> |

</div>

---

## Known limits

- The window size is set at startup with the resolution; the window cannot be resized while playing
- On very wide screens the 3D backdrop of the level select ends at the left side, which stays black there

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, keeping the folders of the archive. The files belong beside `Game/THUG2.exe`.
3. Launch the game. Change the settings in **Game settings > Plugins**, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

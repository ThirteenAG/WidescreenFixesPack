<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thaw/main.webp" width="760" alt="Tony Hawk's American Wasteland at 16:9">

**Tony Hawk's American Wasteland Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, and field of view for widescreen displays.

[Website](https://thirteenag.github.io/wfp#thaw) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TonyHawksAmericanWasteland.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution and aspect ratio** - any size from 5:4 to 32:9. Wide screens show more at the sides. The original cut off the top and bottom of the picture and stretched the rest; the fix shows the whole picture. The desktop resolution is used by default, also with Windows display scaling above 100%
- **HUD** - the score panel sits at the left edge of the screen and the current goal at the right edge; trick text, the clock, the balance meter and messages stay in the middle. In HORSE and two-player split screen the panels and timers follow the area of each player. Nothing is stretched
- **Menus** - keep their 4:3 layout in the middle of the screen. On screens narrower than 4:3, such as 5:4, menus and HUD fit the width
- **Movies** - never cut off or stretched. They are 4:3 pictures, so wide screens show black bars at the sides
- **Window** - keeps the chosen size at any Windows display scaling, can be resized while playing and is not minimized when another window becomes active
- **Keyboard without the launcher** - an action without a key, such as Pause, gets the default key of the launcher (Enter pauses)
- **Mouse** - turns the camera while skating
- **Controllers** - an Xbox controller works at once; existing assignments stay. Button prompts switch between keys and controller buttons as you use each device
- **Soundtrack** - the random song order works

---

## New Options

The game has a new page: **Options > Plugins > Tony Hawk's American Wasteland Fusion Fix** in the main menu, **Game Options > Plugins** in the pause menu. **HUD Aspect Ratio Constraint** is also in **Display Options**. The description of the selected setting is shown above the help bar, with a notice when a restart is needed. fusionfix.io and FusionFixHub change the same settings.

| Setting | Values | Default |
|---|---|---|
| Resolution width and height | 0 = desktop resolution, or any size, including sizes the monitor doesn't list; FusionFixHub/settings file; restart | 0 |
| Window mode | Fullscreen, Windowed or Borderless; restart | Fullscreen |
| Skip intro | Skips the Aspyr and Activision logos and the intro movie at startup; restart | On |
| Video aspect | Original aspect or Fill | Fill |
| HUD Aspect Ratio Constraint | Automatic for the whole screen width, or 4:3, 16:9, 21:9, 32:9 or a custom ratio | Automatic |
| Cutscene borders | Off, Top and bottom, Sides or Both | Both |
| Pause in background | On stops the game while another window is active, as the original does; Off keeps it running | On |
| Field of view | 0.5–2.0; larger values widen the skating camera | 1.0 |
| Raw mouse input, mouse sensitivity, invert mouse Y | Mouse camera during gameplay | On, 1.0, Off |
| Gamepad camera speed, invert gamepad Y, vibration | For the right stick and the rumble | 1.0, Off, On |
| Gamepad icons | Automatic (Xbox), Xbox, PlayStation or Nintendo | Automatic |
| Check for updates | Off makes no network request | Off |
| Confine cursor | On keeps the cursor inside the active game window; FusionFixHub/settings file | On |
| Frame rate limit | Can only lower the 60 FPS of the game; 0 removes the limit, -1 follows the refresh rate of the monitor | 60 |

Changes apply at once unless the table says restart.

**Cutscene borders**: the story cutscenes show a wide picture between black bars.

- **Both** - keeps exactly that picture in the middle of the screen
- **Top and bottom** - uses the whole screen width between the bars
- **Sides** - uses the whole screen height, up to the shape of the picture
- **Off** - fills the whole screen

**Presets**: Vanilla shows the logos and the intro movie, keeps the movies in the 4:3 frame and gives cutscenes the screen width between their bars. Recommended and Enhanced skip the intro, fit the movies to the screen and keep the original cutscene picture. The logos and the intro can still be watched in **Options > Movies**.

The texts are in English, French, German, Italian and Spanish and follow the language of the game; **Text language** in FusionFixHub selects another one. With **Check for updates** on, a new version is announced on the Plugins page.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thaw/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thaw/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the street at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thaw/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thaw/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thaw/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thaw/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

---

## Known limits

- Turning **Pause in background** off while the game is already paused in the background takes effect when the game window is active again.

---

## Installation

1. Extract the archive into the game folder, keeping its folders; the files belong beside `Game/THAW.exe`.
2. Launch the game. The fix creates `Game/scripts/TonyHawksAmericanWasteland.FusionFix.cfg`.
3. Change the settings in the game, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

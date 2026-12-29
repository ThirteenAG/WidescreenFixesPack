<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/tod/main.webp" width="760" alt="Total Overdose at 16:9">

**Total Overdose Fusion Fix** brings the console versions' widescreen HUD to the PC game, keeps the menus and the HUD in their proportions at any aspect ratio, and adds window modes, a field of view setting, video framing, a frame rate limit and faster startup.

[Website](https://thirteenag.github.io/wfp#tod) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TotalOverdose.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - any resolution, by default that of the desktop; the resolution choices in the options of the game use it too. The resolution saved by the game is kept for when the fix is not in use
- **Aspect ratio** - correct from 4:3 to 32:9, with more view at the sides on wider screens
- **HUD** - the widescreen HUD of the console versions instead of the stretched 4:3 one: the radar, health and ammo sit at the screen edges in their correct proportions, also at 21:9 and 32:9. Messages in the middle stay centred, banners span the whole width
- **Menus** - menus, the pause and objectives screens and the title keep their 4:3 proportions in the middle of the screen; the bars and backgrounds across the menu still fill the screen. The mouse points at what it is drawn over
- **Raw mouse input** - keeps the sensitivity, wheel and buttons of the game
- **Display scaling** - the full resolution on scaled desktops

---

## New Options

The game has a new page: **Options > Plugins**, in the main menu and in the pause menu. Settings marked * apply after a restart, F1 shows the whole description of a setting. FusionFixHub and fusionfix.io change the same settings.

| Setting | What it does | Default |
|---|---|---|
| HUD Aspect Ratio Constraint | Auto keeps the HUD at the screen edges; a ratio such as 16:9 or 4:3 keeps it in a centred area | Auto |
| Field of view factor | 0.5–2.0 for the camera of the game, up to 150 degrees across | 1.0 |
| Video mode | Story videos as large as the screen allows (Fill) or inside the 4:3 frame of the game (Original). Both show the whole picture | Fill |
| Frame rate limit | 30–1000 FPS, the refresh rate of the monitor, or Unlimited | 60 FPS |
| Window mode | Fullscreen, Windowed at the chosen resolution, or Borderless over the whole monitor; restart | Fullscreen |
| Skip intro | Skips the SCi and Deadline logos and keeps the story intro; restart | On |
| Skip title screen | Goes to the main menu after the story intro; restart | On |
| Pause in background | In a window mode, the game pauses while another window is active | On |
| Confine cursor | Keeps the cursor inside the game window while the game is active | On |
| Controller buttons | Auto (Xbox), Xbox, PlayStation or Nintendo names | Auto |
| Check for updates | Shows a newer version in place of the version number in the main menu; FusionFixHub, when installed, opens when you close the game | Off |
| Resolution width / height | In the `.cfg` file and the text editor of FusionFixHub: 0 uses the desktop resolution | 0 |

**Presets**: Vanilla shows the startup logos and the title screen, plays videos in the 4:3 frame and leaves the frame rate unlimited. Recommended and Enhanced skip the logos and the title screen, fit videos to the screen and limit the game to 60 FPS. The HUD is on Auto in all of them; window mode and resolution stay as you set them.

The texts are in English, French, German, Italian and Spanish.

---

## Controller

An Xbox-style controller works without setup.

| Button | Action | Button | Action |
|---|---|---|---|
| Left stick | Move | Right stick | Look |
| RT | Fire | LT | Aim at the head |
| A | Jump, confirm in menus | B | Shootdodge, skip tutorial texts |
| X | Reload | Y | Use vehicles and objects |
| LB, RB | Switch weapons | Left stick click | Use the Loco Move |
| Right stick click | Horn | Back | Rewind |
| D-pad left, right | Choose the Loco Move | D-pad up, down | Forklift forks |
| Start | Pause | | |

- In the menus the D-pad or left stick moves, A confirms, B goes back and Y restores the defaults of a Controls page
- The Controls pages, the key hints of the menus and the tutorial texts name the buttons of the controller while it is in use

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/tod/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/tod/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the square at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/tod/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/tod/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view factor: 1.0 | Field of view factor: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/tod/fov-10.webp" alt="Field of view factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/tod/fov-15.webp" alt="Field of view factor: 1.5"> |

</div>

---

## Known limits

- The title picture and the menu pictures are 4:3 art and stay 4:3 in the middle of the screen.
- The fix supports the unprotected `TOD.exe` of the digital release (GOG); the SecuROM-protected disc `TOD.exe` is not supported.
- The controller follows the default key bindings, so rebinding keys moves controller buttons with them.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `TOD.exe`, preserving the folders in the archive.
3. Launch the game once to create `scripts/TotalOverdose.FusionFix.cfg` with every setting.
4. Configure the fix in Options > Plugins, in FusionFixHub or on fusionfix.io. Restart when an option requires it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

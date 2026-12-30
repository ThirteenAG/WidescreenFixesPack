<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/punisher/main.webp" width="760" alt="The Punisher at 16:9">

**The Punisher Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, field of view and video scaling for widescreen displays.

[Website](https://thirteenag.github.io/wfp#punisher) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ThePunisher.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Widescreen** - any resolution, with a corrected view for wide screens
- **HUD and subtitles** - keep their proportions and take up the same share of the screen at every resolution
- **Sniper scope** - round on every screen shape, with its dark surround up to the screen edges
- **Highlights** - leather, hair and metal show glossy highlights from the brightest nearby light, as on the PS2; the PC version never drew them
- **Menus and loading screens** - keep their proportions in a centred 4:3 area, with black bars at the sides on wider screens. In the pause menu the paused game stays visible at the sides
- **Cutscenes** - keep their original framing: bars above and below on narrower screens, at the sides on wider ones. With the borders off they fill the screen. The FOV multiplier doesn't change them
- **Mouse** - turns the view directly: the same movement gives the same angle at every frame rate. High polling rates don't slow the game down; the mouse sensitivity of the game still applies

---

## New Options

The game has a new page: **Options > Plugins > The Punisher Fusion Fix**. **Game Settings** also has **HUD Aspect Ratio Constraint**, **HUD Scale**, **Subtitle Scale**, **Crosshair Scale** and **FOV Multiplier**. A notice appears when an option needs a restart.

| Setting | Values | Default |
|---|---|---|
| Resolution width and height | 0 = desktop resolution, or a size, in FusionFixHub or the settings file; restart | 0 |
| HUD Aspect Ratio Constraint | Auto for full HUD width, or 4:3, 16:9, 21:9/custom up to 32:9; live | Auto |
| HUD scale | 0.50–1.25; 1.00 is the size at 640x480, at any resolution; live | 1.00 |
| Subtitle scale | 0.50–1.50; subtitles in play and in cutscenes, separate from the HUD; live | 1.00 |
| Crosshair scale | 0.50–1.25; the aiming reticle and the menu pointer, separate from the HUD; 1.00 is the size at 640x480; live | 1.00 |
| FOV multiplier | 0.5–2.0; larger values widen the view up to 150° horizontally; live | 1.0 |
| Modern Camera | On turns the view freely around the Punisher with the mouse or the right stick; Off uses the original camera; live | On |
| FPS limit | 30–1000, monitor refresh rate, or Unlimited; live | 60 |
| Video framing | Original aspect or Fill; live | Fill |
| Text language | Auto follows the Windows display language, or choose English, French, German, Italian or Spanish, in FusionFixHub or the settings file | Auto |
| Skip intro | On or Off; restart | On |
| Window mode | Fullscreen, Windowed or Borderless; applies at once (Borderless with a resolution other than the desktop's: restart) | Fullscreen |
| Pause when unfocused | On pauses while another window is active; live | On |
| Confine cursor | On keeps the cursor inside the active game window; live | On |
| Cutscene borders | Off, Letterbox, Pillarbox or Both; live | Both |
| Animated cutscene borders | On slides the borders like the original; Off shows them at once; live | On |
| Controller buttons | Auto (Xbox), Xbox, PlayStation or Nintendo button glyphs in prompts; live | Auto |
| Check for updates | Off makes no network request; live | Off |
| Anisotropic filtering | Off, 2x, 4x, 8x or 16x; sharper ground and walls at an angle; menus and text stay as they are; live | 16x |
| Multisampling | Off, 2x, 4x or 8x, limited to what the graphics card supports; smooths the edges of the 3D scene; live | 4x |
| PS2 colour levels | On uses the black and white levels of the PS2 version; Off keeps the lighter PC blacks; live | On |

### Presets

- **Vanilla** - shows the intro and uses the original letterbox and video framing. Modern Camera, anisotropic filtering, multisampling and PS2 colour levels are off
- **Recommended** - skips the intro, uses Modern Camera, Fill for videos, 16x filtering, 4x multisampling and PS2 colour levels
- **Enhanced** - as Recommended, with 8x multisampling

HUD, subtitle and crosshair scale are 1.00 in all presets. A preset and Restore Defaults on the Plugins page leave the added rows in Game Settings unchanged; **Restore Default Settings** of the game resets those.

- The videos are stored at 4:3. Fill enlarges the theatrical clip past its black edges; the whole picture and the titles stay visible
- Borderless uses the resolution of the desktop. A window as large as the desktop covers the screen, its frame lies outside
- With **Check for updates** on, a notice appears on the Plugins page when a newer version is available; FusionFixHub opens after the game exits when it is in the game folder

---

## Modern Camera

The view turns freely around the Punisher. He faces the way he walks and keeps his direction while he stands, so the camera can look at him from every side.

- As soon as he aims, fires, throws or dives he faces the crosshair, and for a moment after the last shot
- Holding people, interrogations, Slaughter Mode and cutscenes work as in the original
- With a controller he walks and runs in every direction of the left stick. When he walks to the side and the right stick is left alone, the view slowly turns after him, so a full circle can be walked with one stick
- The game's mouse sensitivity and Invert settings apply to the mouse and the right stick

---

## Controller

An Xbox-style controller works without setup, laid out like the console versions. PlayStation and Switch controllers work through Steam Input or DS4Windows.

| Button | Play | Menus |
|---|---|---|
| Left stick | Move | Select |
| Right stick | Look and aim | Cursor |
| RT / LT | Fire / alternate fire, throw | |
| A | Grab and use, continue | Accept |
| B | Quick kill | Back |
| X / Y | Reload / next weapon | Delete (X) |
| LB / RB | Crouch / jump and dodge | Previous / next page |
| Left / right stick click | Release held enemy / fine aim | |
| D-pad | Up: pick up weapon, down: Slaughter Mode, left: pistol, right: rifle | Select |
| Back / Start | Help / pause | Back |

- In cutscenes A shows the next shot and Start skips the cutscene
- Prompts, tutorials and menus show the buttons or keys of the device used last, with the button symbols of the console versions
- The controller layout doesn't follow changed key bindings

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/punisher/before.webp" alt="A stretched sniper scope"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/punisher/after.webp" alt="A round sniper scope"> |
| The sniper scope is stretched on a wide screen | The scope is round |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 16:9 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/punisher/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/punisher/hud-169.webp" alt="The HUD inside a centred area"> |

</div>

---

## Known limits

- The FOV multiplier also affects scripted gameplay cameras outside cutscenes. Portraits and other menu views keep their original framing
- Resizing the window with the mouse and Alt+Enter are not available; change Window Mode in the menu instead

---

## Installation

1. Extract the archive into the game folder, keeping its folders. `d3d8.dll` and `d3d8.ini` must stay together beside `pun.exe`.
2. Start the game. The setup launcher `punisher.exe` starts `pun.exe` to play.
3. Change the settings in the menus of the game, on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

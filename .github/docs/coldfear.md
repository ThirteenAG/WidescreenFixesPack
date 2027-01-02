<div align="center">



<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/main.webp" width="760" alt="Cold Fear at 16:9">



**Cold Fear Fusion Fix** brings correct proportions, a HUD at the screen edges and a wider view to widescreen displays, and adds cutscene borders, window modes and controller names. It works with the retail and the digital version.



[Website](https://thirteenag.github.io/wfp#coldfear) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ColdFear.FusionFix/dllmain.cpp)



</div>

---

## Fixes

- **Resolution** - the Screen Configuration of the game offers every resolution of the display instead of five. The choice applies after a restart, as in the game
- **HUD** - correct proportions, with the health bars and the weapon display at the screen edges
- **Aspect ratio** - wide screens show more at the sides; character shadows stay in place
- **Videos** - correct proportions on widescreen displays
- **Digital version** - replaces its own widescreen patch, which has a fixed 16:9 view and a stretched HUD
- **Mouse** - fast movements are no longer lost

**Stability, retail version**

- Alt+Tab no longer pauses and resets the game, and the cursor stays in the game window
- The frame rate follows 60 Hz and other refresh rates up to 120 FPS
- Crashes on missing objects and a picture error with modern drivers are fixed
- Shadows of objects outside the view are drawn
- The brightness and contrast bars of the Screen Configuration show their values

---

## New Options

Open **Settings > Plugins** in the main menu. The Widescreen page shows all seven settings together. Press **F1** (Y on a controller) on a setting to read its full description. FusionFixHub and fusionfix.io change the same settings.

- **Field of view** - widens the view further
- **HUD Aspect Ratio Constraint** - keeps the HUD at the screen edges or in a centred area such as 4:3, 16:9 or 21:9
- **Cutscene borders** - Letterbox shows the black bars above and below, Pillarbox bars at the sides with the cutscenes at their original 4:3, Both does both, Off fills the screen. **Animated cutscene borders** slides the bars in and out
- **Videos** - Original keeps the 4:3 picture; Fill enlarges the story movies past their black bars until the wide picture fits the screen, without cutting it
- **Window mode** - Fullscreen, a window at the chosen resolution, or Borderless at the desktop resolution. Windowed and Borderless switch at once, Fullscreen needs a restart
- **Frame rate limit** - the refresh rate of the monitor or a number of your choice, up to 120 FPS
- **Skip intro** - skips the publisher, Darkworks and RenderWare logos; the story movies stay
- **Skip press start** - goes from the title prompt straight to the main menu; the language and difficulty choices stay
- **Pause in background** - pauses the game while another window is active. A pause you started yourself stays
- **Confine cursor** - keeps the cursor inside the game window. On by default
- **Check for updates** - shows a notice in the main menu when a newer version is out
- **Resolution override** - a width and height set in FusionFixHub or on fusionfix.io replace the choice of the game
- **Menu language** - English, French, German, Italian or Spanish, in FusionFixHub. Automatic uses English; reopen Plugins after changing it

The presets **Vanilla**, **Recommended** and **Enhanced** change several settings at once.

---

## Controller

- **Retail version** - reads Xbox-compatible controllers through the included Xidi, with updated default controls. The Controls page of the game changes the buttons
- **Digital version** - keeps its own controller support
- **Names** - the Controls page names buttons and sticks (A, Right stick vertical) instead of numbers. **Controller Buttons** picks Xbox, PlayStation or Nintendo names
- **Menus** - in menus, the inventory and Yes/No questions the D-pad or left stick moves, A selects and B goes back

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the deck, the HUD at the screen edges |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/coldfear/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

---

## Known limits

- Resolution changes, and switching to or from Fullscreen, require a restart.
- The frame rate stays at 120 fps or below, the limit the game was made for.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/ColdFear.FusionFix.cfg`.
4. Optionally change the settings in the game's **Settings > Plugins**, in FusionFixHub, or on fusionfix.io. Restart the game when an option requires it.



> [!NOTE]
> The archive's ASI loader is `winmm.dll`, for both versions: the digital version ships its own `dinput8.dll` (its controller support), which must stay. Earlier versions of this fix installed the loader as `dinput8.dll`: on the retail version, delete that `dinput8.dll` when updating. Don't copy a `dinput8.dll` into the digital version.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

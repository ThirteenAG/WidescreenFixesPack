<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thematrixpathofneo/main.webp" width="760" alt="The Matrix: Path of Neo at 16:9">

**The Matrix: Path of Neo Fusion Fix** corrects resolution handling, aspect ratio and field of view for widescreen displays, keeps the HUD, menus, cutscenes and movies in proportion, adds window modes, a controller through Xidi, and skips the copyright screen.

[Website](https://thirteenag.github.io/wfp#thematrixpathofneo) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TheMatrixPathOfNeo.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - Renders at the desktop resolution until you pick another one. The game's own Resolution option (Options > Video) steps through your monitor's modes instead of its short list of old modes; the chosen one applies when the game restarts, as in the original.
- **Aspect ratio and field of view** - Wide screens show more at the sides; at 4:3 nothing changes.
- **HUD** - Health, Focus, the weapon and ammunition display and the allies' portraits sit in the top left corner of the screen, the operator's radio and the counters in the top right corner, without being stretched; the aiming reticle, prompts and subtitles stay in the middle.
- **Menus and 2D screens** - Menus, the copyright screen and the pause screen keep their 4:3 layout in the middle of the screen.
- **Cutscenes** - Realtime cutscenes can keep their original framing, including the game's 16:9 and approximately 2.35:1 pictures.
- **Movies** - The full-motion videos keep their proportions.
- **Mouse camera** - The mouse turns the camera directly: every movement counts, slow or fast, without the smoothing and the speed limit of the original. The game's own Mouse Sensitivity option still sets the speed.
- **Mirrors** - Mirrors keep their detail at high resolutions instead of showing large blocks.
- **Stability** - A crash that could happen right at start-up is fixed.
- **Display scaling** - The game stays sharp on scaled (high-DPI) desktops.

---

## New Options

The game has a new page: **Options > Plugins**, on the title screen and in the pause menu. A line at the top of the screen says when a change needs a restart. FusionFixHub and fusionfix.io can change the settings too, also while the game runs.

- **Window mode** - Fullscreen, Windowed or Borderless, then restart. Windowed gives a centred window whose picture area is exactly the chosen resolution; Borderless covers the monitor. Alt+Enter switches between fullscreen and the window.
- **HUD Aspect Ratio Constraint** - Auto puts the HUD in the screen corners. Choosing a ratio keeps it in a centred area of that shape. Applies at once.
- **Cutscene borders** - Letterbox adds top and bottom bars when the screen is narrower than the scene's original picture. Pillarbox adds side bars when the screen is wider. Both (default) preserves each scene's original framing, so a 2.35:1 scene still has top and bottom bars at 16:9. Off fills the screen. Applies at once.
- **Movie framing** - Original shows the movies whole inside the centred 4:3 frame of the game; Fill fits the whole movie to the screen. Nothing is cut off or stretched (Fill is the default). Applies at once.
- **Field of view** - A multiplier (0.5–2.0, default 1.0) on the gameplay camera, limited to 150 degrees horizontally; cutscenes and scripted cameras keep their own. Applies at once.
- **Skip intro** - On by default: the copyright screen at start-up is skipped. Needs a restart.
- **Pause in background** - On by default: in a window mode the game pauses while another window is active. Off keeps it running.
- **Confine cursor** - Keeps the mouse cursor inside the game window while the game is active.
- **Controller buttons** - Names the controller's buttons in Xbox, PlayStation or Nintendo style. Auto uses Xbox names. Applies at once.
- **Check for updates** - Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and shows a notice in the game's menus; FusionFixHub opens when you close the game.
- **Resolution width / height** - Set by the game's Resolution option, also in the cfg and FusionFixHub's text editor. 0 uses the desktop resolution.

**Presets**: Vanilla keeps the copyright screen, the cutscene bars of the game and the movies with black bars. Recommended and Enhanced skip the copyright screen, keep the original cutscene framing with bars at the sides on wider screens and fill the screen with the movies. Window, resolution and input settings stay as you set them.

The texts are in English, French, German, Italian and Spanish.

---

## Controller

An Xbox-compatible controller works through the included Xidi. While it is in use, the menus, notices, tutorial lessons and the Controls page name its buttons and sticks; keyboard or mouse input brings the key names back. In the menus the D-pad moves, B selects and X goes back.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thematrixpathofneo/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thematrixpathofneo/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the room at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thematrixpathofneo/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/thematrixpathofneo/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

---

## Known limits

- The game runs at 30 frames per second, as it always has. Its world moves 30 times a second, so a higher frame rate would only repeat pictures
- Borderless always uses the desktop resolution; the Resolution option applies to Fullscreen and Windowed
- The window can't be resized by dragging; pick the size in the options of the fix
- The game skips its startup logos itself; **Skip intro** removes the copyright screen

---

## Installation

1. Download the fix archive from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders in the archive.
3. Start the game once to create `scripts/TheMatrixPathOfNeo.FusionFix.cfg`.
4. Change settings under **Options > Plugins**, in FusionFixHub, or on fusionfix.io. Restart when an option requires it.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re0/main.webp" width="760" alt="Rebecca in front of the mansion">

**Resident Evil 0 Fusion Fix** adds movie framing, frame rate and window options, controller icons, door skipping, visual filter choices and Logitech RGB lighting, with a settings page inside the game.

[Website](https://thirteenag.github.io/wfp#re0) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvil0.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Noise filter at high resolutions** - The film grain, scanlines and rolling bar of the noise filter are drawn in screen pixels, so they shrank at 1440p and above. They are scaled by whole multiples of the screen height over 1080; 1080p and below look as before.
- **Combination lock dial** - The dial turns at its original speed at any frame rate. Above 120 FPS it turned very slowly or not at all, so the combination could not be entered.

---

## New Options

The game has a new page: **Options > Plugins > Resident Evil 0 Fusion Fix**. **F1** shows the whole help text. A notice appears when a change needs a restart.

- **Skip intro** - Go straight to the title without the logos. Save and load notices that only need OK close by themselves.
- **Skip title prompt** - Continue automatically past the opening Start Game prompt.
- **Confine cursor** - Keep the pointer inside the focused game window. Turning it off or changing focus releases it.
- **Movie framing** - Original shows movies inside the picture frame chosen by the game's Display option (Wide or Original). Fill uses the whole screen, so with Display set to Original a widescreen movie is no longer boxed in a 4:3 frame. Both keep the whole picture at its own shape, with black bars where needed. Changes apply during playback.
- **Mouse cursor** - Hide the mouse pointer, including the menus' own pointer, after an idle interval while the game is focused. Moving the mouse shows it again at the same place. The menus' pointer is also kept off the movies, where the game would otherwise draw it. 0 keeps the pointer visible.
- **Door animations** - Skip door transitions. Off by default; the Enhanced preset turns it on.
- **Resolutions** - The Video menu of the game lists every display size once, with its highest refresh rate, including sizes such as 1366x768 and up to 8K.
- **Window mode** - Choose Fullscreen, Windowed or Borderless. Changes require a restart. Windowed mode accepts any size saved in the game's settings, is sharp at high display scaling, and follows resolution changes made in the game's Video menu.
- **Color correction** - Optionally disable color correction.
- **Noise filter** - Optionally disable the noise filter's grain.
- **Fog** - Optionally disable fog in supported rendering passes; some fog effects may remain.
- **Depth of field** - The background and foreground blur the console versions show in cutscenes. The scenes place the game's own depth of field effect, but the PC version never switches it on. Off by default; the Enhanced preset turns it on.
- **Pause when unfocused** - Pause when another window has focus, or keep the game running in the background. This applies immediately.
- **Frame rate limit** - Applies when the game's Frame Rate option is Variable: Vanilla keeps the game's own limit of 120 FPS, Recommended and Enhanced follow the monitor refresh rate. A number of your choice or unlimited are also available. The 30 and 60 options and the movies keep their native timing.
- **Update notice** - Optionally check for a newer fix and read the notice in the native Options and Plugins menus. Disabled by default.
- **Menu language** - Choose the language of the fix's menu. Automatic follows the language the game runs in.
- **Classic key links** - Keyboard keys linked as in the original games: the attack and examine keys work as one key (attack while aiming, examine otherwise) and also confirm in menus, and the run key cancels in menus. Set the keys in the game's keyboard options, for example Space for attack and V for run. A key that is also the run or quick turn key isn't linked during play, so running never examines. Off by default; applies immediately.
- **Controller button icons** - Keep the native Xbox buttons with Auto or Xbox, or select PlayStation or Nintendo button glyphs. Changes apply immediately.
- **RGB lighting** - Support [Logitech G LIGHTSYNC RGB Lighting](https://www.logitechg.com/innovation/lightsync-rgb.html).

Frame rate, movie framing, cursor confinement, background pause, mouse cursor, classic key links and update checks apply while playing. Window mode, visual filters, depth of field, the skip options and RGB lighting need a restart. The presets are Vanilla, Recommended and Enhanced.

---

## Options compared

<div align="center">

| Movie framing: Original (Display: Original) | Movie framing: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re0/movie-original.webp" alt="Movie framing: Original (Display: Original)"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re0/movie-fill.webp" alt="Movie framing: Fill"> |

</div>

<div align="center">

| Controller button icons: Xbox | Controller button icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re0/icons-xbox.webp" alt="Controller button icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re0/icons-playstation.webp" alt="Controller button icons: PlayStation"> |

</div>

---

## Known limits

- There are no HUD Aspect Ratio Constraint and cutscene border settings: the game draws its pre-rendered backgrounds, characters, item and map screens and cutscenes inside its own 16:9 (Wide) or 4:3 (Original) frame and adds black bars on other screens, so nothing is stretched or cut off at any aspect ratio.

- The game uses fixed cameras over pre-rendered backgrounds, so there is no adjustable free-camera field of view.
- Above 120 FPS in Variable mode walking, turning, idle animation and the play-time clock keep their speed. The game's own 30 or 60 Frame Rate option gives the original timing everywhere, door transitions and other scripted sequences included.
- The controller illustration keeps its original Xbox labels; the button glyphs follow the selected icon family.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/ResidentEvil0.FusionFix.cfg`.
4. Open the game's **Options > Plugins > Resident Evil 0 Fusion Fix** page, or configure the fix in FusionFixHub. Restart when the menu shows a restart notice.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/callofcthulhu/main.webp" width="760" alt="Call of Cthulhu: Dark Corners of the Earth at 16:9">

**Call of Cthulhu: Dark Corners of the Earth Fusion Fix** gives the game a proper widescreen view, keeps menus, cutscenes and videos in proportion and adds window modes, a frame rate limit and an in-game settings page.

[Website](https://thirteenag.github.io/wfp#callofcthulhu) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/CallOfCthulhu.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **View** - wide screens show more at the sides, the height of the picture stays
- **Menus** - menus, the inventory, the journal and loading screens keep their 4:3 layout in the middle of the screen. Fades still cover the whole screen, and subtitle and tip panels span the full width
- **Cutscenes** - keep their 16:9 picture at any screen shape
- **Videos** - always shown complete and in their own proportions
- **Mouse** - the same movement always turns the view by the same angle. In the original it turned twice as far at 30 FPS as at 60
- **High resolutions** - menus and pictures are drawn correctly on screens wider than 3276 pixels
- **Crash fix** - no more crash at startup from the cursor of the heal menu
- **Display scaling** - the full resolution on scaled desktops

---

## New Options

The game has a new page: **Options > Plugins > Call of Cthulhu Fusion Fix**, on the title screen and in the pause menu. FusionFixHub and fusionfix.io change the same settings.

| Setting | Values | Default | Applies |
|---|---|---|---|
| Preset | Vanilla, Recommended, Enhanced | Recommended | with Apply preset |
| Window mode | Fullscreen, Windowed, Borderless | Fullscreen | after a restart |
| Field of view | 0.5–2.0 | 1.0 | while playing |
| Video framing | Original aspect, Fill | Fill | while playing |
| Cutscene borders | Off, Letterbox, Pillarbox, Both | Both | while playing |
| Frame rate limit | Unlimited, monitor refresh rate, 30–1000 FPS | 60 | while playing |
| Confine cursor | On, Off | On | while playing |
| Raw mouse input | On, Off | On | after a restart |
| Mouse sensitivity | 0.1–5.0 | 1.0 | while playing |
| Pause on focus loss | On, Off | On | while playing |
| Skip intro | On, Off | On | after a restart |
| Check for updates | On, Off | Off | while playing |

- **Field of view** - widens the normal view of the game, up to 150 degrees across
- **Cutscene borders** - Both keeps the 16:9 picture at every screen shape; Letterbox only adds bars above and below, Pillarbox only at the sides; Off removes the bars and shows the wider view of the game
- **Video framing** - Original shows videos inside the centred 4:3 frame, Fill fits them to the screen; a 4:3 video looks the same in both
- **Window mode** - a window has exactly the chosen resolution, Borderless uses that of the monitor
- **Frame rate limit** - without it the game runs at hundreds of frames per second
- **Skip intro** - skips the startup logo and legal videos
- **Check for updates** - shows a newer version in the help line of the page

### Presets

| Preset | Intro | Cutscene borders | Videos | Frame rate |
|---|---|---|---|---|
| Vanilla | Shown | Letterbox | Original aspect | Unlimited |
| Recommended (default), Enhanced | Skipped | Both | Fill | 60 FPS |

The field of view is 1.0 in every preset.

The texts are in English, French, German, Italian and Spanish; Automatic uses English, **Text Language** in FusionFixHub picks another one.

---

## Controller

An XInput controller works at once, and the keyboard and mouse keep working alongside it. It presses the default keys of the game: if you change a key in Key Configuration, make the matching change in `Engine/Xidi.ini`.

| Control | Action |
|---|---|
| Left stick | Move |
| Right stick | Look |
| RT / LT | Fire / Aim |
| A | Action |
| B | Crouch |
| X | Reload |
| Y | Jump |
| LB / RB | Lean left / right |
| Left stick click | Sneak |
| Right stick click | Hide or show weapon |
| D-pad up / down | Inventory / Quick heal |
| D-pad left | Look strafe |
| Back | Skip scene |
| Start | Menu |

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/callofcthulhu/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/callofcthulhu/main.webp" alt="With the fix"> |
| The original picture, stretched to 16:9 | Correct proportions, more of the road at the sides |

</div>

### Options compared

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/callofcthulhu/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/callofcthulhu/fov-15.webp" alt="Field of view: 1.5"> |

</div>

---

## Known limits

- The game has no on-screen HUD in play (no health, ammunition or map display); subtitles and messages stay centred, so there is no HUD setting.
- Button prompts and the Key Configuration menu name keyboard keys and mouse buttons.
- Aiming, scripted views, camera effects and transitions keep their original framing; the field of view setting changes the normal view.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game's installation folder, preserving its directory structure. The included files belong under `Engine`.
3. Launch the game once to create `Engine/scripts/CallOfCthulhu.FusionFix.cfg`.
4. Configure the fix in the game (Options > Plugins), on fusionfix.io or in FusionFixHub.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

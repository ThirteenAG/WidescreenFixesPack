<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/main.webp" width="760" alt="Local co-op: both players use the whole screen">

**Resident Evil Revelations 2 Fusion Fix** adds ultrawide and fullscreen split-screen support, lists every display resolution, and fixes stuck controls before the episode 4 final boss.

[Website](https://thirteenag.github.io/wfp#rerev2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvilRevelations2.FusionFix/)

</div>

---

## Fixes

- **Performance** - The game's window thread no longer keeps a whole processor core busy. This lowers the processor load, and on processors with few cores it reduces stutter and frame rate drops.
- **Mouse** - Looking and aiming follow the mouse exactly. The game averages mouse movement over 30 frames, so the camera turned too far or not far enough when the speed of the mouse changed, and needed several frames to follow it.
- **Resolution list** - Every display mode of the monitor, including widths the game leaves out, such as 1366x768; screens narrower than 16:9 get a 16:9 picture.
- **Display recovery** - If Direct3D temporarily loses the device during a display change, the game retries the reset once the device is ready.
- **Ultrawide** - The game renders at the screen's own aspect with the same vertical view (Hor+). Menus and other 2D screens keep their 16:9 shape in the middle of the screen. Fades on the title and episode screens cover the whole width.
- **HUD** - Item pickup notices follow the left edge of the HUD area. Equipment, objectives and the minimap follow its right edge. Markers on items, enemies and partners stay on their targets. Fades and damage overlays cover the whole screen.
- **Cutscenes** - On screens wider than 16:9 in-engine cutscenes keep their original 16:9 framing with black bars at the sides (can be turned off).
- **Movies** - Shown whole at their own 16:9 shape, with black bars where the screen is wider or narrower; nothing is cut off or stretched.
- **Local co-op** - Each player gets half of the screen, top and bottom or side by side.
- **Film grain** - Keeps its size at high resolutions.
- **Frame rate** - The **VARIABLE** frame rate option is capped at the chosen limit instead of 120; the fixed 30 and 60 choices keep their limits.
- **Startup** - With **Skip intro** on, the logos are skipped, and so are the notices on the way to the main menu that only offer OK: the autosave notice and the message that the RESIDENT EVIL.NET service is not available. Choices, save handling and the online sign-in itself are kept.
- **Episode 4** - Fixes controls getting stuck before the final boss battle in episode 4.

---

## New Options

The game has a new page: **Options > Plugins > Resident Evil Revelations 2 Fusion Fix**, the last row of the Options list. **Details** shows the whole help text. A notice appears when a change needs a restart.

| Setting | Values | Default |
|---|---|---|
| Field of view | 0.5–2.0 for both characters, including while aiming, running and playing in split screen. Scripted views and cutscenes keep their original framing. Live | 1.0 |
| Controller icons | Auto (Xbox), Xbox, PlayStation or Nintendo button symbols; live | Auto |
| Cutscene borders | Off or Pillarbox (16:9 framing on wider screens); live | Pillarbox |
| HUD Aspect Ratio Constraint | Auto for the whole screen width, or 4:3, 16:9, 21:9, 32:9 or another ratio to keep the HUD in a centred area; live | Auto |
| Frame rate limit | Unlimited, the game window's monitor refresh rate, or 1–1000 FPS for the game's VARIABLE option. Live | 120 FPS |
| Window mode | Windowed or Borderless when the game's own Full Screen option is off; restart | Borderless |
| Pause when unfocused | On pauses in the background; off keeps the game running in windowed modes; live | On |
| Confine cursor | Keeps the cursor inside the game window while it is active; live | On |
| Follow camera | With a controller, the camera turns along while you walk to the side, so you can go around a corner or in a circle with the left stick alone. Moving the camera yourself takes over at once; aiming, scenes and the mouse are not affected; live | On |
| Raw mouse input | Reads the mouse directly for looking and aiming, so slow movements and mice with a high polling rate lose nothing; restart | On |
| Mouse smoothing | On averages mouse movement over 30 frames, as the original game does; off turns the camera exactly with the mouse; live | Off |
| Mouse sensitivity | 0.1–5.0, multiplies the mouse speed set in the game's own options; live | 1.0 |
| Skip intro | Skips the logos and the OK-only startup notices; restart | On |
| Skip title prompt | Continues past the first press-start prompt; restart | On |
| Split screen layout | Top and bottom or Side by side give each player half of the screen in local co-op; Original keeps the game's two smaller staggered views; applies during local co-op | Top and bottom |
| Swap co-op views | Swaps the two players' views; applies during local co-op | Off |
| Hide damage overlay | Hides the low-health overlay; live | Off |
| Preload shaders | On prepares all shaders of a level while it loads. This reduces short freezes when something appears for the first time, mainly on processors with few cores. The first loading of each level after starting the game takes up to a minute longer; applies from the next level load | Off |
| Hide film grain | Hides the film grain and its vignette; restart | Off |
| Title logo | The title screen's logo: by language, Biohazard or one of the Resident Evil logos; restart | By language |
| Logitech RGB lighting | Shows both players' health on supported Logitech keyboards; restart | On |
| Check for updates | Off makes no network request; live | Off |

Vanilla shows the logos, startup notices and title prompt and cutscenes without side bars, keeps the original mouse smoothing and leaves the camera where it points; Recommended skips the startup screens, adds the cutscene side bars, turns the mouse smoothing off and the camera along with a walking player. Texts are available in English, French, German, Italian and Spanish.

With **Check for updates** on, the Plugins list shows a notice when a newer version is available; FusionFixHub opens after the game exits when it is installed in the game folder.

The game supports Xbox controllers natively; the fix leaves its controller input as it is. PlayStation and other controllers work through Steam Input or DS4Windows.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/main.webp" alt="With the fix"> |
| Local co-op in two small, staggered views | Each player gets half of the screen |

</div>

### Options compared

<div align="center">

| Split screen layout: Original | Split screen layout: Top and bottom |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/split-original.webp" alt="Split screen layout: Original"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/split-top.webp" alt="Split screen layout: Top and bottom"> |

</div>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/split-side.webp" width="560" alt="Two views side by side">

Split screen layout: Side by side

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Title logo: Biohazard | Title logo: Resident Evil |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/logo-biohazard.webp" alt="Title logo: Biohazard"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/logo-residentevil.webp" alt="Title logo: Resident Evil"> |

</div>

<div align="center">

| Controller icons: Xbox | Controller icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/icons-xbox.webp" alt="Controller icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rerev2/icons-playstation.webp" alt="Controller icons: PlayStation"> |

</div>

---

## Known limits

- The game's own Full Screen option uses exclusive full screen; window sizes follow the game's resolution list.
- **Fast Mouse** in the game's own options also applies to the fix's mouse input; turn it off there for movement without acceleration.

---

## Installation

1. Extract the archive into the game folder, beside `rerev2.exe`, keeping its folders.
2. Start the game. Change the settings in its Options, on fusionfix.io or in FusionFixHub. The fix creates `scripts/ResidentEvilRevelations2.FusionFix.cfg` on its first start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

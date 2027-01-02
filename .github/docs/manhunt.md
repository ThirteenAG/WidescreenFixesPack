<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/main.webp" width="760" alt="Manhunt at 16:9">

**Manhunt Fusion Fix** brings the game to any aspect ratio with the HUD, menus and videos in shape, and adds controller support, window modes, a frame rate limit and settings inside the game.

[Website](https://thirteenag.github.io/wfp#manhunt) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Manhunt.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Widescreen** - the picture keeps its original height and gets wider with the screen. Screens narrower than 4:3 see more above and below. The "Ratio" option of the game, a squeeze for TVs, no longer changes the camera
- **HUD** - keeps its shape and sits at the screen edges: the radar at the left, player status, health, stamina, inventory and timer at the right
- **Menus and loading screens** - keep their 4:3 design in the middle of the screen. The menu cursor moves at the same speed in both directions and stays over what it points at
- **Screen effects** - noise, scanlines and tints cover the whole screen; lock-on, light glows, blood and halos keep their shape; the sniper scope gets black sides
- **Windowed mode** - at desktop resolution the picture fills the monitor and the taskbar stays behind the game
- **Videos** - shown whole at 4:3
- **Resolution** - the startup dialog lists every fullscreen mode and starts with the desktop resolution. Fullscreen uses the highest refresh rate of the monitor instead of the lowest
- **Controller** - XInput controllers work in the game, with button pictures in menus, hints and tutorials. The prompts follow the device used last, and your keyboard and mouse assignments stay. The right stick keeps its directions after looking up or down.
- **Save folder** - the folder in Documents for saves and settings is found even if its name isn't set up yet

---

## New Options

The game has a new page: **Settings > Plugins > Manhunt Fusion Fix**. Field of View and HUD Aspect Ratio Constraint are also under **Settings > Video**. Default Settings of the game resets the options of the fix too.

| Option | Values | Default |
|---|---|---|
| Field of view | 0.5 to 2.0, at most 150 degrees across. Cutscenes, zoomed views and menus keep their own | 1.0 |
| HUD Aspect Ratio Constraint | Auto (whole screen width), 4:3, 16:9, 21:9, 32:9 or any width:height | Auto |
| Cutscene borders | Both keeps the original 4:3 shot, Letterbox and Pillarbox only the named borders, Off fills the screen. The REC and time overlays stay inside the picture | Both |
| Window mode | Fullscreen, Windowed at the resolution of the startup dialog, or Borderless | Fullscreen |
| Frame rate limit | Refresh rate, 30 to 200, or the game's own (200) | 60 |
| Skip intro | Skips the wait on the legal screen and the opening logo video | On |
| Controller layout | Modern or Original, your saved controller assignments | Modern |
| Controller buttons | Auto (Xbox), Xbox, PlayStation, Nintendo | Auto |
| Controller camera speed | 0.1 to 5.0, with Modern | 1.0 |
| Vibration | On or off | On |
| Raw mouse input | Takes the movement straight from the mouse. Sensitivity and Invert Y of the game stay | On |
| Confine cursor | Keeps the cursor inside the window until you switch away or move the window | On |
| Pause when unfocused | Off keeps the game running in the background, in Windowed and Borderless | On |
| Check for updates | A notice in Settings names a new version | Off |

Window mode and Skip intro need a restart. **Presets**: Vanilla keeps the original borders, frame rate, mouse input and intro; Recommended and Enhanced use the defaults above. Window mode and Confine cursor stay as you set them. The texts of the fix are in English, French, German, Italian and Spanish.

<details>
<summary>Buttons of the Modern controller layout</summary>

| Button | Action |
|---|---|
| Left stick, right stick | Move, look |
| RT, LT | Attack, aim |
| A, B | Use, sneak |
| X, Y | Reload, swap inventory |
| LS, RS | Run, look back |
| LB, RB | Peek |
| D-pad up, down | Cycle inventory |
| Back, Start | Change view, pause |

In menus the left stick or D-pad moves, A confirms and B goes back. Save and load messages use the same buttons with both controller layouts.

</details>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/main.webp" alt="With the fix"> |
| 16:9: the radar and the picture are stretched | The radar is round and the view is wider |

</div>

### Options compared

<div align="center">

| Cutscene Borders: Off | Cutscene Borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/borders-off.webp" alt="The cutscene across the whole screen"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/borders-both.webp" alt="The original picture with bars"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

<div align="center">

| Field of View: 1.0 | Field of View: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/fov-10.webp" alt="Field of View 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/manhunt/fov-15.webp" alt="Field of View 1.5"> |

</div>

---

## Known limits

- Resolution and window mode are set at startup; Alt+Enter doesn't switch modes
- The game never runs faster than its own 200 fps
- Tutorial boxes wrap again when the input device changes; scrolling and typewriter texts keep their layout until the next message. Modified tutorial texts keep their original wording
- If Plugins is missing in the menu with your executable, change the settings in FusionFixHub

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside `manhunt.exe`, keeping the folders of the archive.
3. Launch the game. Change the settings under **Settings > Plugins**, on fusionfix.io or in FusionFixHub. The fix creates `scripts/Manhunt.FusionFix.cfg` on its first start.
4. Optional: extract **Manhunt.WidescreenFrontend** from this release too, for widescreen menu backgrounds.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `dinput8.dll` that comes with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="dinput8=n,b"
```

In Steam, open the properties of the game and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="dinput8=n,b" %command%`.

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `dinput8` and check that the list shows it with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/manhunt)** - raindrops on the camera while it rains in Manhunt.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/manhunt)

</div>

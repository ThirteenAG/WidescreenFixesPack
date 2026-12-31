<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/da4/main.webp" width="760" alt="Deer Avenger 4 at 16:9">

**Deer Avenger 4 Fusion Fix** corrects the picture on widescreen displays and adds controller support, window modes, a frame rate limit and settings inside the game.

[Website](https://thirteenag.github.io/wfp#da4) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/DeerAvenger4.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Widescreen** - the cave and the hunting levels keep their proportions and show more at the sides, also after the window is resized
- **HUD** - keeps its proportions and sits at the screen edges
- **Screens** - loading pictures, the pause menu and the dialogs of the cave keep their 4:3 design in the middle of the screen
- **Movies** - full-screen movies keep their 4:3 shape and their colours in windowed modes, with black bars at the sides on wider screens
- **Large windows** - windows wider than 2048 pixels render normally
- **Launcher** - stays readable at high display scaling and lists 32-bit display modes, so the game starts on systems that no longer offer 16-bit modes
- **Controller** - Xbox and other XInput controllers work in the launcher, the cave, the menus and the hunt

---

## New Options

The launcher has a **Plugins** button, and the pause menu has a **Plugins** entry between Retire to Cave and Exit Game. In the pause menu, scroll the mouse wheel to move, left-click to select and right-click to go back.

- **Gameplay Field of View** - 0.5 to 2.0, in the hunting levels. Aiming, scripted views and the cave keep their own framing
- **HUD Aspect Ratio Constraint** - Automatic uses the full screen width, a ratio keeps the HUD inside a centred area of that shape
- **Window Mode** - Fullscreen, Windowed or Borderless, after a restart. The window starts at the selected resolution, can be resized, and the game keeps drawing meanwhile. Windowed modes need support from the graphics adapter. A window larger than the desktop extends beyond the screen
- **Frame Rate Limit** - Monitor refresh rate (default), 30 to 1000 or Unlimited. The speed of the game is the same at any limit
- **Skip Intro** - skips the startup logos and the intro movie; later movies stay. On in the Recommended and Enhanced presets
- **Confine Cursor** - keeps the pointer inside the game window until the game loses focus
- **Pause on Focus Loss** - off keeps the game running while another window is active; the sound stays muted until you return
- **Check for Updates** - off by default. On checks once for a newer release and shows a notice in Plugins

The texts of the fix are in English, French, German, Italian and Spanish. The game is English only, so Automatic uses English; choose another Text Language in FusionFixHub.

---

## Controller

| Place | Buttons |
|---|---|
| Launcher | D-pad or left stick moves between boxes and buttons (LB and RB too) and changes the selected entry, A presses a button or opens a list, B closes a list or a dialog, Start plays |
| Plugins dialog | D-pad moves and changes, A confirms, B goes back |
| Cave | Left stick walks, A is Enter and Yes, B is No, X, Y and RB pick weapons, accessories and scopes at the gun cabinet, Start asks to exit |
| Menus | D-pad or stick moves, A selects, B and Start go back |

<details>
<summary>Buttons in the hunt</summary>

| Button | Action |
|---|---|
| Left stick, LS | Move, walk |
| Right stick | Look |
| RT, LT | Fire, scope |
| X, Y | Reload, arm or holster |
| A, B | Enter, hide (F5) |
| RS | Switch the tracker (F6) |
| LB, RB | Throw a lure (F7), call (F8) |
| D-pad left, up, right, down | Fart (F1, F2, F3, F4) |
| Start, Back | Menu |

</details>

The layouts are in `Xidi.ini`.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/da4/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/da4/main.webp" alt="With the fix"> |
| 16:9: the picture is stretched | Correct proportions and more of the forest at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/da4/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/da4/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

<div align="center">

| Field of View: 1.0 | Field of View: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/da4/fov-10.webp" alt="Field of View 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/da4/fov-15.webp" alt="Field of View 1.5"> |

</div>

---

## Known limits

- Exhibition previews keep their own framing; the scope keeps its round shape in the middle of the screen with black sides
- Some rendering issues of the game remain visible in widescreen
- The key prompts of the game ([Y] [N], [ENTER], the F1-F8 toolbar) are part of its artwork and keep showing the keys
- Accents in the added menu texts are simplified to match the font of the game
- In Fullscreen the game waits for the monitor after every frame, so the frame rate can't go above the refresh rate. Windowed and Borderless have no such cap

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders of the archive.
3. Launch the game. Change the settings under **Plugins** in the launcher or the pause menu, on fusionfix.io or in FusionFixHub. The fix creates `scripts/DeerAvenger4.FusionFix.cfg` on its first start.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `ddraw.dll` and `dinput.dll` that come with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="ddraw,dinput=n,b"
```

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `ddraw` and `dinput` and check that the list shows both with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/lanoire/main.webp" width="760" alt="L.A. Noire">

**L.A. Noire Fusion Fix** makes the view follow the mouse directly, can show what the detective will say during an interview, and skips the logo movie, the legal screen and, if you like, the main menu.

[Website](https://thirteenag.github.io/wfp#lanoire) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/LANoire.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Mouse** - walking, driving and aiming follow the mouse directly: the view turns in the frame the mouse moves, and quick movements are no longer cut off
- **High polling rates** - no mouse movement is lost
- **Windowed mode** - Windows 11 no longer rounds the corners of the picture

The sensitivity and the inverted axis in the game's options keep working. Examining objects and the controller are unchanged.

---

## New Options

- **Interrogation Lines** - shows the detective's opening line beside Truth, Doubt and Lie, in the language of the game. Lie shows the accusation before you choose the evidence. A line that can't be previewed keeps its usual label. Off by default; needs a restart
- **Mouse Sensitivity** - multiplies the mouse speed set in the game's options, for looking and aiming (0.1 to 5.0). Applies right away
- **Skip Intro** - starts at the loading screen, past the logo movie and the legal screen. On by default; needs a restart
- **Skip Menu** - continues from your latest save right away. Without a save, the main menu shows so you can start a new game; opened later from the pause menu, it shows as usual. Off by default; needs a restart
- **Presets** - Vanilla shows the logo movie and the legal screen, Recommended and Enhanced skip them. Only Enhanced skips the main menu and turns on interrogation lines

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/lanoire/interrogation.webp" width="760" alt="An interview with the detective's lines beside Truth, Doubt and Lie">

Interrogation Lines on

</div>

The texts of the fix are in English, French, German, Italian and Spanish.

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside `LANoire.exe`, keeping the folders of the archive.
3. Launch the game. Change the settings on fusionfix.io or in FusionFixHub. The fix creates `plugins\LANoire.FusionFix.cfg` on its first start.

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

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/lanoire)** - raindrops on the camera while it rains in L.A. Noire.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/lanoire)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rain-droplets/lanoire.webp" width="760" alt="L.A. Noire with Fusion Rain Droplets">

</div>

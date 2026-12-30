<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/watchdogs2/main.webp" width="760" alt="Watch Dogs 2">

**Watch Dogs 2 Fusion Fix** removes the flicker of the sky, shows movies in their real colours, smooths the frame pacing and vehicle wheels, and skips the logo movies and the legal screen at startup.

[Website](https://thirteenag.github.io/wfp#watchdogs2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/WatchDogs2.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Windowed mode** - Windows 11 keeps the corners square. At desktop resolution the picture fills the monitor, with the title bar off screen and the taskbar behind the game.
- **Sky flicker** - the sky and the distant haze no longer darken for single frames on NVIDIA graphics cards
- **Movie colours** - logo movies, the menu background, full-screen movies and the screens in the city show the colours they were made with. They had too much contrast
- **Frame pacing** - the frame limit in the display menu keeps an even pace and uses less of the processor
- **Vehicle wheels** - wheels spin and steer smoothly at the frame rate of the game, not 30 times a second. Driving is unchanged
- **Startup without Ubisoft services** - the game starts without the "game services are not available" error when the Ubisoft services can't be reached

---

## New Options

- **Anisotropic Filtering** - keeps textures sharper at an angle. 16x by default; 4x, 8x and 16x raise the minimum on surfaces that already use anisotropic filtering, Game keeps the original. Needs a restart
- **Skip Intro** - starts without the Ubisoft and NVIDIA logo movies and the legal screen; the main menu comes up in seconds. On by default; needs a restart
- **Skip Menu** - continues the last save right away. Without a save, the main menu is shown. Off by default; needs a restart
- **Presets** - Vanilla shows the logo movies and the legal screen, Recommended and Enhanced skip them. Only Enhanced continues the last save without the main menu

The texts of the fix are in English, French, German, Italian and Spanish.

---

## Known limits

- The fix starts the game without EasyAntiCheat, which otherwise stops it from starting with plugins. Online play needs EasyAntiCheat, so it is not available with the fix installed.

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside the `bin` folder, keeping the folders of the archive.
3. Launch the game as usual; `-eac_launcher` is not needed in the launch options. Change the settings on fusionfix.io or in FusionFixHub. The fix creates `bin\plugins\WatchDogs2.FusionFix.cfg` on its first start.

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

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/watchdogs2)** - raindrops on the camera while it rains in Watch Dogs 2.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/watchdogs2)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rain-droplets/watchdogs2.webp" width="760" alt="Watch Dogs 2 with Fusion Rain Droplets">

</div>

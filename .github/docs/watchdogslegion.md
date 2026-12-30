<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/watchdogslegion/main.webp" width="760" alt="Watch Dogs: Legion">

**Watch Dogs: Legion Fusion Fix** skips the logo movies and the photosensitivity warning at startup, and can continue the last save without stopping at the main menu.

[Website](https://thirteenag.github.io/wfp#watchdogslegion) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/WatchDogsLegion.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Windowed mode** - Windows 11 keeps the corners square. At desktop resolution the picture fills the monitor, with the title bar off screen and the taskbar behind the game.

## New Options

- **Skip Intro** - starts without the Ubisoft and NVIDIA logo movies and the photosensitivity warning. The notice that the game is a work of fiction stays while the game signs in to Ubisoft Connect. On by default; needs a restart
- **Skip Menu** - opens the campaign and continues the last save right away. Without a save, the campaign menu is shown, with New Game. Off by default; needs a restart
- **Presets** - Vanilla shows the logo movies and the warning, Recommended and Enhanced skip them. Only Enhanced continues the last save without the main menu

Both options work with the DirectX 12 and the DirectX 11 version of the game. The texts of the fix are in English, French, German, Italian and Spanish.

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside the `bin` folder, keeping the folders of the archive.
3. Launch the game. Change the settings on fusionfix.io or in FusionFixHub. The fix creates `bin\plugins\WatchDogsLegion.FusionFix.cfg` on its first start.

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

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/watchdogslegion)** - raindrops on the camera while it rains in Watch Dogs: Legion.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/watchdogslegion)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rain-droplets/watchdogslegion.webp" width="760" alt="Watch Dogs: Legion with Fusion Rain Droplets">

</div>

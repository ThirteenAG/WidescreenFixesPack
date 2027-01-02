<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/main.webp" width="760" alt="Splinter Cell: Chaos Theory at 16:9">

**Splinter Cell: Chaos Theory Fusion Fix** corrects widescreen scaling and field of view, adds raw mouse input and controller support, and restores EAX audio through DSOAL.

[Website](https://thirteenag.github.io/wfp#scct) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCellChaosTheory.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Aspect ratio and HUD** - correct proportions on wide screens. Open interaction lists move with the HUD when you change its constraint.
- **Window modes** - the game always forced fullscreen at startup. Fullscreen, windowed and borderless work now, sharp on scaled desktops. Alt+Enter switches between fullscreen and the window mode. At desktop resolution the taskbar stays behind the game.
- **EAX** - works again through [DSOAL](https://github.com/kcat/dsoal)
- **Saved settings** - no longer reset on each launch
- **High frame rates** - camera hit, tilt and shake effects, ledge grabs while falling, cloth and animated textures keep their normal speed above 60 FPS

---

## New Options

The game has a new page: **Settings > Plugins**, in English, French, German, Italian and Spanish. **F1** shows the whole description of a setting. **Window Mode** is on the Display page, below Resolution.

### Picture

- **Resolution** - in the menu of the game, in FusionFixHub or on fusionfix.io
- **HUD Aspect Ratio Constraint** - Auto keeps the HUD at the screen edges, a ratio keeps it in a centred area
- **Field of view** - widens the normal following camera, up to 150 degrees across. 1.0 keeps the intended framing
- **Video Framing** - Original shows the whole video in the centred 4:3 frame of the game, Fill (default) fits it to the screen. Nothing is cut off or stretched
- **Frame rate limit** - 30–1000 FPS, Unlimited or Monitor. 60 FPS by default

### Graphics and lighting

- **Shadows** - higher shadow resolution, or hard shadows with sharp edges and the usual darkness (Shader Model 2.0 and 3.0)
- **Goggles Light Color** - gives Sam's goggle and suit lights one of the Ops Suit Light colors from Blacklist: Classic Green, Topaz, Voron Red, Navy, Pink, Violet, White, Gold, Amber or Ghost Blue. Original keeps the game's own lights. Needs a restart
- **Suit indicators** - Blacklist-style indicators that respond to how visible you are
- **RGB lighting** - for [Logitech G LIGHTSYNC](https://www.logitechg.com/innovation/lightsync-rgb.html) devices

### Mouse and window

- **Raw Mouse Input** - with its own sensitivity multiplier. **Raw Mouse Data** ignores the mouse speed and acceleration of Windows
- **Mouse camera** - the camera stops when the mouse stops, and the same mouse movement always turns it by the same angle
- **Confine Cursor** - keeps the cursor inside the window of the game
- **Pause on Focus Loss** - pauses the game while another window is active. Off keeps a windowed game running

### Game

- **Skip intro** - skips the startup intros
- **Loading prompt** - the mission starts by itself when it has finished loading (on by default)
- **Save location** - keeps profiles and saves in Documents\My Games\Splinter Cell Chaos Theory or in the Save folder of the game instead of the hidden ProgramData folder. Existing profiles are not moved; copy them from ProgramData\Ubisoft\Tom Clancy's Splinter Cell Chaos Theory\Profiles to keep playing them
- **Steam overlay** - off by default. Turn it on to start the Steam overlay when the game runs from Steam; on some PCs it lowers the frame rate
- **Check for Updates** - off by default. On shows a page in the game when a newer version is available

The presets Vanilla, Recommended (default) and Enhanced change several settings at once.

---

## Controller

Controllers work through [Xidi](https://github.com/ThirteenAG/Xidi).

- Loading screen tips and co-op training messages name the buttons and sticks of the controller while you use it, in every language
- **Gamepad Icons** - Xbox, PlayStation or Nintendo names on the Joystick page of the Controls menu. Auto uses Xbox
- The D-pad moves through the interaction list and the quick inventory while they are open, instead of switching vision modes
- Vibration can be turned off. Camera sensitivity and inversion are in the Joystick options of the game

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/main.webp" alt="With the fix"> |
| The picture is stretched to 16:9 | Correct proportions, more of the scene at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Goggles light color: Classic Green | Goggles light color: Voron Red |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/goggles-green.webp" alt="Goggles light color: Classic Green"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/goggles-red.webp" alt="Goggles light color: Voron Red"> |

</div>

<div align="center">

| Video framing: Original | Video framing: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/movie-original.webp" alt="Video framing: Original"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/movie-fill.webp" alt="Video framing: Fill"> |

</div>

<div align="center">

| Gamepad icons: Xbox | Gamepad icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/icons-xbox.webp" alt="Gamepad icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scct/icons-playstation.webp" alt="Gamepad icons: PlayStation"> |

</div>

---

## Known limits

- The fix covers single-player. Co-op and multiplayer use their own menus, without the new page. Versus runs from its own executable (`Versus\System\SCCT_Versus.exe`), which the fix does not cover
- Window mode, resolution, raw mouse input, the startup skips and shadow options apply after a restart
- Some videos have black bars in the video itself; they stay visible
- The field of view setting leaves aiming, gadgets and cinematic views unchanged

---

## Supported versions

The original retail and Steam single-player executables.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the installation folder of the game, keeping its folders. The files belong under `System`.
3. Launch the game. The fix creates `System/scripts/SplinterCellChaosTheory.FusionFix.cfg`; in it the frame rate limit is a number from 30 to 1000, 0 for Unlimited or -1 for the refresh rate of the monitor.
4. Change the settings in the game, in FusionFixHub or on fusionfix.io.

> [!WARNING]
> Non-Windows users (Proton/Wine) need to perform a **DLL override**.
>
> <details>
> <summary>Click here for details</summary>
> <br>
>
> You need to tell Wine explicitly to use the correct DLL overrides required for this plugin. There's more than one way to achieve it.
>
> ###
>
> **Method 1**: `WINEDLLOVERRIDES` variable lets you temporarily specify DLL overrides. It can be used from a command line as well as in the Steam launcher. In the case of the command line, simply prepend the usual start command with:
>    ```
>    WINEDLLOVERRIDES="winmm,dinput8,dsound,dsoal-aldrv,Xidi.32=n,b"
>    ```
> For Steam, head to the game's properties and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="winmm,dinput8,dsound,dsoal-aldrv,Xidi.32=n,b" %command%`.
>
>  ![steam-wine-dll-override](https://silentsblog.com/assets/img/setup/steam-wine-dll-override.png)
>
> **Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Splinter Cell: Chaos Theory in `$HOME/.steam/steam/steamapps/compatdata/13570/pfx`. Then you need to run `winecfg` with that path:
> ```
> WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/13570/pfx" winecfg
> ```
> Select the `Libraries` tab and fill the combo box with the name of the library you wish to override and hit `Add`. You can verify that it's been added to the list below with `(native, builtin)` suffix. Then close the window with the `OK` button.
>
> ![winecfg-dll-override](https://silentsblog.com/assets/img/setup/winecfg-dll-override.png)
>
> Related Wine documentation:
> * [More on DLL overrides](https://wiki.winehq.org/Wine_User's_Guide#DLL_Overrides)
> * [More on WINEDLLOVERRIDES method](https://wiki.winehq.org/Wine_User's_Guide#WINEDLLOVERRIDES.3DDLL_Overrides)
> </details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scct)** - raindrops on the camera while it rains in Splinter Cell: Chaos Theory.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scct)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/SplinterCellChaosTheory.FusionRainDroplets/MAIN.Enabled.1.full.webp" width="760" alt="Chaos Theory with Fusion Rain Droplets">

</div>

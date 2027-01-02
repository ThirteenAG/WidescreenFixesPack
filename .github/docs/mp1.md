<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/main.webp" width="760" alt="Max Payne at 16:9">

**Max Payne Fusion Fix** corrects widescreen HUD and field of view, with options for graphic novels, cutscene borders, and save loading.

[Website](https://thirteenag.github.io/wfp#mp1) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/MaxPayne.FusionFix/dllmain.cpp)

</div>

---

Install the official Max Payne 1.05 update before installing the fix. The included ASI loader provides Direct3D 8 to 9 conversion. Keep the included `dinput.dll`, `dinput.ini`, `d3d8.dll` and `d3d8.ini` beside the game executable. The input loader initializes portable settings before the game reads its startup options.

## Fixes

- **Save previews** — Loading artwork keeps its original proportions in the Load Game menu on widescreen displays.
- **Aspect ratio** — Correct widescreen aspect ratio scaling.
- **HUD** — Correct HUD scaling for widescreen.
- **Field of view** — Adjust the field of view for widescreen.
- **Startup and audio compatibility** - The bundled runtime avoids image-decoding errors on affected AMD processors and keeps the bundled audio replacement working.
- **16-bit display modes** — Picking a 16-bit mode in the options no longer stops the game from starting ("creating the device failed: D3DERR_NOTAVAILABLE"), the 32-bit mode of that resolution is used. When the game starts while the display is off or another program holds the screen in exclusive fullscreen, it waits and creates its display once it can, instead of failing. The startup dialog only lists the 32-bit modes, largest first.
- **Adaptive difficulty** — Fugitive's adaptive difficulty counts deaths, health and play time over reloads, so it eases off again instead of climbing to the hardest settings and staying there.
- **High-resolution fonts** — Font textures replaced with higher-resolution versions (for example a sharper `Hud_Universal_Medium.tga`) keep the size of the original text on screen instead of growing with the texture.

## Options

- **Cursor confinement** — Keeps the pointer inside the active game window. Applies immediately and releases it when focus is lost or the option is turned off.
- **Pause on Focus Loss** — On by default; turn it off to keep the game running in the background.
- **Minimizing** — The game no longer stops with an error when another program restores its minimized window (without the Direct3D 8 to 9 conversion).
- **Frame-rate ownership** — The fix’s Frame Rate Limit controls pacing; there is no second bundled frame cap.

- **In-game options** — The fix's settings sit next to the game's own options, in the main menu and the pause menu: **Video** has Window Mode, Field of View, HUD Aspect Ratio Constraint, Anti-Aliasing, Console Gamma, Vertical Sync and Frame Rate Limit; **Game** has Cutscene Borders, Animated Cutscene Borders, Video Framing, Graphic Novel Pages; **Controls** has Modern Camera, Controller Icons, Controller Camera Speed, Invert Controller Y and Vibration; **Mouse Settings** has Raw Mouse Input and Mouse Smoothing. The game's Restore Defaults in Video and Controls resets these rows too. Enter steps a setting to its next value, Left and Right step back and forth. One new **Plugins** row at the end of Options lists the fix first, then every other plugin with settings (such as Fusion Rain Droplets): each opens its page with its Preset (Vanilla, Recommended, Enhanced; Apply Preset asks the game's "Are you sure?"), its remaining settings or a submenu per category, and Restore Defaults for all of them. Most settings apply at once; a changed setting that needs a restart shows a separate warning above the native help line until its value is reverted or the game restarts. All settings are stored in `scripts/MaxPayne.FusionFix.cfg`, which the fix writes with every setting and a comment above each; settings can also be changed on fusionfix.io or in FusionFixHub, which changes them in the running game too.
- **Field of view** — A multiplier on top of the widescreen (Hor+) field of view. To avoid a near-180° rectilinear projection, multiplier expansion is capped at 150°; high values can reach the same limit on ultrawide screens.
- **Console gamma** — A custom gamma curve that produces a higher-contrast image with deeper colors. Uses the Direct3D 8 to 9 conversion included in the ASI loader.
- **Anti-aliasing** — SMAA smooths image edges. Requires the included Direct3D 8 to 9 conversion and the game’s own anti-aliasing disabled.
- **VSync** — Turn off the vertical sync the game always uses in fullscreen mode.
- **Frame rate limit** — Unlimited (the game's own behaviour: it has no cap), the monitor's refresh rate (default), or a number of frames per second, paced precisely. Applies at once. Jump takeoff timing and small rising floor-contact steps are corrected so normal jumps and shootdodges keep their height at high frame rates, including slow motion. Running speed, lifts, trains and scripted sequences keep the same timing at any frame rate.
- **Window mode** — Full screen, a window, or a borderless window, without the `-window` switch. Windowed mode uses the selected resolution and is centered on its monitor; borderless covers the monitor at its desktop resolution. A window whose client area is as large as the monitor covers it exactly, with its frame outside the screen. Full screen with `-window` keeps the earlier borderless behavior. Alt+Enter switches between full screen and the window mode. Windows have square corners on Windows 11. Needs a restart.
- **Videos** — Video Framing, in Options > Game. Original fits the whole movie within a centered 4:3 area; Fill fits it to the screen. Both preserve the whole picture.
- **Skip intro** — Skips the logo movie at startup, as the game's `-skipstartup` switch does (on by default; needs a restart).
- **Graphic novels** — Fill the screen with graphic novel pages or keep the original framing, in the menu or with the configured hotkey (F2 by default) or Y on a controller. In fullscreen, whole pages are shown as large as the screen allows and the playback controls appear while the mouse cursor is at the bottom of the screen; the keyboard navigates pages too. The cursor stays hidden until the mouse moves.
- **Cutscene borders** — In-engine cutscenes keep their original framing at any aspect ratio; choose letterbox borders, pillarbox borders, both, or none. Borders slide in and out, or appear at once with **Animated Cutscene Borders** off.
- **Startup save** — Automatically load a selected, most recent, or last-used save on startup.
- **Save location** — Store saves in a `savegames` folder inside the game directory.
- **Portable settings** — Enabled by default. The launcher and game store their options in the plugin’s `MaxPayne.FusionFix.cfg`. Native settings sections are initialised from the registry when missing. Changing Portable Settings under Options > Plugins > Fusion Fix takes effect after restarting the game.
- **Modern camera** — The mouse and the right stick turn the camera around Max freely, and the character runs where you steer, relative to the view. Shooting, dodging, bullet time and the sniper scope turn the character to the crosshair at once, and strafing and aiming work as usual until a moment after the last shot. The same mouse movement always gives the same turn, at every frame rate. With a controller, walking to the side turns the camera along until you move it yourself. Scenes keep their own cameras. Switched off, the game's original camera behind the character is used.
- **Raw mouse input** — Reads relative movement through Windows raw input, preserving native sensitivity, inversion, buttons and wheel. Applies immediately. Absolute devices and unavailable raw input use the game's DirectInput path.
- **Mouse smoothing** — The game's mouse smoothing, off by default for a more direct feel. With Raw Mouse Input off, the game reads movement through DirectInput without Windows' pointer acceleration; the fix also keeps movement from being lost or exaggerated when frame times vary.
- **Controller** — Xbox-style controllers work out of the box (PlayStation and Nintendo controllers through Steam Input or DS4Windows). Left stick moves, right stick aims, RT shoots, LT shootdodges, LB starts bullet time, A jumps, X reloads, Y uses, B takes painkillers, LS crouches, RS zooms the sniper scope, D-pad Left and Right change weapons, D-pad Up shows the objectives, D-pad Down reads the story so far, RB quick saves (quick loads while paused), Back pauses and Start opens the menu. In menus the D-pad or left stick moves, A selects and B goes back.
- **Controller icons** — Native tips, help keys and Controls bindings show Xbox, PlayStation or Nintendo button icons while a controller is used. Keyboard input restores the original key labels. Choose a family or use Auto.
- **Check for updates** — Off by default; when on, the game asks fusionfix.io once per start whether a newer version of the fix is out and tells you in the menu.


## Known limits


- Rows show their value in their name; sliders whose name and value would be too long show only the name.
- The game's help line has room for one line: a longer description is shown in parts, numbered such as [1/3], each for five seconds.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/main.webp" alt="With the fix"> |
| The view is stretched to 16:9 | Correct proportions, more of the room at the sides |

</div>

### Options compared

<div align="center">

| Graphic Novel Pages: Original | Graphic Novel Pages: Fill Screen |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/novel-original.webp" alt="Graphic Novel Pages: Original"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/novel-fill.webp" alt="Graphic Novel Pages: Fill Screen"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Console Gamma: Off | Console Gamma: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/gamma-off.webp" alt="Console Gamma: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/gamma-on.webp" alt="Console Gamma: On"> |

</div>

<div align="center">

| Controller Icons: Xbox | Controller Icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/icons-xbox.webp" alt="Controller Icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/mp1/icons-playstation.webp" alt="Controller Icons: PlayStation"> |

</div>

---

## Installation

If you are upgrading from Max Payne Widescreen Fix, remove `MaxPayne.WidescreenFix.asi` from the game installation before extracting the new package. Fusion Fix includes the widescreen patches.

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/MaxPayne.FusionFix.cfg`.
4. Optionally change the settings in the game's Options (Video, Game, Controls, Plugins), in FusionFixHub, or on fusionfix.io. Restart the game when an option requires it.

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
>    WINEDLLOVERRIDES="d3d8,dinput,dsound,dsoal-aldrv,MSVCP60,Xidi.32=n,b"
>    ```
> For Steam, head to the game's properties and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="d3d8,dinput,dsound,dsoal-aldrv,MSVCP60,Xidi.32=n,b" %command%`.
>
>  ![steam-wine-dll-override](https://silentsblog.com/assets/img/setup/steam-wine-dll-override.png)
>
> **Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Max Payne in `$HOME/.steam/steam/steamapps/compatdata/12140/pfx`. Then you need to run `winecfg` with that path:
> ```
> WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/12140/pfx" winecfg
> ```
> Select the `Libraries` tab and fill the combo box with the name of the library you wish to override and hit `Add`. You can verify that it's been added to the list below with `(native, builtin)` suffix. Then close the window with the `OK` button.
>
> ![winecfg-dll-override](https://silentsblog.com/assets/img/setup/winecfg-dll-override.png)
>
> Related Wine documentation:
> * [More on DLL overrides](https://wiki.winehq.org/Wine_User's_Guide#DLL_Overrides)
> * [More on WINEDLLOVERRIDES method](https://wiki.winehq.org/Wine_User's_Guide#WINEDLLOVERRIDES.3DDLL_Overrides)
> </details>



<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/main.webp" width="760" alt="Sam behind an old car, with the console lighting">

**Splinter Cell: Double Agent Fusion Fix (PC)** brings the PC version to wide screens, fixes its crashes and loading problems, and adds the light, colours and vision modes of the Xbox 360 version, raw mouse input and controller support.

[Website](https://thirteenag.github.io/wfp#scda) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCellDoubleAgent.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Aspect ratio and HUD** - correct proportions on wide screens
- **Videos** - keep their own aspect ratio, with bars where needed
- **EAX** - works again through [DSOAL](https://github.com/kcat/dsoal)
- **AI hearing** - Fix the [AI hearing issue](https://www.youtube.com/watch?v=uX_FcPvM64c).
- **Background sounds** - Ambient sounds no longer go silent when another object with a sound disappears, and a rare crash from the same cause is fixed.
- **Water** - Pools and other water no longer flash black.

### Loading and saving

- **Faster loading** - Levels start without the long wait after the loading video, and no longer flash on screen before they begin.
- **Loading videos** - A loading video ends as soon as the level is ready. Spoken briefings play on: press Enter, Space, Esc or A on the controller to end them, also while the level is still loading.
- **Story movies** - The movie after the first mission and the credits can also be skipped with Enter, Space, or A and B on the controller.
- **Loading screens** - The loading picture is shown whole with black bars. On screens wider than 16:9, loading videos and their caption strips keep the 16:9 layout in the middle of the screen.
- **Quick saves** - Quick saves are no longer deleted after several loading screens, F8 loads quick saves made in another level, and Continue finds the newest save of the profile.

### Crashes

- **Startup crash** - Fix the crash on startup that otherwise needs the `-ll` command line switch.
- **Crash in the prison mission** - Fix a random crash while the first prison level loads.
- **Switching away from the game** - Alt-Tab, minimizing and resolution changes no longer end in a black screen or a crash, also with the minimap open and during saves and videos.

---

## Xbox 360 picture

- **Console lighting** - Each level has the light, tones, glow and fog of the Xbox 360 version, without the blue tint of the PC version: New York is no longer nearly black, and Kinshasa is not washed out. Night vision loses its grey haze. Together with **Console gamma**, this gives the Xbox 360 picture.
- **Console gamma** - The darker, higher-contrast picture of the Xbox 360 version. On by default.

<div align="center">

| Console lighting: Off | Console lighting: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/light-off.webp" alt="Console lighting: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/light-on.webp" alt="Console lighting: On"> |

</div>

- **Separate scope vision** - The SC20K scope has its own vision mode as on Xbox 360: switch it while aiming and the picture around the scope keeps its mode.
- **Vision mode transitions** - Switching night, thermal and electronic vision wipes across the screen as on Xbox 360.
- **Night vision softness** - Optionally gives night vision the soft, blurred picture of the Xbox 360 version. Works together with **Console lighting**.
- **Thermal vision grain** - The grain has the size and strength it has on Xbox 360, instead of almost disappearing at high resolutions.
- **Blur** - The picture behind lock picking, keypads and other close-ups is blurred as strongly as on Xbox 360, or stays sharp.

<div align="center">

| Separate scope vision: Off | Separate scope vision: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/scope-off.webp" alt="Separate scope vision: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/scope-on.webp" alt="Separate scope vision: On"> |

</div>

<div align="center">

| Vision mode transitions: Off | Vision mode transitions: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/vision-off.webp" alt="Vision mode transitions: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/vision-on.webp" alt="Vision mode transitions: On"> |

</div>

<div align="center">

| Night vision softness: Off | Night vision softness: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/night-off.webp" alt="Night vision softness: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/night-on.webp" alt="Night vision softness: On"> |

</div>

<div align="center">

| Blur: Off | Blur: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/blur-off.webp" alt="Blur: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/blur-on.webp" alt="Blur: On"> |

</div>

---

## New Options

The game has a new page: **Options > Plugins > Splinter Cell Double Agent Fusion Fix**, also in the pause menu, in English, French, German, Italian and Spanish. F1 shows the whole description of a setting. If the page is not available in your game version, use FusionFixHub or the `.cfg` file.

### Picture

- **Resolution** - set it in FusionFixHub or on fusionfix.io
- **Window Mode** - fullscreen, a window with exactly the chosen resolution, or borderless at the resolution of the monitor. Needs a restart
- **HUD Aspect Ratio Constraint** - Auto puts the HUD at the screen edges, 4:3 keeps the original layout
- **Field of view** - widens the normal following camera, up to 150 degrees across. Aiming, cinematics and the minimap keep their own framing
- **Cutscene Borders** - Both keeps the original framing, with bars at the sides on wider screens and above and below on narrower ones. Off fills the screen and shows more at the sides
- **Shadows** - Increase shadow resolution, and keep dynamic shadows and lights visible four times farther away than the game's highest setting.
- **Glow, bloom and reflections** - Increase the resolution of glow, bloom and reflection effects.
- **Anisotropic filtering** - Keep textures sharp at steep viewing angles, up to 16x.
- **Antialiasing (SMAA)** - Smooths jagged edges on railings, cables and characters. Text and the HUD stay sharp. Has no effect while the game's own antialiasing is on.
- **Brightness in a window** - The brightness setting and the gamma of each level also work in a window, so the picture is the same as in fullscreen.
- **Frame rate limit** - Limit FPS up to 60, the highest rate at which AI and physics work correctly; 60 FPS by default.

### Lights

- **Goggles** - Keep the original lights, which change with your visibility, or pick one of the Splinter Cell Blacklist suit light colors: Classic Green, Topaz, Voron Red, Navy, Pink, Violet, White, Gold, Amber or Ghost Blue.
- **Suit indicators** - Use Blacklist-style indicators that respond to the player's visibility.
- **RGB lighting** - Support [Logitech G LIGHTSYNC RGB Lighting](https://www.logitechg.com/innovation/lightsync-rgb.html).

### Controls

- **Raw Mouse Input** - with its own sensitivity multiplier. **Raw Mouse Data** ignores the mouse speed and acceleration of Windows
- **Mouse camera** - the camera stops when the mouse stops, and the same mouse movement always turns it by the same angle, slow or fast
- **Controller** - works through [Xidi](https://github.com/samuelgr/Xidi). Buttons you changed in the menu of the game are kept
- **Gamepad Icons** - Auto uses Xbox names; PlayStation and Nintendo can be chosen
- **Gamepad Camera Speed** - speed of the right stick, 1.00 keeps that of the game. Vibration can be turned off; for vertical inversion use **Invert Look Up/Down** of the game
- **Confine Cursor** - keeps the cursor inside the window of the game

### Game

- **Skip intro** - Skip startup intros.
- **Forced walk** - Run during forced-walk sections.
- **Save location** - Keep profiles and saves in Documents\My Games\Splinter Cell Double Agent or in the Save folder of the game instead of the hidden ProgramData folder. Saves already made are not moved; copy them from ProgramData\Ubisoft\SplinterCell4\Save\Offline to keep playing them.
- **Pause on Focus Loss** - pauses the game while another window is active
- **Check for Updates** - off by default. On shows an available update in the menu of the game

### Presets

- **Vanilla** - original shadow, glow and reflection resolution, original light brightness and shadow distance, forced walking, no RGB lighting
- **Recommended** - the default setup
- **Enhanced** - an alternative setup

<details>
  <summary> More settings (click to expand) </summary>
<br>

- **Native Graphics Overrides** - in the `.cfg` file, off by default. Uses the graphics values of the fix instead of the Video menu of the game; an empty value keeps the choice of the game. The ini files of the game are never changed
- **Single Core Affinity** - experimental, for games that hang while loading. Off by default, can lower the frame rate
- **Own loading picture** - put a `.png` with the file name of the plugin beside it

</details>

---

## Options compared

<div align="center">

| Cutscene borders: Off | Cutscene borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/borders-off.webp" alt="Cutscene borders: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/borders-both.webp" alt="Cutscene borders: Both"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scda/fov-15.webp" alt="Field of view: 1.5"> |

</div>

---

## Known limits

- The frame rate is limited to 60 FPS, because AI and physics misbehave above it
- The fix covers the single-player game only; SCDA-Online is not changed
- A changed HUD Aspect Ratio Constraint reaches the HUD after the next loading screen
- Some window sizes are not in the resolution list of the game; set them with the resolution settings of the fix. If the display reports fewer than seven modes, some entries can repeat

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game's installation folder, preserving its directory structure. The included files belong under `SCDA-Offline/System`.
3. Launch the game to create `SCDA-Offline/System/scripts/SplinterCellDoubleAgent.FusionFix.cfg`.
4. Configure in Options > Plugins, on fusionfix.io or in FusionFixHub. The menu says which settings need a restart.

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
> **Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Splinter Cell: Double Agent in `$HOME/.steam/steam/steamapps/compatdata/13580/pfx`. Then you need to run `winecfg` with that path:
> ```
> WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/13580/pfx" winecfg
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

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scda)** - droplets on the camera in Splinter Cell: Double Agent.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scda)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/SplinterCellDoubleAgent.FusionRainDroplets/MAIN.Enabled.1.full.webp" width="760" alt="Double Agent with Fusion Rain Droplets">

</div>

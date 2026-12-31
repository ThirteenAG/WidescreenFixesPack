<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/main.webp" width="760" alt="Splinter Cell: Pandora Tomorrow at 16:9">

**Splinter Cell: Pandora Tomorrow Fusion Fix** brings Pandora Tomorrow to any resolution and aspect ratio, restores its buffered shadows and the checkpoints of the Xbox release, and adds raw mouse input, controller support and EAX sound.

[Website](https://thirteenag.github.io/wfp#scpt) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCellPandoraTomorrow.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - native support for any display resolution, including ultrawide
- **Aspect Ratio** - corrected for all rendered elements
- **HUD** - repositioned and scaled to match the active aspect ratio; at the screen edges or in a centred area (4:3, 16:9, 21:9 or custom). The objective bar and quick inventory stay next to the weapon box
- **Field of View** - corrected FOV to match the 4:3 values; cinematics keep their original framing at any aspect ratio
- **FMVs** - Fill enlarges the movies past the black bars of the game's 4:3 movie area until the picture fits the screen, without cutting it; Original keeps the 4:3 display; 480p playback limit removed
- **Framerate Issues** - animated textures, camera shake, ledge grabs and cloth physics no longer have issues at higher framerates; night and thermal vision grain changes 30 times a second at any frame rate
- **Resolution Scale** - vision mode grain, thermal vision, rain particles now correctly scale at higher resolutions
- **Mouse** - no acceleration
- **EAX** - works again through [DSOAL](https://github.com/kcat/dsoal)

---

## Visual Improvements

- **Character LOD** - forces the highest character LOD models
- **Shadow Resolution** - shadow resolution can now be increased past the default values
- **Reflection and Bloom Resolution** - reflection, bloom and night/thermal vision resolution can be increased past the default values
- **Buffered Shadows** - shadow buffers render correctly on current drivers without a D3D8 wrapper
- **Light Draw Distance** - increased dynamic lighting draw distance
- **Foliage Draw Distance** - increased foliage draw distance
- **Widescreen Scope** - optional: the sniper scope frame sits at the screen edges instead of the 4:3 edges
- **Goggles Light Color** - optional: gives the lights of Sam's suit and goggles one of the Ops Suit Light colors from Splinter Cell Blacklist: Classic Green, Topaz, Voron Red, Navy, Pink, Violet, White, Gold, Amber or Ghost Blue. Original keeps the game's own lights. Needs a restart

---

## New Options

The game has a new page: **Options > Plugins**, in English, French, German, Italian and Spanish. F1 (Y on a controller) shows the whole description of a setting. **Window Mode** is on the Video page, the mouse options are on Controls. If the page is not available in your game version, use FusionFixHub or the `.cfg` file.

### Picture

- **Resolution** - set it in FusionFixHub or on fusionfix.io
- **HUD Aspect Ratio Constraint** - Auto keeps the HUD at the screen edges, a ratio keeps it in a centred area
- **Field of view** - widens the normal following camera, up to 150 degrees across. Aiming, gadgets, mirrors and cinematics keep their own framing
- **Video framing** - Original 4:3 display or Fill, which never cuts the picture
- **Cutscene Borders** - cinematics keep their 16:9 picture: Letterbox bars on screens narrower than 16:9, Pillarbox bars on wider ones, Both, or Off to fill the screen
- **FPS Limit** - 30–1000 FPS, Unlimited or Monitor. 60 by default; higher rates can affect AI and physics

### Controls

- **Raw Mouse Input** - with its own sensitivity multiplier. **Raw Mouse Data** ignores the mouse speed and acceleration of Windows
- **Controller** - better support through [Xidi](https://github.com/samuelgr/Xidi), with camera speed, vertical look inversion and vibration. Buttons you changed in the settings of the game are kept
- **Gamepad Icons** - training hints name the buttons of the controller while you use it, in English, French, German, Italian and Spanish. Auto uses Xbox names; PlayStation and Nintendo can be chosen
- **Confine Cursor** - keeps the mouse cursor inside the game window while the game is active

### Game

- **Xbox Checkpoints** - restores the checkpoint saves of the Xbox release (on by default)
- **Skip Intro** - skips the intro
- **Skip Prompt** - skips "Press Fire to Continue"
- **Taskbar** - in windowed and borderless modes at desktop resolution the taskbar stays behind the game
- **Pause on Focus Loss** - the game pauses while another window is active, as in the original. Off keeps it running in windowed and borderless modes
- **Save Location** - optional: keeps profiles and saves in Documents\My Games\Splinter Cell Pandora Tomorrow instead of the Save folder of the game. Existing saves are not moved; copy them over to keep playing them
- **Developer Console** - optional: opens with the tilde key
- **Update Check** - optional: asks fusionfix.io once per start whether a newer version is out and tells you in the main menu

The presets Vanilla, Recommended (default) and Enhanced change several settings at once.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the scene at the sides |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Widescreen scope: Off | Widescreen scope: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/scope-off.webp" alt="Widescreen scope: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/scope-on.webp" alt="Widescreen scope: On"> |

</div>

<div align="center">

| Goggles light color: Original | Goggles light color: Voron Red |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/goggles-original.webp" alt="Goggles light color: Original"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scpt/goggles-red.webp" alt="Goggles light color: Voron Red"> |

</div>

---

## Known limits

- Window mode, resolution, raw mouse input, the startup skips and the shadow, reflection and post-process buffer sizes apply after a restart
- The names in the training hints fit the supplied controller layout and the default keyboard keys

---

## Supported versions

Retail and the current digital executables, single-player only. The multiplayer mode (Spies vs. Mercs, a separate executable in the retail release) is not covered.

The buffered shadow corrections are for the retail version. In the current digital release use projector shadows (`ForceShadowMode=0`, or automatic selection); forcing buffered shadows there can prevent the game from starting.

---

## Installation

1. Download `SplinterCellPandoraTomorrow.FusionFix.zip` from this release.
2. Extract the contents directly into the game folder.
3. Launch once to create the `system/scripts/SplinterCellPandoraTomorrow.FusionFix.cfg`, then configure the fix on fusionfix.io or in FusionFixHub. Restart when an option asks you to.
4. Launch the game.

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
> **Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Splinter Cell: Pandora Tomorrow in `$HOME/.steam/steam/steamapps/compatdata/3929740/pfx`. Then you need to run `winecfg` with that path:
> ```
> WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/3929740/pfx" winecfg
> ```
> Select the `Libraries` tab and fill the combo box with the name of the library you wish to override and hit `Add`. You can verify that it's been added to the list below with `(native, builtin)` suffix. Then close the window with the `OK` button.
>
> ![winecfg-dll-override](https://silentsblog.com/assets/img/setup/winecfg-dll-override.png)
>
> Related Wine documentation:
> * [More on DLL overrides](https://wiki.winehq.org/Wine_User's_Guide#DLL_Overrides)
> * [More on WINEDLLOVERRIDES method](https://wiki.winehq.org/Wine_User's_Guide#WINEDLLOVERRIDES.3DDLL_Overrides)
> </details>

<details>
  <summary> Contributors (click to expand) </summary>

@Joshhhuaaa

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scpt)** - raindrops on the camera while it rains in Splinter Cell: Pandora Tomorrow.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scpt)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/SplinterCellPandoraTomorrow.FusionRainDroplets/MAIN.Enabled.1.full.webp" width="760" alt="Pandora Tomorrow with Fusion Rain Droplets">

</div>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/main.webp" width="760" alt="Splinter Cell at 16:9">

**Splinter Cell Fusion Fix** brings the first Splinter Cell to any resolution and aspect ratio, restores its shadows and water, and adds raw mouse input, controller support and EAX sound.

[Website](https://thirteenag.github.io/wfp#sc) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCell.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - native support for any display resolution, including ultrawide. In a window the game now renders at the chosen resolution instead of that of the desktop
- **Aspect Ratio** - corrected for all rendered elements
- **HUD** - repositioned and scaled to match the active aspect ratio; at the screen edges or in a centred area (4:3, 16:9, 21:9 or custom)
- **Field of View** - corrected FOV to match the 4:3 values
- **FMVs** - shown whole at their aspect at widescreen resolutions; 480p playback limit removed
- **Framerate Issues** - animated textures, camera shake, ledge grabs and cloth physics no longer have issues at higher framerates
- **Resolution Scale** - vision mode grain now correctly scales at higher resolutions
- **Mouse** - no acceleration
- **EAX** - works again through [DSOAL](https://github.com/kcat/dsoal)

---

## Visual Improvements

<table>
<tr>
<td width="58%" valign="middle">

- **Shadow Buffers and Water Shader** - restores the game's shadow-buffer shadows and water shader
- **Buffered Shadows** - shadow buffers and spot light textures render correctly on current drivers without a D3D8 wrapper
- **Shadow Resolution** - shadow resolution can now be increased past the default values

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/shadows-on.webp" width="360" alt="A courtyard at night with shadows on the pavement">

Buffered shadows

</td>
</tr>
</table>

- **Character LOD** - forces the highest character LOD models
- **Widescreen Scope** - optional: the sniper scope frame sits at the screen edges instead of the 4:3 edges
- **Goggles Light Color** - optional: gives the lights of Sam's goggles and OPSAT one of the Ops Suit Light colors from Splinter Cell Blacklist: Classic Green, Topaz, Voron Red, Navy, Pink, Violet, White, Gold, Amber or Ghost Blue. Original keeps the game's own lights. Needs a restart

---

## New Options

The game has a new page: **Plugins**, in English, French, German, Italian and Spanish. Press F1 to read the whole description of a setting. If the page is not available in your game version, use FusionFixHub or the `.cfg` file.

### Picture

- **Resolution** - set it in FusionFixHub or on fusionfix.io
- **Window mode** - Fullscreen, Windowed or Borderless, after a restart. At desktop resolution the taskbar stays behind the game
- **HUD Aspect Ratio Constraint** - Auto keeps the HUD at the screen edges, a ratio keeps it in a centred area
- **Field of view** - widens the normal following camera, up to 150 degrees across. Aiming, gadgets and cinematics keep their own framing
- **Video Framing** - Original keeps the whole video in the centred 4:3 area. Fill fits it to the screen and leaves out the black bars that are part of the mission videos
- **Cutscene Borders** - cinematics keep their 16:9 picture: Letterbox bars on screens narrower than 16:9, Pillarbox bars on wider ones, Both, or Off to fill the screen
- **FPS Limit** - 30–1000 FPS, Unlimited or Monitor. 60 by default; the original stops at 200

### Controls

- **Raw Mouse Input** - with its own sensitivity multiplier. **Raw Mouse Data** ignores the mouse speed and acceleration of Windows
- **Controller** - better support through [Xidi](https://github.com/samuelgr/Xidi): camera speed and look inversion for the right stick, vibration (can be turned off)
- **Gamepad Icons** - while a controller is used, the training prompts name its buttons in English, French, German, Italian and Spanish: Xbox, PlayStation or Nintendo names. Auto uses Xbox names. Keyboard keys return with the keyboard or mouse
- **Confine Cursor** - keeps the mouse cursor inside the game window while the game is active

### Game

- **Skip Intro** - skips the startup logos and the intro in the original game. Splinter Cell Enhanced has its own setting for its intro videos
- **Skip Prompt** - skips "Press Fire to Continue"
- **Pause on Focus Loss** - in windowed and borderless modes the game pauses while another window is active, as in the original. Off keeps it running
- **Save Location** - optional: keeps profiles and saves in Documents\My Games\Splinter Cell instead of the Save folder of the game. Existing saves are not moved; copy them over to keep playing them
- **Update Check** - optional: asks fusionfix.io once per start whether a newer version is out and tells you in the main menu

The presets Vanilla, Recommended (default) and Enhanced change several settings at once.

---

## Controller

- **Back** saves a quick save
- In the menus of the original game the sticks move the pointer, A clicks, B goes back and the D-pad works like the arrow keys
- Buttons you changed in `SplinterCellUser.ini` are kept; the fix only fills in buttons without an action

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/main.webp" alt="With the fix"> |
| The picture is stretched to 16:9 | Correct proportions, more of the room at the sides |

</div>

### Options compared

<div align="center">

| Buffered shadows: Off | Buffered shadows: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/shadows-off.webp" alt="Buffered shadows: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/shadows-on.webp" alt="Buffered shadows: On"> |

</div>

<div align="center">

| Video framing: Original | Video framing: Fill |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/movie-original.webp" alt="Video framing: Original"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/movie-fill.webp" alt="Video framing: Fill"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Vision grain size: 0 | Vision grain size: 1 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/grain-0.webp" alt="Vision grain size: 0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/grain-1.webp" alt="Vision grain size: 1"> |

</div>

<div align="center">

| Goggles light color: Classic Green | Goggles light color: Voron Red |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/goggles-green.webp" alt="Goggles light color: Classic Green"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/sc/goggles-red.webp" alt="Goggles light color: Voron Red"> |

</div>

---

## Known limits

- Window mode, resolution, raw mouse input, shadow buffer options and the startup skips apply after a restart
- With a field of view wider than the screen's own, the edge of the picture can show black when Sam stands close to a wall
- The font of the game has no accented letters, so the texts of the fix in the game are written without accents

---

## Supported version

Version 1.3, available as the retail patch and in the current digital releases. Version 1.0 and some Russian-language releases, which use a different engine build, are not supported.

---

## Installation

1. Download `SplinterCell.FusionFix.zip` from this release.
2. Extract the contents directly into the game folder - preserving the `system` folder beside the installed game files.
3. Launch the game to create `system/scripts/SplinterCell.FusionFix.cfg`.
4. Configure the fix in FusionFixHub, on fusionfix.io or in the game's Plugins menu. Settings marked to apply immediately change while the game runs; restart the game after changing the others.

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
> **Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Splinter Cell in `$HOME/.steam/steam/steamapps/compatdata/13560/pfx`. Then you need to run `winecfg` with that path:
> ```
> WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/13560/pfx" winecfg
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

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/sc)** - raindrops on the camera while it rains in Splinter Cell.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/sc)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/SplinterCell.FusionRainDroplets/MAIN.Enabled.1.full.webp" width="760" alt="Splinter Cell with Fusion Rain Droplets">

</div>

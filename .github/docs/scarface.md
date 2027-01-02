<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/main.webp" width="760" alt="Tony Montana in the streets of Miami">

**Scarface: The World Is Yours Fusion Fix** adds widescreen framing, settings inside the game, modern controller support and restored PlayStation 2 effects, and corrects the mouse and everything that depended on the frame rate.

[Website](https://thirteenag.github.io/wfp#scarface) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Scarface.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Torn geometry** - characters, cars and streets no longer break into stretched triangles on current systems
- **High frame rates** - vehicle camera, animations, rage and mortar force stay correct at any frame rate
- **Weapons** - use their real maximum recoil
- **Weapon lighting** - the gun in Tony's hand is lit like him; it no longer changes colour on its own near doorways and stairs
- **Mouse** - movement comes directly from the mouse, with **Mouse Sensitivity** on top of the slider of the game
- **Distant streets, fences and foliage** - shimmer less in motion
- **Display** - resolution changes, Alt+Enter and minimizing work, and windows have the right size at any display scaling
- The game recovers when another program takes over the screen
- Loading no longer stops for good at the start of the game or on a loading screen
- **Vibration** - stops when you turn it off or leave the game window

---

## New Options

The game has a new page: **Options > Plugins > Scarface Fusion Fix**. A line in the menu tells when a change needs a restart.

### Restored effects and graphics

<table>
<tr>
<td width="58%" valign="middle">

- **Character Highlights** - the PlayStation 2 light reflections on skin and clothing. On by default
- **Character Blood** - blood on characters, as on PlayStation 2. On by default
- Smoke, fire and dust fade out close to the camera, as on PlayStation 2, so the smoke in the mansion no longer fills the screen
- The minimap and Empire map use the darker street colours from PlayStation 2
- Billboards and building fronts light up at night as on PlayStation 2
- Neon signs and shop lettering have the bright, full colours of PlayStation 2, and no neon tube is missing
- **Window Damage** - cracked glass on damaged car windows, which the PC version never draws. On by default
- **Anti-Aliasing** - SMAA. On by default
- **Console Gamma** - the deeper colours and stronger contrast of the console versions. On in Enhanced

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/highlights-on.webp" width="360" alt="Tony with light reflections on his skin">

Character Highlights

</td>
</tr>
</table>

### Display and camera

- **Window Mode** - Fullscreen, a window with a frame, or Borderless
- **Field of View** - 0.5 to 2.0 for the gameplay camera, at most 150 degrees across. Aiming, scopes and cinematic cameras keep their own view
- **Cutscene Borders** - Both keeps the original picture on wide and narrow screens, Letterbox and Pillarbox only the named borders, Off fills the screen. In Rage Mode, Off and Pillarbox remove the bars above and below
- **Movie Framing** - Fill fits the whole movie to the screen, Original to a centred 4:3 area
- **HUD Aspect Ratio Constraint** - Auto uses the screen width, a ratio keeps the HUD inside a centred area
- **Frame Rate Limit** - 30 to 1000, monitor refresh rate or Unlimited. 60 by default

### Controls

<table>
<tr>
<td width="58%" valign="middle">

- **Modern Controls** - separate controller layouts on foot and in vehicles. The Controls menu of the game keeps its sensitivity, inversion, vibration and key options
- **Gamepad Icons** - Xbox (Auto), PlayStation or Nintendo buttons, also in the Xbox One, PS3, PS4 and Steam styles. Prompts follow the device used last
- **Controller Camera Speed** - for the right stick, without changing the mouse

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/icons-xbox.webp" width="360" alt="The Controls menu with Xbox button names">

Gamepad Icons: Xbox

</td>
</tr>
</table>

- **Walk Key** - Alt, Mouse 4 or Mouse 5 makes Tony walk while you hold it. Off by default
- **Vehicle Camera Recenter Delay** - 3 seconds by default
- **On-Foot Camera Recenter Delay** - the camera stays where you aimed it for this many seconds while Tony moves. 0 is the original behaviour
- **Weapon scrolling** - switches weapons with the mouse wheel. On by default
- **Confine Cursor** - keeps the cursor inside the game window until you leave or move it

### Start and background

- **Skip Intro** - skips legal screens, logos and the notice after loading a save. **Skip Press Start** skips the start screen. Both are on by default
- **Pause in Background** - pauses and mutes the game while another window is active; off keeps it running. The game always pauses while minimized
- **Preset** - Vanilla, Recommended (default) or Enhanced. Controller icons, HUD placement and window mode stay as you set them
- **Check for Updates** - off by default. On shows a notice in Options when a newer version is out; FusionFixHub opens after you close the game. Off makes no network request

The texts of the fix are in English, French, German, Italian and Spanish and follow the language of the game; FusionFixHub can set another one.

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/highlights-off.webp" alt="Tony without light reflections"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/highlights-on.webp" alt="Tony with light reflections"> |
| Without the reflections of the PlayStation 2 version | Character Highlights on |

</div>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/map.webp" width="760" alt="The Empire map with the original PC colours and with the darker PlayStation 2 colours">

Street colours on the maps

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/night-lights.webp" width="760" alt="A billboard and a hotel wall at night, dark before and lit after">

Night lights on billboards and building fronts

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/smoke.webp" width="760" alt="A wall of grey smoke before, a clear view of the mansion hall after">

Smoke close to the camera

</div>

### Options compared

<div align="center">

| Console Gamma: Off | Console Gamma: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/gamma-off.webp" alt="Street with the colours of the PC version"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/gamma-on.webp" alt="The same street, darker and stronger"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/hud-43.webp" alt="The HUD inside a centred 4:3 area"> |

</div>

<div align="center">

| Field of View: 1.0 | Field of View: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/fov-10.webp" alt="Field of View 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/fov-15.webp" alt="Field of View 1.5"> |

</div>

<div align="center">

| Gamepad Icons: Xbox | Gamepad Icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/icons-xbox.webp" alt="Controls menu with Xbox names"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/scarface/icons-playstation.webp" alt="Controls menu with PlayStation names"> |

</div>

---

## Known limits

- SMAA works only while the anti-aliasing of the game is off, and has no sharpness setting
- Modern Controls and several graphics options need a restart; the menu says when
- Modern Controls needs an XInput controller. Gamepad Icons changes the pictures, not the buttons

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders of the archive.
3. Launch the game. Change the settings under **Options > Plugins**, on fusionfix.io or in FusionFixHub. The fix creates `scripts/Scarface.FusionFix.cfg` on its first start.

Keep `vorbisfile.dll`, `dinput8.dll`, `Xidi.32.dll` and `Xidi.ini` from the archive together: they load the fix and connect the controller.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `vorbisfile.dll` and `dinput8.dll` that come with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="vorbisfile,dinput8=n,b"
```

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `vorbisfile` and `dinput8` and check that the list shows both with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scarface)** - raindrops on the camera while it rains in Miami.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/scarface)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/Scarface.FusionRainDroplets/MAIN.Enabled.1.full.webp" width="760" alt="Scarface with raindrops on the camera">

</div>

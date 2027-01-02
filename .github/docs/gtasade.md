<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/main.webp" width="760" alt="An alley in Los Santos at sunrise">

**Grand Theft Auto: San Andreas: The Definitive Edition Fusion Fix** restores the colours of the PS2 and PC versions and adds a field of view setting, HUD and radar size, quicksaves, startup skips, raw mouse input and camera options.

[Website](https://thirteenag.github.io/wfp#gtasade) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTASADE.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Windowed mode** - Windows 11 keeps the corners square. At desktop resolution the picture fills the monitor, with the title bar off screen and the taskbar behind the game.
- **Mouse camera** - the problems of the PC mouse camera are fixed, and aim sensitivity follows the field of view
- **HUD on wide screens** - the HUD sits at the screen edges, with sizes based on the screen height
- **World objects** - the game no longer runs out of room for them when the whole map streams in
- **Engine sounds** - no longer use up the sound slots of the game at high frame rates or keep playing forever

---

## Colours and weather

<table>
<tr>
<td width="58%" valign="middle">

- **Visual style** - DE, PS2 or PC colours, or PS2 filter, which tints the finished picture the way the PS2 did: stronger, more saturated colours, with the HUD and menus left alone
- **Colour filter strength** - how strong the style is

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/style-ps2.webp" width="360" alt="The same view in the PS2 style">

Visual style: PS2

</td>
</tr>
</table>

- **Restore weather colours** - sky, light, clouds and the sea, rivers, lakes and pools change their colour with the hour and weather as in the original. The glow of the sun is smaller, so the daytime sky keeps its colour
- **Restore fog** - uses the original fog distances of each weather; with Classic Lighting on, foggy weather hides the distance as in the original game. Off by default

The tone mapping and HDR of the game stay active; on an HDR display, PS2 filter looks the same as PS2. The blur effect of the PS2 isn't reproduced.

---

## New Options

- **Original camera** - original camera distances and controller orbit
- **Free camera in aircraft** - planes and helicopters use the normal follow camera, so the mouse or right stick turns it and looks up and down, as in the original game. Off keeps the camera of the Definitive Edition, locked behind the aircraft
- **Camera centering delay**
- **Raw mouse input**
- **Confine cursor** - while the mouse camera is active
- **Field of view** - 0.5 to 2.0 for the gameplay camera; larger is wider. Cutscenes, scripted views, scopes, first-person weapons and flyby views keep their own. Mouse and aim sensitivity are unchanged
- **HUD Aspect Ratio Constraint** - Auto uses the screen edges; 4:3, 16:9, 21:9, 32:9 or your own ratio keep the HUD in a centred area
- **HUD scale** and **Radar scale** - change their size at the screen edges
- **Skip intro** - skips the legal screens
- **Resume on startup** - loads your last save straight from startup
- **Quicksave** - F5, or both sticks clicked together, saves outside missions to the chosen **Save slot**
- **Classic object LODs** - keeps the original lower-detail object models loaded, on the Compatibility page
- **Check for updates** - off by default. On asks fusionfix.io once per start whether a newer version is out and tells you in the help box of the game; with FusionFixHub in the game folder, it opens when you close the game. Off makes no network request

### Presets

- **Vanilla** - the Definitive Edition as shipped, with widescreen HUD and mouse corrections: DE colours, HUD and radar at the game's size, intro and menu shown, the DE camera, the PC mouse camera fix and raw mouse input.
- **Recommended** (default) - PS2 colour adaptation with restored weather colours, HUD 0.8, radar 0.8, legal screens skipped, original camera behaviour.
- **Enhanced** - Recommended plus the PS2 filter visual style, Resume on startup (loads your last save straight from startup), Restore fog and Free camera in aircraft.

Field of view is 1.0 in every preset. The save slot and the classic object LODs (a compatibility setting) aren't changed by presets.

---

## Options compared

<div align="center">

| Visual style: DE | Visual style: PS2 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/style-de.webp" alt="Visual style: DE"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/style-ps2.webp" alt="Visual style: PS2"> |

</div>

<div align="center">

| Visual style: DE | Visual style: PC |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/evening-de.webp" alt="Visual style: DE"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/evening-pc.webp" alt="Visual style: PC"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasade/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

---

## Known limits

- Cutscene field of view and cutscene borders are the game's own and aren't changed by the fix
- No settings menu inside the game; use fusionfix.io or FusionFixHub
- Resolution, frame rate, anti-aliasing and DLSS, menus, controller support and videos are the Definitive Edition's own and aren't touched by the fix

---

## Installation

1. Extract the release archive into the main folder of the game, the one that holds `Gameface` and `PlayGTASanAndreas.exe`, keeping its folders: `version.dll` must end up in `Gameface\Binaries\Win64` next to `SanAndreas.exe`.
2. Start the game as usual (Steam, Rockstar Games Launcher or Epic).
3. Change the settings on fusionfix.io or in FusionFixHub. The fix creates `Gameface/Binaries/Win64/scripts/GTASADE.FusionFix.cfg` on its first start.

Changes apply while the game runs, except Skip intro, Resume on startup, the save slot and Classic object LODs, which apply at the next start.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/gtasade)** - raindrops on the camera while it rains in San Andreas.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/gtasade)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/GTASADE.FusionRainDroplets/MAIN.Enabled.1.full.webp" width="760" alt="San Andreas with Fusion Rain Droplets">

</div>

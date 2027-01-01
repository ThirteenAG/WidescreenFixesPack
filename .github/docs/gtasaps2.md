<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasaps2/jetpack.webp" width="760" alt="CJ flies a jetpack above a highway in Los Santos">

**Grand Theft Auto: San Andreas Fusion Fix** widens the PS2 camera for your display in PCSX2F, keeps the radar round and lets you play with modern gamepad controls or a keyboard and mouse.

[Website](https://thirteenag.github.io/wfp#gtasaps2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/tree/master/source/GTASA.PCSX2F.FusionFix)

</div>

---

## Fixes

- **Field of view** - see more to the sides on widescreen displays. The original Widescreen switch no longer crops the top and bottom of the view.
- **HUD and menus** - the clock, weapon and money stay together at the edge of the screen. The radar, map, sniper scope and menu text keep their proportions.
- **Cutscenes** - the story camera keeps its framing when you change the gameplay field of view. Loading pictures and opening movies keep their original shape.

---

## New Options

<img align="right" src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasaps2/graphics.webp" width="380" alt="The Graphics page with HUD Aspect Ratio Constraint selected">

Pause and choose **Display → Plugins**. Use the directional buttons to change an option and Triangle to go back. Changes save automatically.

- **Presets** - Recommended uses modern controls and 30 FPS. Vanilla keeps the original controls and startup movies. Enhanced selects 60 FPS and delays vehicle camera recentring.
- **HUD Aspect Ratio Constraint** - bring the HUD closer to the centre on a wide display. For example, choose 16:9 to keep it inside the middle 16:9 area. HUD Size changes its scale separately.
- **Field of View** - adjust the gameplay camera from 0.5 to 2 times the corrected field of view.
- **Fullscreen map** - use the entire pause screen for the map. Turn it off to keep the original frame.
- **Cutscene Borders** - choose no bars, letterbox, pillarbox or both. Subtitle Size changes the text before the game wraps it.

<br clear="both">

- **Loading** - Skip Intro bypasses the opening movies on the next boot. Fast Loading lets PCSX2F run faster during loading screens and area transitions.
- **Effects** - disable speed blur while keeping the PS2 colour filter and heat haze. Choose thin or thick text outlines or keep the original shadows.
- **VCS Camera Shake** - choose when the camera starts shaking in fast cars and set its intensity.
- **Hide Crosshair Dot** - hide the small white dot at the centre of some weapon sights.
- **Controls** - adjust right-stick speed, invert the vertical axis and choose Xbox, PlayStation or Nintendo prompts. Auto uses Xbox artwork.
- **Hold Vehicle Camera** - wait two seconds after releasing the right stick before recentring the view.
- **Keep Radio Station** - carry your choice between civilian vehicles. Missions can still select a station.

---

## Keyboard and mouse

Open **Plugins → Keyboard and mouse** and turn on the first option. Use WASD to move, Shift to sprint, Space to jump and F to enter or exit a vehicle. Hold the right mouse button to aim and press the left button to fire. The wheel or Page Up and Page Down zoom the sniper rifle.

In **Key bindings**, choose an action and use Left or Right to pick one of two slots. Confirm and press the new key. Delete clears the slot and Escape cancels. Keyboard prompts show the primary binding. Restore Defaults keeps your bindings.

Supported PC cheat codes use the game's own cheat handling. Cheats can affect statistics and trigger the game's save warning.

---

## Before / After

<div align="center">

| Original | Fusion Fix |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasaps2/stock.webp" width="400" alt="The original PS2 view stretched across a 16:9 window"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasaps2/fixed.webp" width="400" alt="The same alley at 16:9 with a round radar and a wider view"> |
| Stretched 16:9 view | Wider view and round radar |
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasaps2/stock-wide.webp" width="400" alt="Jefferson stretched to fill an ultrawide window"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasaps2/fixed-wide.webp" width="400" alt="Jefferson with the camera widened for an ultrawide window"> |
| Stretched ultrawide view | Ultrawide view with the HUD at the edges |

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtasaps2/orbit.webp" width="800" alt="The mouse rotates the camera around CJ in Jefferson">

</div>

---

## Known limits

- The US disc has English menus. For the Plugins pages, set TextLanguage under [MAIN] to en, fr, de, it or es. Auto uses English. The game uses a single shared camera in two-player mode.
- Busy scenes can fall below 60 FPS at the stock EE clock, and single frames can take longer while driving fast. At 60 FPS, distances on foot and in vehicles can differ from the original by about 2%. 30 FPS is the default.

---

## Installation

1. Use the US PS2 disc **SLUS-20946, version 3.00** (`SLUS_209.46`, CRC `2C6BE434`).
2. Extract `GTASA.PCSX2F.FusionFix.elf` into the `PLUGINS` folder of PCSX2F. Disable the emulator's separate widescreen and frame rate patches for this game.
3. Choose **Stretch** in PCSX2F to follow the window as you resize it. Leave **Aspect Ratio** at **Auto** in the fix. PCSX2F controls resolution and anti-aliasing.
4. Start the game and open **Display → Plugins**. Settings are stored in `PLUGINS/GTASA.PCSX2F.FusionFix.cfg`. Each action under `[BINDINGS]` accepts up to two comma-separated keys.

| Action | Original | Modern |
|---|---|---|
| Aim | R1 | L2 |
| Fire | Circle | R2 |
| Accelerate | Cross | R2 |
| Brake or reverse | Square | L2 |
| Look left or right in a car | L2 or R2 | Square or Circle |
| Look behind in a car | L2 and R2 | R3 |
| Vehicle fire | Circle | Cross |
| Start a vehicle sub-mission | R3 | D-pad Up |
| Aircraft rudder | L2 or R2 | L1 or R1 |
| Weapon selectors on foot | L2 or R2 | Circle or L1 |

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

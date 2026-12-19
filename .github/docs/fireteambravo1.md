<div align="center">

<img src="https://thirteenag.github.io/screens/fireteambravo1/main2.jpg" width="760" alt="SOCOM: U.S. Navy SEALs Fireteam Bravo Fusion Fix (PPSSPP)">

**SOCOM: U.S. Navy SEALs Fireteam Bravo Fusion Fix (PPSSPP)** adds widescreen framing, HUD controls, right-stick controls, intro skipping, and faster loading.

[Website](https://thirteenag.github.io/wfp#fireteambravo1) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SOCOM.FireteamBravo.PPSSPP.FusionFix/main.cpp)

</div>

---

## Options

- **Field of view** — Adjust the gameplay camera's field of view.
- **Force aspect ratio** — Auto follows PPSSPP's display shape; a ratio such as `21:9` overrides it.
- **HUD box and scale** — Choose Auto or a fixed aspect ratio for the HUD area, and adjust its size.
- **Cutscene borders** — Choose the sides on which scripted scenes may use borders.
- **Frame rate** — Choose 30 or 60 FPS.
- **Controller icons** — Choose Xbox, PlayStation or Nintendo button glyphs. Auto uses Xbox glyphs; PlayStation keeps the PSP originals.
- **Skip intro** — Automatically acknowledge the opening sequence of routine one-button notices.
- **Dual analog controls** — Enable right-stick support.
- **Loading** — Temporarily unthrottle the emulator during loading screens.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the directory containing PPSSPP’s `memstick` folder, preserving the folders in the archive.
3. Launch the game in PPSSPP once to create `memstick/PSP/PLUGINS/SOCOM.FireteamBravo.PPSSPP.FusionFix/SOCOM.FireteamBravo.PPSSPP.FusionFix.cfg`.
4. Change settings on fusionfix.io, in FusionFixHub, or from the game's pause menu.

## Settings and compatibility

Intro skipping, right-stick controls and faster loading are enabled by default. Settings are saved in `SOCOM.FireteamBravo.PPSSPP.FusionFix.cfg` beside the plugin.

During a mission, pause and select **PLUGINS**. Use the shoulder buttons to change pages and Triangle for help. Display, HUD, controller icons, menu language and frame-rate changes apply during gameplay from the menu or the configuration file. Intro skipping, dual analog and fast loading apply after restarting the emulated game. Choose rendering resolution and anti-aliasing in PPSSPP.

Wider screens show more of the scene at the sides, and narrower ones more above and below. Menus and message boxes stay whole and centred at their original shape, scope views get black bars outside the scope picture, and the HUD moves to the screen edges or into the chosen HUD box.

At 1× rendering resolution, PPSSPP's Linear screen scaling can show a one-pixel colored line on the outside of cutscene bars. Select **Nearest** under **Display layout & effects → Screen scaling filter** for fully black edges.

Movies are shown whole at their own aspect ratio, with black bars at the sides on wider screens. The PSP movies match the PSP screen, so there is no separate movie setting.

If movie fitting fails, a notice appears and the game uses its native video copy for the rest of the session.

The team-command wheel stops growing at 120% HUD scale so its labels remain readable.

## Known limits

- Resolution, rendering scale, anti-aliasing, window modes and controller bindings are PPSSPP's own settings.
- Intro skipping, dual analog controls and faster loading apply after restarting the emulated game.
- Frame rate is 30 or 60 FPS.
- The PSP movies match the PSP screen, so there is no movie setting.
- At 1× rendering resolution with PPSSPP's Linear screen scaling, cutscene bars can show a one-pixel colored line; the Nearest filter keeps them black.

## Presets and FusionFixHub

- Presets are available in the Plugins menu and FusionFixHub.
- Setting texts: English, French, German, Italian and Spanish.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

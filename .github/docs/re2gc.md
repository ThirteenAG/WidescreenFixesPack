<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re2gc/main.webp" width="760" alt="Claire in the hall of the police station">

**Resident Evil 2 Fusion Fix (Dolphin)** adds intro and door skipping, faster door transitions through emulator unthrottling, and Logitech RGB lighting for the GameCube version of the game.

[Website](https://fusionfix.io/games/re2gc/) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvil2.Dolphin.FusionFix/dllmain.cpp)

</div>

---

## New Options

- **Skip intro** - the game starts at the title screen: the warning screen and the title movie are skipped, also when the movie would play again on the idle title screen. The opening movie of a new game still plays.
- **Skip door animations** - the door animation between rooms is skipped; the next room appears as soon as it has loaded.
- **Faster door transitions** - while the next room loads, Dolphin runs at full speed, so room changes finish sooner. Gameplay itself runs at normal speed.
- **Logitech RGB lighting** - [Logitech G LIGHTSYNC](https://www.logitechg.com/innovation/lightsync-rgb.html) keyboards show your condition: green for Fine, orange for Caution, red for Danger, purple when poisoned, with a heartbeat effect. Needs Logitech G HUB.

---

## Settings

| Setting | Vanilla | Recommended (default) | Enhanced |
|---|---|---|---|
| Skip intro | Off | On | On |
| Skip door animations | Off | Off | On |
| Faster door transitions | Off | Off | On |
| Logitech RGB lighting | Off | On | On |

Change them in FusionFixHub, on fusionfix.io or in the `.cfg` file; there is no settings page inside the game. Changes apply at once, only RGB lighting needs a restart of Dolphin. The texts are in English, French, German, Italian and Spanish.

---

## Known limits

- The game stays 4:3 with black bars at the sides on wider screens, because its backgrounds are pre-rendered 4:3 pictures. There are no field of view, HUD or cutscene border settings. Keep **Graphics > Aspect Ratio** of Dolphin on **Auto** and **Widescreen Hack** off, so the picture isn't stretched
- No movie options or controller icons: the game keeps the button prompts of the GameCube. Set up your controller in Dolphin
- Resolution, anti-aliasing and window modes are settings of Dolphin

---

## Supported versions

The USA, European and Japanese discs. RGB lighting is not available in the Japanese version.

---

## Installation

1. Download the fix archive.
2. Extract it next to `Dolphin.exe` (64-bit), keeping the folders from the archive. If `scripts` has `ResidentEvil2.RE3.Dolphin.FusionFix.asi` from an earlier version that covered both games, delete it.
3. Start the game in Dolphin once; the settings file `scripts/ResidentEvil2.Dolphin.FusionFix.cfg` is created.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

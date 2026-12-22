<div align="center">

<img src="https://thirteenag.github.io/screens/recvxgc/main2.jpg" width="760" alt="Resident Evil Code: Veronica X Fusion Fix (Dolphin)">

**Resident Evil Code: Veronica X Fusion Fix (Dolphin)** adds intro and door skipping, faster door transitions through emulator unthrottling, and Logitech RGB lighting for the GameCube version of the game.

[Website](https://fusionfix.io/games/recvxgc/) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvilCodeVeronica.Dolphin.FusionFix/dllmain.cpp)

</div>

---

## Features

- **Skip intro** — the game starts at the title screen: the licence notice, the violence warning, the logos and the title movie are skipped. The opening movie of a new game still plays.
- **Skip door animations** — the door animation between rooms is skipped; the next room appears as soon as it has loaded.
- **Faster door transitions** — while the next room loads, Dolphin runs at full speed, so room changes finish sooner. Gameplay itself runs at normal speed.
- **Logitech RGB lighting** — [Logitech G LIGHTSYNC](https://www.logitechg.com/innovation/lightsync-rgb.html) keyboards show your condition: green for Fine, orange for Caution, red for Danger, purple when poisoned, with a heartbeat effect. Needs Logitech G HUB.

The fix recognises the USA discs of Resident Evil Code: Veronica X, both disc 1 and disc 2. It works together with the Resident Evil 2 / Resident Evil 3 Fusion Fix in the same Dolphin.

## Installation

1. Download the fix archive.
2. Extract it next to `Dolphin.exe` (64-bit), keeping the folders from the archive.
3. Start the game in Dolphin once; the settings file `scripts/ResidentEvilCodeVeronica.Dolphin.FusionFix.cfg` is created.

## Settings

Change the settings in FusionFixHub, on fusionfix.io or in the `.cfg` file with any text editor. Changes apply at once, also while the game is running; only the RGB lighting needs a restart of Dolphin. There is no settings page inside the game.

| Setting | Vanilla | Recommended (default) | Enhanced |
|---|---|---|---|
| Skip intro | Off | On | On |
| Skip door animations | Off | Off | On |
| Faster door transitions | Off | Off | On |
| Logitech RGB lighting | Off | On | On |

Setting texts are available in English, French, German, Italian and Spanish.

## Known limits

- No widescreen settings: use Dolphin's own widescreen options. Resolution, anti-aliasing and window modes are Dolphin's own settings.
- No movie options or controller icon changes; the game keeps the GameCube's button prompts. Use Dolphin's controller settings for your pad.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

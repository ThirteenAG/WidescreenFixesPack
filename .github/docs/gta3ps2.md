<div align="center">

<img width="760" src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta3ps2/edge32.webp" alt="Callahan Bridge at 32:9 with the radar and health display at opposite edges.">

**Grand Theft Auto III Fusion Fix** expands the PS2 view in PCSX2F and adds a free camera, keyboard and mouse controls and in-game settings.

[Website](https://thirteenag.github.io/wfp#gta3ps2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/tree/master/source/GTA3.PCSX2F.FusionFix)

</div>

---

## Fixes

- **Widescreen** - See more of Liberty City on both sides. The radar stays round and the HUD, menus and loading artwork keep their proportions.
- **Cutscenes** - Moving bars reach the screen edges on ultrawide displays. Long subtitles wrap inside the picture.
- **Weapon sights** - The radar disappears completely when looking through the sniper or rocket sight.
- **New game** - Starting over clears gang model restrictions left by a previous game.

## New Options

<img align="right" width="460" src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta3ps2/constrainten.webp" alt="The Display menu shows the Recommended preset and HUD Aspect Ratio Constraint.">

- **Aspect ratio** - Leave it on Auto and select Stretch in PCSX2F to follow window resizes. Field of view adjusts gameplay from 0.5 to 2.0 without changing scripted shots.
- **HUD size** - Scale the indicators together. HUD Aspect Ratio Constraint brings them closer to the center on wide screens.
- **Cutscene borders** - Choose horizontal bars, vertical bars, both or neither. Both keeps the original letterboxed 4:3 picture. Subtitle size changes the dialogue separately.
- **Disable motion trails** - Removes the trails behind moving objects and keeps the game's color tint.
- **Effects** - Toggle HUD text outlines, speed-related camera shake and the bright squares on nearby vehicles.

<br clear="both">

- **Presets** - Recommended uses modern controls, skips the logos and disables trails at 30 FPS. Vanilla restores the original controls, trails, movies, loading speed and PlayStation buttons. Enhanced enables 60 FPS, longer vehicle camera hold, camera shake and text outlines.
- **Keep station** - Carry your radio station between regular cars.
- **Fast loading** - Temporarily lift the emulator speed limit during startup, restarts, scene loads and island changes. Islands still load separately.
- **PC controls** - Use the keyboard and mouse alongside the pad. See the bindings below.

## Free camera

<img align="left" width="460" src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta3ps2/camera.webp" alt="The camera turns around the player on a street in Portland.">

Turn the view with the right stick under Modern controls or the mouse under PC controls. On foot the camera keeps the direction you choose. In a moving car the view swings back when you release the stick or one second after you stop moving the mouse. Hold car camera gives you two seconds with either control. Disable both control schemes for the original camera.

Hold L2 or the right mouse button to aim over the shoulder with the pistol, Uzi, shotgun, AK-47 or M16. The sniper rifle and rocket launcher keep their own sights.

When a wall pushes the camera close, your character fades out so you can still see ahead.

<br clear="both">

## Before / After

| Original at 16:9 | Fusion Fix at 16:9 |
|---|---|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta3ps2/play.webp" alt="The stretched 16:9 picture makes the radar oval and the car look wider."> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta3ps2/edge16.webp" alt="The corrected 16:9 view shows more of the bridge and keeps the radar round."> |
| The picture stretches across the screen. | The view widens and the radar stays round. |

<img width="760" src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gta3ps2/sixty.webp" alt="Turning the camera and running past a taxi in Portland with 60 FPS enabled.">

**Frame rate** - Choose 30 FPS (default) or 60 FPS in the plugin menu. The clip shows the 60 FPS option at a reduced capture rate.

## Known limits

- 60 FPS isn't held in busy streets. At 3× resolution with EE Cycle Rate at +2, our test PC reached about 60 FPS at the safehouse and 45–56 FPS in traffic. Try +2 for 60 FPS. At +3 the game stalled at startup even without the plugin.
- At 60 FPS, cars can turn and brake a little differently and the Dodo can gain slightly less height. Use 30 FPS for the original handling.
- The camera can pull in quickly when you turn beside a tunnel wall.
- The controller diagram retains its PlayStation illustration. Some prompts still show the original labels. Auto uses Xbox artwork for supported prompts.
- Use the emulator's 4:3 movie setting for the original logos.

## Installation

1. Use the US PS2 disc **SLUS-20062, version 1.40** (CRC `5E115FB6`) and PCSX2F with plugin support and extended memory.
2. Place `GTA3.PCSX2F.FusionFix.elf` in the `PLUGINS` folder beside the PCSX2F executable. Start the game from disc. Save states from other plugin builds can contain old code.
3. Pause and open **Display → Plugins → GTA III Fusion Fix**. Select a row with Up or Down, change it with Left or Right, confirm with Cross and return with Triangle. Skip intro applies at the next boot.
4. Settings are saved in `PLUGINS\GTA3.PCSX2F.FusionFix.cfg`. Restore defaults resets the options separately from key bindings.

### Modern controls

Select the first controller configuration in the game's controls menu.

| Button | On foot | In a vehicle |
|---|---|---|
| L2 / R2 | Aim / fire | Brake / accelerate |
| L1 / R1 | Previous / next weapon | Look left / right |
| Cross / Square | Sprint / jump | Handbrake / change station |
| Right stick | Turn camera | Turn camera |

### Keyboard and mouse

| Action | Default key |
|---|---|
| Move or drive | W A S D |
| Sprint or walk | Shift or Alt |
| Jump or handbrake | Space |
| Enter or exit | F |
| Aim or fire | Right or left mouse button |
| Change weapons | Mouse wheel |
| Zoom the sniper rifle | Mouse wheel or Page Up and Page Down |
| Next or previous radio station | Wheel up or down |
| Special vehicle mission | 2 or Num + |
| Horn | H |
| Change view | V |
| Look behind | C or middle mouse button |

Open **Display → Plugins → Key bindings** and choose a group to change an assignment. Use Left or Right to choose the primary or secondary slot, press Cross, then press the new key. Escape cancels. You can also edit the `[BINDINGS]` section of the configuration file. Each action accepts two key names separated by a comma. You can type PC cheats during play, including `GUNSGUNSGUNS` and `GESUNDHEIT`.

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

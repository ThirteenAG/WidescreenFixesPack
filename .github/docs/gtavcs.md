<div align="center">

<img src="https://thirteenag.github.io/screens/gtavcs/main2.jpg" width="760" alt="Grand Theft Auto: Vice City Stories Fusion Fix (PCSX2F)">

**Grand Theft Auto: Vice City Stories Fusion Fix (PCSX2F)** corrects widescreen aspect ratio, HUD scaling, and field of view, with modern controls and experimental PC controls and cheats.

[Website](https://thirteenag.github.io/wfp#gtavcs) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTAVCS.PCSX2F.FusionFix/main.cpp)

</div>

---

## Fixes

- **Aspect ratio** - uses the emulator's aspect mode at game startup. Fit to Window also follows window resizes during play. The game's own 16:9 HUD layout is used at 16:9 and wider. Force Aspect Ratio in FusionFixHub overrides the emulator ratio.
- **Field of view** - Widens the gameplay view without stretching. Field of View (0.5–2.0) adjusts the gameplay view further without changing cutscenes.
- **HUD** - Keeps HUD elements in proportion at the screen edges. HUD Size changes their size. HUD Aspect Ratio Constraint (Auto, 4:3, 16:9, 21:9, 32:9 or a custom ratio in FusionFixHub) keeps the HUD inside a centered area on wide screens; Auto uses the whole screen.
- **Subtitles size** - Subtitles Size (0.5–2.0) changes the size of the subtitles. They stay centered and wrap to more lines when larger; 1.0 is the original size.
- **Cutscenes** - always keep their 16:9 framing at any aspect ratio: nothing cut off, nothing stretched. Cutscene Borders chooses which bars cover the rest: Off, Letterbox (top and bottom, on screens narrower than 16:9), Pillarbox (sides, on wider screens) or Both. With the bars off the cutscene fills the screen. The bars slide in and out.
- **Menus and map** - the pause menu, map and settings pages keep their proportions on wide screens.
- **Light glows and reticle** - stay round at any aspect ratio.
- **Little Willie camera** - corrected camera distance for the Little Willie helicopter.
- **60 FPS missions** - at 60 FPS, the missions that count frames (Boomshine Blowout, Hose the Hoes, The Exchange, Balls, Farewell to Arms, a truck timer and a Lance mission) keep their original timing, and the rhythm part of In the Air Tonight runs at 30 FPS.
- **60 FPS shooting** - weapons fired by vehicle passengers keep their original rate of fire, and free aim with the pad moves at its original speed.
- **Recruiting** - gang members can be recruited while you aim freely, with a pad or with keyboard and mouse.
- **Vehicle lights** - lit headlights, tail, brake and reverse lights on car and bike bodies. Vehicle Lights is on by default and switches at once; the Vanilla preset turns it off.
- **Keep radio station** (off in every preset) - every vehicle with a radio plays the station you listened to last (or keeps the radio off), instead of a station of its own; police and taxi radios, vehicles with a fixed station, vehicles without a radio and stations set by a mission stay as they are
- **PC controls** - [keyboard and mouse controls](https://youtu.be/EhDviiFHYkE) with mouse camera, rebindable actions, key pictures in prompts and keyboard cheats. A pad keeps working next to them: the device used last drives the game and its prompts.

## Options

- **Modern controls** - drive, aim and shoot with the triggers: R2 accelerates and fires, L2 brakes and targets, L2 + Square reloads, Cross is the handbrake, the d-pad switches weapons, targets and radio stations, and the right stick aims. Help texts name the new buttons. On by default; the Vanilla preset turns it off.
- **Pad camera** - Pad Camera Speed and Invert Pad Y for the right stick camera.
- **Hold vehicle camera** - when you turn the camera with the right stick in a vehicle, it stays there and swings back two seconds after you let go. Off by default; the Enhanced preset turns it on.
- **Frame rate** - 30 or 60 FPS (`MAIN.FPSLimit` in the cfg); 30 FPS by default.
- **Fast loading** - temporarily unthrottles the emulator: Off, Loading screens, or Loading and transitions (default), which also covers the black screens when you enter or leave a building and between scenes.
- **Skip intro** - skips the logo and intro movies at startup.
- **Button icons** - Xbox or Nintendo button pictures in help text and menu hints; Auto uses Xbox buttons; PlayStation keeps the game's own buttons. The emulator can't tell which pad you hold, so choose the set yourself.

![](https://github.com/ThirteenAG/WidescreenFixesPack/assets/4904157/3c1d73d5-a7b0-4def-96f0-c3a439fef078)

## Installation

1. Download the fix archive from this release.
2. Use [PCSX2F](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest) (PCSX2 Fork With Plugins; the fix does not work in regular PCSX2).
3. Extract the plugin archive into the emulator folder, preserving its `PLUGINS` directory.
4. Set the emulator’s aspect ratio or window size, then launch a supported version of the game.
5. If an older `PLUGINS/GTAVCS.PCSX2F.WidescreenFix.elf` or `PLUGINS/GTAVCS.PCSX2F.ImVehLM.elf` is still there, delete it. Both are part of this Fusion Fix now; while one of them is installed, the Fusion Fix stays off and says so on screen.

## Useful information

One version of the game is compatible, **SLUS-21590** (crc: **4F32A11F**).

Ultra-wide screenshot:
![](https://user-images.githubusercontent.com/4904157/165582107-e738c8e7-9393-4b89-975a-701a28a80453.png)

## Settings

The settings are stored in `PLUGINS/GTAVCS.PCSX2F.FusionFix.cfg`, which the fix creates on the first start. Change them in FusionFixHub, on fusionfix.io, or in the game: the Display menu has one **Plugins** entry that opens this fix's page. It has its preset (Vanilla, Recommended, Enhanced), frame rate, field of view, HUD size and aspect ratio, subtitles size, cutscene borders, fast loading, skip intro, vehicle lights, a Controls page (modern controls, pad camera speed, invert pad Y, hold vehicle camera, button icons, keyboard and mouse controls with bindings), and Restore Defaults. A line under the menu describes the selected row. Menu changes apply at once and are saved when the menu closes; Skip Intro applies the next time the game starts, and the menu says so. Changes made on fusionfix.io or in FusionFixHub apply the next time the emulated game starts, or when a save state is loaded.

- **Presets** - Vanilla keeps the original game (cutscene letterbox, intros, normal loading, no vehicle lights, original controls, 30 FPS, PlayStation icons); Recommended is the default (modern controls, 30 FPS, Auto icons), and Enhanced adds 60 FPS and the held vehicle camera. The in-game presets keep your HUD aspect ratio constraint. Restore Defaults returns it to Auto. Field of view, HUD size, subtitles size, keyboard and mouse controls, mouse sensitivity and bindings keep your choice.
- **Restore defaults** - resets the display page to its recommended settings, including field of view, HUD size, HUD aspect ratio constraint and subtitles size. Your choices on the Controls page are preserved.
- **Save states** - after loading a state, the fix reads its settings file again. Missing keys use their startup defaults. Skip Intro keeps the value the game started with.

## Known limits

- **Resolution, anti-aliasing, window modes and Alt+Tab** - handled by the emulator.
- **Videos** - the only videos are the logo and intro movies at startup, which Skip Intro skips. They are decoded straight to the screen; PCSX2F's own FMV aspect ratio setting shows them at 4:3.

# Project2DFX

[Project2DFX](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtavcsps2) is available as a separate plugin.

<img src="https://user-images.githubusercontent.com/4904157/166120612-d05a7258-2187-488c-b408-087511bd93a8.png" width="652px" />

# Vehicle lights

![vehicle lights](https://github.com/ThirteenAG/WidescreenFixesPack/assets/4904157/08128cd6-5801-496d-8ef8-2f6d8f55fdeb)

## Presets and FusionFixHub

- FusionFixHub text: English, French, German, Italian and Spanish.
- Open **Controls → Key bindings** to choose a group. Back returns to the selected group, then to Controls. Reset to defaults on the group list resets keys in **all** groups.
- **Plugin language** sets the group names and patch failure notice to English, French, German, Italian or Spanish. The other plugin menu text stays in English.
- D-pad patch failure notices support English, French, German, Italian and Spanish through Text Language; Automatic uses English.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

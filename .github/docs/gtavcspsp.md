<div align="center">

<img src="https://thirteenag.github.io/screens/gtavcspsp/main2.jpg" width="760" alt="Grand Theft Auto: Vice City Stories Fusion Fix (PPSSPP)">

**Grand Theft Auto: Vice City Stories Fusion Fix (PPSSPP)** adds HUD scaling, right-stick controls, and optional 60 FPS support, and fixes the Little Willie camera and cars disappearing from garages.

[Website](https://thirteenag.github.io/wfp#gtavcspsp) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTAVCS.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - Matches the display shape selected in PPSSPP. You can also choose an aspect ratio on the fix's Display page or in FusionFixHub.
- **Field of view** - Widens the gameplay view for your screen. Gameplay FOV ranges from 0.5 to 2.0. The gameplay FOV multiplier does not change cutscenes.
- **HUD** - Adjust the HUD, radar and multiplayer radar sizes separately. HUD Aspect Ratio Constraint keeps the HUD inside a centered 4:3, 16:9, 21:9 or 32:9 area, or uses the whole screen with Auto. Both radars keep their native anchor inside that area.
- **Subtitles size** - Subtitles Size (0.5–2.0) changes the size of the subtitles. They stay centered and wrap to more lines when larger; 1.0 is the original size.
- **Menu artwork** - Keeps its proportions with black bars at the sides when needed.
- **Cutscene borders** - Choose Off, Letterbox, Pillarbox or Both. Letterbox adds top and bottom bars on narrower screens; Pillarbox adds side bars on wider screens.
- **Videos** - The logo and title videos keep their proportions, with black bars at the sides on wider screens and above and below on narrower ones.

- **Little Willie camera** - Corrects the camera distance for the Little Willie helicopter.
- **Garages** - Prevents saved cars from disappearing from garages.
- **Hovercraft and planes** - Drive off from a standstill at any frame rate, also in White Lies.
- **60 FPS gameplay** - weapons fired by vehicle passengers keep their original rate of fire, free aim moves at its original speed, and the phone shows in the opening scene of Brawn of the Dead.

## Options

- **Dual analog controls** - right-stick camera and aim, with the modern or the original controls.
- **Controls** - Modern Control Scheme (on by default) drives with R and L, aims with L and fires with R; the game's help texts name those buttons.
- **Frame rate** - 30 or 60 FPS (`MAIN.FPSLimit` in the cfg); 30 FPS by default. At 60 FPS, mission timers that depend on the frame rate are adjusted, and the concert mission stays at 30 FPS.
- **Loading** - temporarily unthrottles the emulator during loading (mode 2 also during fades).
- **Skip intro** - skips the startup intros.
- **PC cheats** - enable keyboard cheat codes with PC Cheats.
- **Vehicle lights** - lit headlights, tail, brake and reverse lights on car and bike bodies. Vehicle Lights is on by default; the Vanilla preset turns it off. A change applies the next time the emulated game starts.
- **Keep radio station** (off in every preset) - every vehicle with a radio plays the station you listened to last (or keeps the radio off), instead of a station of its own; police and taxi radios, vehicles with a fixed station, vehicles without a radio and stations set by a mission stay as they are
- **Hold vehicle camera** - when you turn the camera with the right stick in a vehicle, it stays there, so you can look back while driving; it swings back behind the vehicle two seconds after you let go. Off by default (the original camera swings back as you drive); the Enhanced preset turns it on.
- **Controller icons** - Auto (default) uses Xbox 360 artwork. Original PSP, Xbox 360, Xbox One, PlayStation 3/4/5, Nintendo Switch and Steam Deck sets are also available. Scroll through the configuration option in the game's Controls menu, or choose the set on the fix's Game page; both apply at once. Changes made on fusionfix.io or in FusionFixHub apply during gameplay.

![image](https://user-images.githubusercontent.com/4904157/211559646-964ac702-d4e5-45e7-ad26-acb7eb24bdf6.png)

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the directory containing PPSSPP's `memstick` folder, preserving the folders in the archive.
3. Launch the game in PPSSPP.
4. If an older `memstick/PSP/PLUGINS/GTAVCS.PPSSPP.WidescreenFix`, `GTAVCS.PPSSPP.ImVehLM` or `GTAVCS.PPSSPP.GamepadIcons` folder is still there, delete it. All three are part of this Fusion Fix now; while one of them is installed, the Fusion Fix stays off and the PPSSPP diagnostic log identifies the conflicting folder.

## Settings

The fix creates `memstick/PSP/PLUGINS/GTAVCS.PPSSPP.FusionFix/GTAVCS.PPSSPP.FusionFix.cfg` on the first launch. Change them in FusionFixHub, on fusionfix.io, or in the game: the Display menu has one **Plugins** entry that opens this fix's page. It has its preset (Vanilla, Recommended, Enhanced), Display and Camera (aspect ratio, HUD size, HUD aspect ratio constraint, radar size, multiplayer radar size, subtitles size, field of view, cutscene borders), Game (frame rate, fast loading, skip intro, modern controls, PC cheats, vehicle lights, hold vehicle camera, controller icons) and Restore Defaults. Menu changes are saved when the menu closes; skip intro, modern controls and vehicle lights need a restart. Changes made on fusionfix.io or in FusionFixHub are read during gameplay, outside the menus.

- **Presets** - Vanilla keeps the original look (HUD, radar and multiplayer radar at full size, cutscene letterbox, PSP controller icons, intros, normal loading, no vehicle lights, original controls); Recommended is the default; Enhanced adds 60 FPS and the held vehicle camera. The in-game presets keep your HUD aspect ratio constraint. Restore Defaults returns it to Auto.

After updating from an older release, reapply your preferences in FusionFixHub.

## Known limits

- **Resolution, anti-aliasing, window modes and Alt+Tab** - handled by PPSSPP.

# Project2DFX

<details>
  <summary><a href="https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtavcs">Project2DFX</a> is available as a separate plugin</summary>
  <img src="https://user-images.githubusercontent.com/4904157/156879759-6bd08507-f30b-4890-ae69-b0503b998aa6.png" width="652px" />
</details>

# Vehicle lights and controller icons

https://user-images.githubusercontent.com/4904157/218305955-3a8a244f-aae8-456b-a7ef-dac9d5ca7118.mp4

![](https://github.com/ThirteenAG/WidescreenFixesPack/assets/4904157/e3042763-6bf8-419c-ba3a-9bb4e2dfa419)

## Presets and FusionFixHub

- FusionFixHub text: English, French, German, Italian and Spanish.
- The added in-game settings menu is in English only.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/condemned/main.webp" width="760" alt="Condemned: Criminal Origins with the HUD at the screen edges">

**Condemned: Criminal Origins Fusion Fix** corrects the picture on ultrawide screens, adds a field of view setting, window modes and controller support, skips the startup logos and keeps saves in your own Documents folder.

[Website](https://thirteenag.github.io/wfp#condemned) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Condemned.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Taskbar** - The taskbar stays behind the game when its window covers the monitor.
- **Resolution** - more display resolutions in `Config.exe`
- **Aspect ratio** - correct at any aspect ratio
- **HUD** - uses the whole screen, also on screens narrower than 16:9
- **Menus** - menus and their backgrounds keep their proportions; on screens wider than 16:9 they are shown in a centred 16:9 area
- **Frame rate drops** - no drop to roughly 20–30 FPS after several minutes
- **Save folder** - saves and settings are kept in your own Documents folder instead of the public one, so no administrator rights are needed. Saves in the public folder are copied over the first time

---

## New Options

The game has a new page: **Options > Plugins > Condemned Fusion Fix**, in the main menu and in the pause menu. FusionFixHub and fusionfix.io change the same settings.

- **Field of view** - 0.5 to 2.0, up to 150 degrees across. Scripted cameras and the scope zoom keep their own
- **HUD Aspect Ratio Constraint** - Auto uses the whole screen; a ratio such as 16:9 keeps the HUD in a centred area
- **Cutscene borders** - for scenes with black bars: Letterbox keeps them, Pillarbox adds side bars that keep the picture at 16:9 on wider screens, Both does both, Off removes them. **Animated borders** keeps the fade of the bars
- **Movie display** - movies are shown whole, inside the centred 16:9 frame of the game (Original) or as large as the screen allows (Fill, default). The extras and credits videos are shown at 16:9
- **Window mode** - Fullscreen, Windowed at exactly the chosen resolution, or Borderless over the current monitor. Applies at once, no `autoexec.cfg` edit is needed
- **Frame rate limit** - Off, the refresh rate of the monitor (default) or a number of your choice
- **Skip intro** - skips the startup logo videos. On by default
- **Pause in background** - the game pauses while another window is active. Off keeps it running in a window mode
- **Confine cursor** - keeps the cursor inside the game window while the game is active
- **Check for updates** - off by default. On asks fusionfix.io once per start and shows a line on the page of the fix when a newer version is out

### Presets

| Preset | Intro | Cutscene borders | Movies | Frame rate |
|---|---|---|---|---|
| Vanilla | Shown | Those of the game | In the 16:9 frame | That of the game |
| Recommended, Enhanced | Skipped | Side bars added | Fill | Refresh rate of the monitor |

Presets don't change window, input and compatibility settings. The texts are in English, French, German, Italian and Spanish.

---

## Controller

- XInput controllers work through [Xidi](https://github.com/samuelgr/Xidi). Profiles get controller bindings next to those for keyboard and mouse
- If a controller does not respond, set its bindings in the controls menu
- PlayStation and Switch controllers need Steam Input or DS4Windows
- On-screen keyboard - enter profile and save names with a controller. A press on the keyboard switches back to typing
- Prompts and the Controls page name the buttons of the controller after it was used, and keys after the keyboard or mouse. **Controller buttons** picks Auto (Xbox names), Xbox, PlayStation or Nintendo

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/condemned/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/condemned/after.webp" alt="With the fix"> |
| The picture stops at 16:9, with black bars at the sides | The whole ultrawide screen is used |

</div>

### Options compared

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/condemned/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/condemned/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/condemned/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/condemned/fov-15.webp" alt="Field of view: 1.5"> |

</div>

---

## Known limits

- Only cinematic cameras that the game shows with black bars get borders; the others fill the screen, as in the original.
- Alt+Enter switching is not supported; change Window Mode in the menu instead.
- Auto uses English for the in-game settings menu. Select French, German, Italian or Spanish with the text-language setting, then reopen Plugins.
- The bottom hint can retain the game's stock text; help for the selected fix setting appears above it.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/Condemned.FusionFix.cfg` with every setting.
4. Configure the fix in Options > Plugins, on fusionfix.io or in FusionFixHub. Restart when an option requires it.

---

## About the Steam files

From PCGW:
> The Steam version's CondemnedA.Arch00 is noticeably smaller when compared to the retail game. Because of this, and reversed audio files within the .Arch00 file, many sounds are simply missing from the Steam version. In particular, the train sounds at the end of Chapter 3 are missing. The footage from "The Dark" game prototype is also corrupted.

I compared the files and made a separate archive with missing/different files. That way there's no need to download and replace large files.

**Installation**

- Download [Condemned.MissingSteamFilesFix.zip](https://github.com/ThirteenAG/WidescreenFixesPack/releases/download/condemned/Condemned.MissingSteamFilesFix.zip) for a full package **or** [Condemned.MissingSteamFilesFix.Lite.zip](https://github.com/ThirteenAG/WidescreenFixesPack/releases/download/condemned/Condemned.MissingSteamFilesFix.Lite.zip) if you don't care about having retail TheDark_4-5-04.bik and FinalCreds.bik.
- Unpack everything to root directory, replacing **default.archcfg** in the process.

Fusion Fix also contains **default.archcfg**, but they are identical between archives. It is used to make the game load arch00 archives without needing to replace them.

Additionally, visit my [steam guide](https://steamcommunity.com/sharedfiles/filedetails/?id=1593741074) for more info about gamepad support in this game.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

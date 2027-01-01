<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/main.webp" width="760" alt="True Crime: Streets of LA at 16:9">

**True Crime: Streets of LA Fusion Fix** brings correct proportions, sharp menus and a readable HUD to any resolution and aspect ratio, and adds a mouse camera, controller support, anti-aliasing, console gamma, window modes and a frame rate limit.

[Website](https://thirteenag.github.io/wfp#truecrimesola) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TrueCrimeStreetsofLA.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** - **Options > Display > Resolution** lists the resolutions of your monitor (up to 40, those of the shape of your desktop first) and Apply Changes switches at once. A first start uses the desktop resolution. The start-up crash with resolutions the game did not know is fixed
- **Windowed mode** - at desktop resolution the picture fills the monitor and the taskbar stays behind the game
- **Aspect ratio** - wide screens show more at the sides
- **HUD and subtitles** - the HUD sits at the screen edges at any aspect ratio. HUD, texts and subtitles grow with the screen height, so they keep the size they have at 640x480
- **Menus** - title, save, episode, options, pause, map and loading screens keep their 4:3 layout in the middle of the screen at any resolution. The mouse selects the items where they are drawn
- **Story scenes** - scenes with black bars keep their original framing on any screen
- **Videos** - the startup videos and the copyright screen keep their proportions
- **Alt+Tab** - switching away and back works in every window mode
- **Lost display** - the picture no longer stays frozen or black after another program takes over the screen; the game waits and continues
- **Closing the window** - the game quits when its window is closed
- **High polling rate mice** - no longer slow the game down
- **Display scaling** - the full resolution on scaled desktops

---

## New Options

The game has a new page: **Options > Plugins**, before Extras, in the main menu and in the pause menu. FusionFixHub and fusionfix.io change the same settings.

### Picture

- **HUD scale**, **Subtitle scale** - 0.5 to 2.0; 1.0 is the size at 640x480
- **HUD Aspect Ratio Constraint** - Auto keeps the HUD at the screen edges; a ratio such as 16:9 or 4:3 keeps it in a centred area
- **Field of view** - 0.5 to 2.0 for the camera of the game, up to 150 degrees across. Story scenes keep their own
- **Anti-aliasing** - SMAA smooths the edges of the 3D picture; the HUD and menus stay sharp
- **Console gamma** - the deeper contrast of the Xbox 360 gamma curve. Off by default, on in Enhanced
- **Cutscene borders** - Both keeps the original framing. Letterbox keeps the bars above and below and shows more at the sides. Pillarbox keeps the original 4:3 picture between side bars. Off fills the screen. **Animated cutscene borders** lets the bars slide in and out as in the original
- **Movie framing** - Original shows the whole video inside the centred 4:3 frame, Fill fits it to the screen
- **Window mode** - Fullscreen, Windowed at exactly the chosen resolution, or Borderless at the desktop resolution. Needs a restart

### Game

- **Frame rate limit** - 60 by default; 0 is unlimited, -1 uses the refresh rate of the monitor
- **Skip intro** - starts at the title screen, past the logo videos. On by default, needs a restart
- **Pause in background** - the game pauses while another window is active. Off keeps it running in Windowed and Borderless mode; Fullscreen always pauses. Controller input is ignored until the game is focused again
- **Confine cursor** - keeps the cursor inside the game window while the game is active
- **Check for updates** - off by default. On asks fusionfix.io once per start whether a newer version is out; FusionFixHub opens when you close the game
- **Resolution width / height** - a fixed startup resolution, in the `.cfg` file or the text editor of FusionFixHub. 0 uses the resolution saved by the game

### Presets

| Preset | Intro | Cutscene borders | Logo videos | Frame rate | SMAA | Console gamma |
|---|---|---|---|---|---|---|
| Vanilla | Shown | As in the original | With black bars | Unlimited | Off | Off |
| Recommended | Skipped | Side bars added | Fitted to the screen | 60 FPS | On | Off |
| Enhanced | Skipped | Side bars added | Fitted to the screen | 60 FPS | On | On |

FusionFixHub keeps your window, resolution and mouse settings when it applies a preset; a preset exported from fusionfix.io starts from the defaults for them.

The texts are in English, French, German, Italian and Spanish.

---

## Controls

### Mouse camera

- **On foot and in cars** - the mouse turns the camera around Nick (normal, fight and stealth mode) and around the car. It stays in front of walls and obstacles and above the ground
- **Return delay** - after 5 seconds without mouse movement (adjustable) the camera of the game takes over again. Looking back, story scenes and mission cameras always show the view of the game
- **Aiming** - in guns mode and in precision targeting (the slow-motion crosshair) the mouse turns the aim directly, so a quick flick turns as far as a slow move
- **Mouse camera speed** - 0.1 to 5.0. **Invert mouse look** reverses the vertical movement
- **Mouse steering** - the option of the game, now off by default so the mouse turns the camera in cars. The Controls menu of the game still turns it on

### Controller

The PC version only reads keyboard and mouse. The fix adds any XInput controller without setup, and the keyboard and mouse keep working alongside. PlayStation and Switch controllers work through Steam Input or DS4Windows.

| | On foot | In a car | Menus |
|---|---|---|---|
| Left stick | Move | Steer | Move the selection |
| Right stick | Camera, aim | Camera, precision targeting | |
| A | Jump | Handbrake | Confirm |
| B | Kick | Horn | Back |
| X | Punch | Siren | |
| Y | Commandeer / leave car | Leave car | |
| Right trigger | Fire / aim guns | Accelerate | |
| Left trigger | Block | Brake / reverse | |
| RB | Grab, frisk, pick up, throw | Fire | |
| LB | Cover | Rear view | |
| Left stick click | Reload | | |
| Right stick click | Centre camera | Car camera | |
| D-pad | Up flash badge, down arrest, left fight mode, right gun mode | Up flash badge, right next radio track, left and down switch the locked target | Move the selection |
| Start | Pause menu, skip scenes | Pause menu | |
| Back | City map | City map | |

- The right stick turns the camera and the aim the way it is pushed, faster the further it is tilted. Outside gun mode, up and down move the camera closer and further away. In a car it turns the camera around the car, with the return delay of the mouse
- In precision targeting both sticks aim, the right one faster
- Hints and help texts name the buttons of the controller while it is in use. **Controller buttons** picks Xbox, PlayStation or Nintendo names (Auto uses Xbox names)
- Dead zones of both sticks, camera response and vertical inversion can be set in FusionFixHub or the settings file

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/main.webp" alt="With the fix"> |
| The original 4:3 picture | 16:9: more of the street at the sides |

</div>

### Options compared

<div align="center">

| HUD scale: 1.0 | HUD scale: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/hud-10.webp" alt="HUD scale: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/hud-15.webp" alt="HUD scale: 1.5"> |

</div>

<div align="center">

| Field of view: 1.0 | Field of view: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/fov-10.webp" alt="Field of view: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/fov-15.webp" alt="Field of view: 1.5"> |

</div>

<div align="center">

| Console gamma: Off | Console gamma: On |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/gamma-off.webp" alt="Console gamma: Off"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/gamma-on.webp" alt="Console gamma: On"> |

</div>

---

## Supported versions

`TrueCrime_.exe` and `TrueCrimeMB.exe`, the later build of the Eastern European editions.

---

## Installation

1. Download the fix archive from this release.
2. Extract it into the game folder, beside the game executable, keeping the folders in the archive. The loader is named `d3d8.dll` and needs its `d3d8.ini`.
3. Start the game once to create `scripts/TrueCrimeStreetsofLA.FusionFix.cfg` with every setting.
4. Configure the fix in the game under Options > Plugins, in FusionFixHub or on fusionfix.io. Restart when an option requires it.
5. If an older version of the fix installed `Xidi.32.dll`, `Xidi.ini` and `dinput8.dll`, they are no longer needed.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/truecrimesola)** - raindrops on the camera while it rains in True Crime: Streets of LA.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/truecrimesola)

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/truecrimesola/rain-droplets.webp" width="760" alt="True Crime: Streets of LA with Fusion Rain Droplets">

</div>

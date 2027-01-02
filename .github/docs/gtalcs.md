<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/main.webp" width="760" alt="Grand Theft Auto: Liberty City Stories at 16:9">

**Grand Theft Auto: Liberty City Stories Fusion Fix (PCSX2F)** corrects the widescreen picture, HUD and menus and adds 60 FPS, modern pad controls, keyboard and mouse controls with cheats, vehicle lights and Xbox or Nintendo button icons.

[Website](https://thirteenag.github.io/wfp#gtalcs) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTALCS.PCSX2F.FusionFix/main.cpp)

</div>

---

## Fixes

- **Widescreen** - the view follows the aspect ratio of the emulator and shows more at the sides instead of stretching. With the window-proportional mode of the emulator it follows window resizes
- **HUD** - keeps its proportions at the screen edges
- **Free-aim reticle and light glows** - stay round at any aspect ratio
- **Menus and map** - keep their 4:3 proportions; full-screen artwork is shown whole with black sides
- **Cutscenes** - keep their 16:9 picture at any aspect ratio: nothing cut off, nothing stretched
- **60 FPS** - sound effects, streamed audio and free aim with the pad keep their original speed
- **Phone calls** - characters who answer the phone while falling or landing hold the phone instead of talking into an empty hand

---

## New Options

The Display menu has a new entry, **Plugins**, with the page of the fix. A line under the menu describes the selected row, and changes apply at once.

### Controls

<table>
<tr>
<td width="58%" valign="middle">

- **Modern controls** - drive, aim and shoot with the triggers. On by default
- **Button icons** - Xbox, PlayStation or Nintendo buttons in help texts and menus. Auto uses Xbox; the emulator can't tell which pad you hold, so choose the set yourself
- **Pad camera** - **Pad Camera Speed** and **Invert Pad Y** for the right stick
- **Hold vehicle camera** - the camera you turn with the right stick in a vehicle stays and swings back two seconds after you let go. Off by default, on in Enhanced

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/icons-xbox.webp" width="360" alt="The Display menu with the Plugins entry and Xbox buttons">

Plugins in the Display menu, with Xbox buttons

</td>
</tr>
</table>

- **Keyboard and mouse** - mouse camera and aim, actions you can bind, key pictures in help texts and menus, and typed cheats. A pad keeps working beside them: the device used last drives the game and its prompts. Off by default

<details>
<summary>Buttons of the modern controls</summary>

| Button | Action |
| --- | --- |
| R2 | Accelerate, fire |
| L2 | Brake, target |
| Cross | Handbrake |
| D-pad | Switch weapons, targets and radio stations |
| Right stick | Aim |
| L1, R1 | Look left, look right |
| L1 and R1 together, or R3 | Look behind |

Help texts name the new buttons.

</details>

<details>
<summary>Typed cheats (with keyboard and mouse controls on, type the word while playing)</summary>

| Cheat | Word |
| --- | --- |
| Weapons 1, 2, 3 | THUGSTOOLS, PROFESSIONALTOOLS, NUTTERTOOLS |
| Money | ALWAYSCARRYCASH |
| Armor | PRECIOUSPROTECTION |
| Health | ASPIRINE |
| Wanted level up | YOUWONTTAKEMEALIVE |
| Never wanted | LEAVEMEALONE |
| Weather: sunny, clear, overcast, rain, fog | SKINCANCERFORME, TOODAMNHOT, ILIKESCOTLAND, ILOVESCOTLAND, PEASOUP |
| Rhino | GIVEUSATANK |
| Trashmaster | RUBBISHCAR |
| Destroy all vehicles | BANGBANGBANG |
| Change outfit | ILIKEDRESSINGUP |
| Faster clock | TIMEFLIESWHENYOU |
| Pedestrians attack you | NOBODYLIKESME |
| Pedestrians riot | ITSALLGOINGMAAAD |
| Pedestrians have weapons | WEAPONSFORALL |
| Faster, slower gameplay | ONSPEED, BOOOOORING |
| Perfect traction | CORNERSLIKEMAD |
| Cars drive on water | SEAWAYS |
| Green traffic lights | GREENLIGHT |
| Aggressive traffic | MIAMITRAFFIC |
| Suicide | ICANTTAKEITANYMORE |

</details>

### Picture and sound

- **Frame rate** - 30 FPS (default) or 60 FPS, on in Enhanced
- **Field of View** - 0.5 to 2.0, without changing cutscenes
- **HUD Size** - 0.5 to 1.5
- **HUD Aspect Ratio Constraint** - keeps the HUD inside a centred area on wide screens: 4:3, 16:9, 21:9, 32:9 or a custom ratio in FusionFixHub. Auto (default) uses the whole screen
- **Subtitles Size** - 0.5 to 2.0; larger subtitles stay centred and wrap to more lines
- **Cutscene Borders** - Letterbox (above and below, on screens narrower than 16:9), Pillarbox (at the sides, on wider screens), Both (default) or Off, where the cutscene fills the screen. The bars slide in and out
- **Force Aspect Ratio** - sets an aspect ratio instead of following the emulator, in FusionFixHub
- **Vehicle Lights** - lit headlights, tail, brake and reverse lights on the bodies of cars and bikes. On by default
- **Disable motion trails** removes trails behind moving objects and keeps the game's color tint. Enabled by default. Turn it off or select Vanilla to use the original effect.
- **Fast loading** - the emulator runs without its speed limit while the game loads. On by default
- **Skip Intro** - skips the logo movies and the opening title sequence. On by default
- **Keep radio station** - every vehicle with a radio plays the station you listened to last, or keeps the radio off. Police radios, the bikes that always play Lips 106 and stations set by a mission stay as they are. Off by default; the row is in the Audio menu, above Radio Station
- **Preset** - Vanilla keeps the original game: letterbox in cutscenes, blur, intros, normal loading, no vehicle lights, original controls, 30 FPS and PlayStation icons. Recommended is the default; Enhanced adds 60 FPS and Hold vehicle camera. Presets keep your HUD Aspect Ratio Constraint
- **Restore Defaults** - also sets HUD Aspect Ratio Constraint to Auto and Field of View, HUD Size and Subtitles Size to 1.0

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/before.webp" alt="Without the fix"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/main.webp" alt="With the fix"> |
| 16:9: the view is cut off above and below | More of the room above, below and at the sides |

</div>

### Options compared

<div align="center">

| Cutscene Borders: Off | Cutscene Borders: Both |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/borders-off.webp" alt="The cutscene across the whole screen"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/borders-both.webp" alt="The original picture with bars"> |

</div>

<div align="center">

| Field of View: 1.0 | Field of View: 1.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/fov-10.webp" alt="Field of View 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/fov-15.webp" alt="Field of View 1.5"> |

</div>

<div align="center">

| Button icons: PlayStation | Button icons: Nintendo |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/icons-playstation.webp" alt="Menu footer with PlayStation buttons"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtalcs/icons-nintendo.webp" alt="Menu footer with Nintendo buttons"> |

</div>

---

## Known limits

- Resolution, anti-aliasing and window modes are handled by the emulator
- The startup logo movies and the title sequence are not framed by the fix. Set the FMV aspect ratio of PCSX2F to 4:3 to keep their shape
- The Controls page keeps the PlayStation 2 controller picture of the game
- Open **Controls → Key bindings** to choose a group. Back returns to the selected group, then to Controls. Reset to defaults on the group list resets keys in **all** groups.
- **Plugin language** sets the group names and patch failure notice to English, French, German, Italian or Spanish. The other plugin menu text stays in English. FusionFixHub supports all five languages.

---

## Supported version

Grand Theft Auto: Liberty City Stories for PlayStation 2:

- **SLUS-21423** (crc: **7EA439F5**)

---

## Installation

1. Get [PCSX2F](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest) (PCSX2 Fork With Plugins).
2. Download the `.zip` from this release and extract it into the emulator folder, keeping its `PLUGINS` folder.
3. Set the aspect ratio or the window size in the emulator, then start the game.
4. Change the settings under **Plugins** in the Display menu, on fusionfix.io, in FusionFixHub or in `PLUGINS/GTALCS.PCSX2F.FusionFix.cfg`, which the fix creates on its first start. Changes made outside the game apply at its next start or when a save state is loaded; Skip Intro applies at the next start.

> [!NOTE]
> If an older `PLUGINS/GTALCS.PCSX2F.WidescreenFix.elf` or `PLUGINS/GTALCS.PCSX2F.ImVehLM.elf` is still there, delete it. Both are part of this Fusion Fix now; while one of them is installed, the Fusion Fix stays off and says so on screen.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Project2DFX

<div align="center">

**[Project2DFX](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtalcsps2)** - distant lights for Liberty City Stories, as a separate plugin.

[Download](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtalcsps2)

</div>

---

## Also check out: Fusion Rain Droplets

<div align="center">

**[Fusion Rain Droplets](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/pcsx2f)** - raindrops on the camera while it rains in Liberty City Stories.

[Download](https://github.com/ThirteenAG/FusionRainDroplets/releases/tag/pcsx2f)

</div>

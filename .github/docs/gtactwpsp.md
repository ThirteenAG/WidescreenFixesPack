<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/main.webp" width="760" alt="Third-person driving in Chinatown Wars">

**Grand Theft Auto: Chinatown Wars Fusion Fix (PPSSPP)** corrects widescreen aspect, HUD and video scaling, and adds an intro skip, control remapping, controller icons, an optional third-person camera, and radio and mission options for the game.

[Website](https://thirteenag.github.io/wfp#gtactwpsp) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTACTW.PPSSPP.FusionFix/main.cpp)

</div>

---

## Fixes

- **Aspect ratio and camera** - Wider screens keep the original vertical view and show more of the city at the sides. Screens narrower than 16:9 (4:3, 5:4) keep the full original width and show more above and below. Force Aspect Ratio lets you choose another display shape.
- **FOV factor** - Scales the gameplay view from 0.5 to 2.0; higher values show more of the city around you. Story scenes keep their own framing.
- **HUD** - In Auto the radar, clock, weapon, money and other HUD parts sit at the real screen edges with their original proportions; notifications and button help stay centred. A HUD Aspect Ratio Constraint of 4:3, 16:9, 21:9 or 32:9 keeps them in a centred area. HUD scale shrinks the HUD around its edge anchors (0.5 to 1.0). On narrow screens the HUD is scaled to the screen width, so nothing is cut off.
- **PDA, map, apartment, menus and minigames** - Keep their original proportions, centred, with black bars at the sides on wide screens and above and below on narrow ones. The map extends to the full screen width.
- **Story scenes** - Comic panels keep their original proportions. Letterbox keeps the native cinematic bars above and below the picture. Pillarbox adds side bars to preserve the PSP framing on wider screens. Both combines these modes. Off fills the screen during in-engine shots and places the subtitles over the picture.
- **Movies** - Movies are shown whole, with black bars where the screen shape differs. They are made for the PSP screen, so there is no separate movie setting.

---

## Third-person driving camera

<table>
<tr>
<td width="58%" valign="middle">

- **D-pad Right** while driving switches between the overhead and the third-person view
- The **right stick** adjusts tilt and height while keeping the vehicle in view. Bind the right analog stick in the control mapping of PPSSPP
- **D-pad Up** resets both adjustments
- The camera choice and view are saved. The option turns off the cinematic camera of the game

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/overhead.webp" width="360" alt="The original view from above">

The original view from above

</td>
</tr>
</table>

---

## Options

- **Skip intro** - End the startup logo movie once initial loading has finished. Required startup notices remain visible.
- **Modern controls** - Use the mapped R/L shoulder buttons for acceleration/fire and braking/aiming. PDA and minigame controls stay native.
- **Controller icons** - Button prompts show the face buttons and D-pad of an Xbox 360, Xbox One, PlayStation 3/4/5, Nintendo Switch or Steam Deck controller. Choose the set that matches the controller you use in PPSSPP; the emulated game cannot detect it. Auto uses Xbox 360 icons, PSP keeps the original icons. L, R, Start and Select keep their PSP artwork.
- **Radio** - Enable the radio in emergency vehicles.
- **Fast loading** - Temporarily unthrottle the emulator during loading screens and PDA transitions.
- **Xin missions** - Make the Xin missions available in the replay board. This experimental override can cause bugs; use it after completing the other missions.

Display, HUD, cutscene border, controller icon, modern controls and fast loading changes apply about a second after the settings file is saved, or when gameplay resumes after the PDA or a menu. Skip intro, the third-person camera, radio and the Xin missions apply the next time the emulated game starts.

**Vanilla** shows the intro, uses the original controls and PSP icons, keeps the radio and loading as in the original and uses the game's own cinematic bars (Letterbox). **Recommended** (the defaults) and **Enhanced** skip the intro, turn on modern controls, Auto controller icons, radio in all vehicles and fast loading, and use Both for cutscene borders. Presets keep your HUD Aspect Ratio Constraint, third-person camera, FOV factor and HUD scale. The experimental Xin replay option is under Compatibility and is not changed by presets.

The texts of the fix are in English, French, German, Italian and Spanish.

---

## Options compared

<div align="center">

| Original camera | Third-person driving camera |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/overhead.webp" alt="Original camera"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/main.webp" alt="Third-person driving camera"> |

</div>

<div align="center">

| HUD Aspect Ratio Constraint: Auto | HUD Aspect Ratio Constraint: 4:3 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/hud-auto.webp" alt="The HUD at the screen edges"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/hud-43.webp" alt="The HUD inside a centred area"> |

</div>

<div align="center">

| HUD scale: 1.0 | HUD scale: 0.5 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/scale-10.webp" alt="HUD scale: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/scale-05.webp" alt="HUD scale: 0.5"> |

</div>

<div align="center">

| FOV factor: 1.0 | FOV factor: 2.0 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/fov-10.webp" alt="FOV factor: 1.0"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/fov-20.webp" alt="FOV factor: 2.0"> |

</div>

<div align="center">

| Controller icons: Xbox 360 | Controller icons: PlayStation 4 |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/icons-xbox.webp" alt="Controller icons: Xbox 360"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/gtactwpsp/icons-playstation.webp" alt="Controller icons: PlayStation 4"> |

</div>

---

## Known limits

- The game runs at its original frame rate of 30 FPS. Its whole simulation advances one fixed step per frame, so a higher frame rate would make the entire game run faster.
- Scripted camera shots during gameplay keep the game's own bars and use the widened view; cutscene borders apply to story scenes.
- Controller icons replace the button symbols in text and help prompts. Minigame artwork with PSP buttons drawn in, such as the hot-wiring screen, keeps them.
- If the game version is not supported, the fix does not install and says so in PPSSPP's log.
- The PDA can't show plugin settings, so they are in FusionFixHub, on fusionfix.io and in the `.cfg` file.
- Resolution, anti-aliasing, window size and controller bindings are PPSSPP's settings.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the directory containing PPSSPP's `memstick` folder, preserving the folders in the archive.
3. Enable plugins in PPSSPP and keep the supplied `plugin.ini` and the `icons` folder next to the plugin.
4. Launch the game in PPSSPP once to create `memstick/PSP/PLUGINS/GTACTW.PPSSPP.FusionFix/GTACTW.PPSSPP.FusionFix.cfg`.
5. Change settings in FusionFixHub, on the website or in the `.cfg` file.

> [!TIP]
> Set the display layout of PPSSPP to stretched to the window or screen; the fix follows its shape.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

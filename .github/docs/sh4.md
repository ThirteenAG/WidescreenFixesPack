<div align="center">

<img src="https://thirteenag.github.io/screens/sh4/main2.jpg" width="760" alt="Silent Hill 4: The Room Fusion Fix">

**Silent Hill 4: The Room Fusion Fix** adds widescreen support, a modern camera, analog controller movement and settings in the game's Options screen.

[Website](https://thirteenag.github.io/wfp#sh4) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SilentHill4.FusionFix/dllmain.cpp)

</div>

## Fixes

- **Widescreen** — The 3D view widens with the screen (Hor+). The interface, text, menus and pictures stay in a centred 4:3 area; blur, depth of field, glow, full-screen fades and effects placed in the 3D world cover the whole screen, and the peepholes and the door scope get black sides. Movies are fitted whole into the screen.
- **Cutscenes** — Play at 30 FPS instead of 15 (the GOG release already does).
- **Sound and shadows** — The game's hardware check no longer fails on current PCs, so sound effects and real-time shadows stay on and the resolution list isn't limited.
- **Stereo** — The Stereo sound setting works; before, sounds played in mono.
- **Languages** — The French, German, Italian and Spanish texts in the game can be chosen in the Options.
- **Stability** — No registry needed, and no reset to 640x480 after a crash.

## Installation

Extract the release archive beside `Silent Hill 4.exe`, preserving its folders. Launch the game to create `scripts/SilentHill4.FusionFix.cfg`. Settings are also available in FusionFixHub and on fusionfix.io. Restart when an option requires it.

The original PC release and the GOG release are both supported. On the GOG release the archive's `dinput8.dll` replaces GOG's input wrapper, so Xidi handles controllers; keep GOG's `d3d8.dll`. The fix's display mode and resolution take precedence over the display setting in GOG's DirectX settings (`dxcfg.exe`); its other settings still apply.

## Settings

The fourth Options page, **Plugins**, lists installed plugins with settings. Open **Fusion Fix** to change its options. Each list scrolls a row at a time with Up and Down or the mouse wheel, Home and End go to its ends, and categories open their own list; Back returns to the list you came from. The shoulder buttons or the page arrows switch to the other Options pages. **Preset** selects Vanilla, Recommended or Enhanced; **Restore Defaults** resets that plugin's settings. F1 or the map button opens the selected option's complete description. A separate notice identifies changes that need a restart. The Vanilla preset selects the classic camera; Recommended and Enhanced select the modern one.

- **Display** chooses fullscreen, a framed window or borderless mode. Alt+Enter switches between fullscreen and the last window mode. Gamma also works in a window.
- **Resolution** in the game's own Options lists the monitor's resolutions and changes when you accept the Options. A borderless window always uses the desktop resolution.
- **Camera** retains the classic view or enables the modern camera outside the apartment, with speed, inversion, distance and field of view controls.
- **Texture filtering** sharpens world textures seen at an angle (anisotropic filtering, up to 16x).
- **Gameplay FOV** uses 1.0 as neutral and limits widening to 150 degrees across. Aiming and scripted camera shots retain their own projection.
- **Cutscene borders** — Off fills the screen; Letterbox keeps the original top and bottom bars; Pillarbox keeps the 4:3 framing on wider screens; Both combines them.
- **HUD Aspect Ratio Constraint** moves the health, charge and interaction indicators to the screen edge or a centered aspect-ratio box. Other interface elements retain their centered layout.
- **Intro** skips the startup logos and goes straight to the title screen (Skip by default; restart to apply).
- **Pause in background** pauses gameplay while the game window is inactive.
- **Confine cursor** keeps the pointer inside the active game window and releases it on focus loss, window dragging or system menus.
- **Controller icons** offers Auto/Xbox, PlayStation and Nintendo. Auto uses Xbox; the other families are selected manually. Artwork applies to controller-binding fields.
- **Check for Updates** is off by default. When enabled, available updates appear in the native Options screen.

The archive includes Xidi with its built-in XInput backend. Other controllers can use Steam Input or DS4Windows. Existing custom bindings are retained; the modern default layout replaces the retail layout when it is still unchanged. Analog movement and the modern camera use the game's controller input.

## Known limits

- The HUD aspect ratio setting does not reposition the complete inventory or every interface element.
- Hardcoded controller instructions retain the game's text; keyboard and mouse binding labels stay native.
- The frame rate stays at 30 FPS. The game runs one step of its logic (movement, animation, enemies, cutscenes) for every frame it draws, 30 times a second, so a higher frame rate would make the whole game faster.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

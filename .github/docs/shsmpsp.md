# Silent Hill: Shattered Memories Fusion Fix (PPSSPP)

[Source](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SilentHillShatteredMemories.PPSSPP.FusionFix/main.cpp)

Widens the 3D view without stretching, keeps text, menus, the phone and movies in proportion, adds dual analog controls and skips the startup screens.

## Features

- **Camera and FOV** — Wider screens show more at the sides, narrower ones more above and below. FOV factor scales the 3D view from 0.5 to 2.0.
- **Text, menus and phone** — Prompts, menus, the phone, the map and printed pages keep their original proportions in the middle of the screen. Fades, tape noise and other full-screen effects reach the real edges. HUD scale makes text, prompts and menus smaller (0.5 to 1.0).
- **Lens flare and light glows** — Keep their shape and stay at their light on every screen.
- **Cutscene borders** — Letterbox keeps the original bars above and below, Pillarbox keeps the original 16:9 picture with bars at the sides, Both combines them, Off fills the screen. The bars can slide as in the original or appear at once.
- **Movies** — Shown whole and in proportion.
- **Dual analog controls** — The left stick walks and sidesteps, the right stick turns Harry and aims the camera and flashlight.
- **Skip intro** — Goes straight to the title screen, past the notices and logo videos.
- **Full processor speed** — The game no longer lowers the PSP's processor speed in menus and movies to save the battery.
- **Controller icons** — Prompts, menus and the keys of Harry's phone can show Xbox, PlayStation or Nintendo buttons.
- **Faster loading** — PPSSPP runs without its speed limit while the title menu loads. Works together with Skip intro.

## Supported version

Silent Hill: Shattered Memories for PSP:

- USA, ULUS10450

## Installation

1. Extract the fix archive into the folder that contains PPSSPP's `memstick` folder, keeping its folders.
2. Enable plugins in PPSSPP and keep the supplied `plugin.ini` next to the plugin.
3. Start the game once to create `memstick/PSP/PLUGINS/SilentHillShatteredMemories.PPSSPP.FusionFix/SilentHillShatteredMemories.PPSSPP.FusionFix.cfg`.
4. Change settings in FusionFixHub, on the website or in the `.cfg` file.

FOV factor, HUD scale, cutscene borders and aspect ratio apply while playing. Skip intro, dual analog controls and Controller icons require a restart of the emulated game.

## PPSSPP settings

For Auto, set the display layout you want in PPSSPP (stretched to the window or screen); the fix follows its shape. Aspect ratio in the Hub or `.cfg` can force a `W:H` value instead. Resolution, anti-aliasing, window size and controller bindings are PPSSPP's settings. If no right-stick action is bound in PPSSPP, the fix reads the controller's right stick directly.

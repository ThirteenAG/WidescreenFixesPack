# Midnight Club 3 DUB Edition Fusion Fix (PPSSPP)

[Source](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/MidnightClub3.PPSSPP.FusionFix/main.cpp)

Widens the 3D view without stretching, keeps the race HUD at the screen edges, keeps menus, loading screens and movies in proportion, runs races at 60 FPS if you want, and adds a right-stick chase camera and a settings page in the pause menu.

## Features

- **Camera and FOV** — Wider screens keep the original vertical view and show more at the sides; 4:3 shows a little less at the sides. FOV factor scales the 3D view from 0.5 to 2.0.
- **HUD** — In Auto the minimap, speedometer, timer, lap counter, position and other race HUD parts sit at the real screen edges with their original proportions. A 4:3, 16:9, 21:9 or 32:9 HUD box keeps them in a centered area. HUD scale resizes the HUD around its edge anchors (0.5 to 1.5).
- **Menus and loading screens** — In-game menus, the garage, the navigation map, loading screens and prompts stay centered and keep their original proportions. Panels, bands and backgrounds continue to the real edges of the screen. Loading screens get black bars at the sides instead of the last 3D frame.
- **Race opening fly-by** — Cutscene borders keep the fly-by camera framed like the original: Pillarbox adds side bars on screens wider than 16:9, Letterbox adds bars above and below on narrower screens, Both does both. Off fills the screen with a wider view.
- **Movies** — Movies are shown whole, with bars where the screen shape differs.
- **Frame rate** — 30 FPS is the original race rate. 60 FPS draws races and free roam at double the rate with the game speed unchanged.
- **Dual analog camera** — The right stick turns the chase camera around the car at the chosen camera speed; pulling back looks behind. Shortly after the stick is released, the camera eases back behind the car. The first-person view and the game's own camera buttons stay as they are.
- **Skip intro** — Skips the Rockstar, developer and opening videos at startup.

## Supported version

Midnight Club 3: DUB Edition for PSP:

- USA, ULUS10021

## Installation

1. Extract the fix archive into the folder that contains PPSSPP's `memstick` folder, keeping its folders.
2. Enable plugins in PPSSPP and keep the supplied `plugin.ini` next to the plugin.
3. Start the game once to create `memstick/PSP/PLUGINS/MidnightClub3.PPSSPP.FusionFix/MidnightClub3.PPSSPP.FusionFix.cfg`.
4. Change settings in the pause menu, in FusionFixHub, on the website or in the `.cfg` file.

## In-game settings

During a race or free roam, press Start and choose **Plugins**. The first row opens the settings, **Help** explains every setting. Cross changes the selected value (values cycle), **Back** returns.

FOV factor, HUD aspect ratio, HUD scale, cutscene borders, frame rate and camera speed apply immediately. Changes made in FusionFixHub or the `.cfg` file also update the game and the open Plugins page. Skip intro and the dual analog camera require a restart.

**Vanilla** keeps the intro, the original camera controls and 30 FPS. **Recommended** skips the intro and turns on the right-stick camera. **Enhanced** also runs races at 60 FPS. Presets keep your selected HUD ratio, FOV factor, HUD scale and camera speed.

The pages follow the PSP system language (English, French, German, Italian or Spanish). To choose a language, set `TextLanguage` in the `.cfg` file or FusionFixHub and restart the emulated game.

## PPSSPP settings

For Auto, set the display layout you want in PPSSPP (stretched to the window or screen); the fix follows its shape. Aspect ratio in the Hub or `.cfg` can force a `W:H` value instead. Resolution, anti-aliasing, window size and controller bindings are PPSSPP's settings. At startup the fix checks PPSSPP's control mappings and reads the controller's right stick directly if no right-stick action is bound.

## Known limits

- Cutscene borders apply to the race opening fly-by; other scripted scenes use the widened view.
- Button prompts keep the PSP artwork.

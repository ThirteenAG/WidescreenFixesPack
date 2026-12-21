<div align="center">

<img src="https://thirteenag.github.io/screens/da4/main2.jpg" width="760" alt="Deer Avenger 4 Fusion Fix">

**Deer Avenger 4 Fusion Fix** corrects the main camera aspect ratio for widescreen displays.

[Website](https://thirteenag.github.io/wfp#da4) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/DeerAvenger4.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Aspect ratio** - Correct widescreen aspect ratio scaling; the cave and the hunting levels show more at the sides (Hor+), also after the window is resized.
- **HUD** - The main gameplay HUD keeps its proportions and sits at the screen edges.
- **Screens** - Loading pictures, the pause menu and the cave's dialogs keep their 4:3 design in the middle of the screen.
- **Movies** - Full-screen movies keep their 4:3 aspect and colours in windowed modes, with black bars at the sides on wider screens.
- **Large windows** - Windows wider than 2048 pixels render normally.
- **Launcher** - The launcher stays readable at high display scaling and lists 32-bit display modes, so the game starts on systems that no longer offer 16-bit modes.

## Options

- **Gameplay Field of View** - Use 1.0 for the intended view, a larger value for a wider view or a smaller value for a narrower view. Changes apply immediately during gameplay. Aiming, scripted views and the hub keep their own framing.
- **HUD aspect ratio** - Keep side-anchored HUD elements within the chosen screen shape. Automatic uses the full screen width. Applies immediately.
- **Window Mode** - Choose Fullscreen, Windowed or Borderless, then restart. Windowed modes require support from the selected graphics adapter. The window starts at the selected client resolution and can be resized; the game keeps drawing while the window is dragged, resized or snapped. A window larger than the desktop extends beyond the screen.
- **Frame Rate Limit** - Limits frames per second: Monitor refresh rate (the game's own pace, default), a number from 30 to 1000, or Unlimited. Changes apply immediately. The game moves everything by the measured frame time, so its speed is the same at any limit.
- **Skip Intro** - Skip startup movies while retaining later movies.
- **Confine Cursor** - Keep the pointer inside the active game window; it is released when the game loses focus.
- **Pause on Focus Loss** - Pause gameplay while another window is active. Turn it off to keep gameplay running; sound stays muted until the game regains focus.
- **Controller** - An Xbox or other XInput controller works everywhere, through the bundled Xidi. In the launcher the D-pad or left stick moves between the boxes and buttons (LB/RB too) and changes the selected entry, A presses a button or opens a list, B closes a list or a dialog, and Start plays; the Plugins dialog takes A, B and the D-pad like Enter, Escape and the arrows. In the cave the left stick walks Bambo, A is Enter (and Yes), B is No, X, Y and RB pick weapons, accessories and scopes at the gun cabinet, and Start asks to exit. In the game's menus the D-pad or stick moves, A selects, B and Start go back. In the hunt the left stick moves (LS walks), the right stick looks, RT fires, LT uses the scope, X reloads, Y arms or holsters, A is Enter, B hides (F5), RS switches the tracker (F6), LB throws a lure (F7), RB calls (F8), the D-pad farts (left F1, up F2, right F3, down F4), and Start or Back opens the menu. The layouts are in `Xidi.ini`.
- **Check for Updates** - Off by default. When enabled, the fix checks once for a newer release and shows a notice in Plugins.

## Known limits

The Field of View setting applies to the hunting levels only. Exhibition previews keep their native framing; the scope keeps its round shape in the middle of the screen with black sides. Some native rendering issues remain visible in widescreen. The game's key prompts ([Y] [N], [ENTER], the F1-F8 toolbar) are part of its artwork and keep showing the keys. Accents in added menu text are simplified to match the game font. In fullscreen the game waits for the monitor refresh after every frame, so the frame rate can be limited below the refresh rate but not raised above it; Windowed and Borderless have no such cap.

## Configuration

Settings open from the Plugins button in the launcher and from the Plugins entry below the in-game pause menu (press Down past Exit Game). Both read "Plugins" in every language. The added settings text is available in English, French, German, Italian and Spanish. The game is English only, so Automatic uses English; select Text Language in FusionFixHub to use another language.

Vanilla shows the startup logos and the intro movie; Recommended and Enhanced skip them. Settings marked for restart take effect on the next launch.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch once to create `scripts/DeerAvenger4.FusionFix.cfg`, then configure the fix in FusionFixHub or on fusionfix.io.

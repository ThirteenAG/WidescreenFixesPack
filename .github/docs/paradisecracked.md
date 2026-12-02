<div align="center">

<img src="https://thirteenag.github.io/screens/paradisecracked/main2.jpg" width="760" alt="Paradise Cracked Fusion Fix">

**Paradise Cracked Fusion Fix** runs the game at any resolution and aspect ratio, with the menus and movies kept in shape and window modes for modern Windows.

[Website](https://thirteenag.github.io/wfp#paradisecracked) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ParadiseCracked.FusionFix/dllmain.cpp)

</div>

---

## Settings

`scripts/ParadiseCracked.FusionFix.cfg` is created on first start. In the game, the **plugins** tab of the Options screen (main menu and in game) lists the fix and your other installed plugins with their settings, presets and Restore defaults: click a row to select it and again to change or open it, or use the arrow keys, Page Up/Down, Home/End, Enter and Backspace/Esc, the mouse wheel or a controller (d-pad or stick, A, B, shoulder buttons). The settings can also be changed on fusionfix.io or in FusionFixHub.

| Setting | Values | Default |
|---|---|---|
| Display mode | Fullscreen, Windowed or Borderless; restart | Fullscreen |
| Resolution width and height | 0 = desktop resolution, or any size from 800x600 up; FusionFixHub/settings file; restart | 0 |
| HUD aspect ratio | Auto for the whole screen width, or 4:3, 16:9, 21:9, 32:9 or a custom ratio; live | Auto |
| Frame rate limit | 30–1000, Monitor refresh rate or Unlimited; live | Monitor refresh rate |
| Movie framing | Original or Fill; live | Fill |
| Field of view factor | 0.5–2.0; larger values show more of the mission; live | 1.0 |
| Skip intro | Skips the publisher and studio logos and the title movie at startup; restart | On |
| Pause in background | On pauses the game while another window is active, as the original does; Off keeps it running; live | On |
| Confine cursor | Keeps the cursor inside the active game window; live | On |
| Check for updates | Off makes no network request; live | Off |
| Text language | Auto or a language for the fix settings and update notices. Changes apply live. | Auto |

Vanilla shows the intro and the movies as the game does; Recommended and Enhanced skip the intro and fill the screen with the movies. The title movie can still be watched in the **Video** menu. Texts are available in English, French, German, Italian and Spanish. Auto uses the editor language for settings and the Windows display language for update notices.

## What the fix does

- **Any resolution and aspect ratio** from 5:4 to 32:9 with square pixels. The resolution of the fix replaces the one set in the game's options program; the default is the desktop resolution. The mission view keeps the original vertical view and shows more at the sides.
- **Menus** keep the game's 800x600 picture centered and fit it to the available width or height. The mouse cursor and buttons stay aligned with the picture.
- **Mouse** movement is read directly from the mouse, so a high polling rate mouse moves the cursor smoothly and the same distance as a slower one.
- **Mission interface:** with **HUD aspect ratio** on Auto, the squad panel and the weapon panel sit at the left edge, the journal and its button at the right edge, and dialogs stay in the middle, as the game lays them out for any resolution. A ratio keeps the panels in a centred box of that shape. Nothing is stretched.
- **Loading screens** keep their 4:3 picture centered and fit it to the available width or height.
- **Movies** are never cut off or stretched: Original shows them as the game does, inside its centred 4:3 picture; Fill shows the whole movie as large as the screen allows.
- **Window modes** at any Windows display scaling, without rounded corners: Windowed opens a centred window with exactly the chosen picture size (a window as large as the monitor puts its frame outside the screen), Borderless covers the monitor. The window keeps its size when the game switches between menus, movies and missions, and isn't minimized when another window becomes active.
- **Game speed:** the game's clock comes from the precise system timer. The original measured the processor's speed at startup and was often several percent off (8% slow on the test PC), so the whole game ran slow, and it lost more time the longer a session lasted. The frame rate no longer jumps between about 70 and 100; the limit holds it steady.
- **Update notice:** with **Check for updates** on, a new version is announced at the main menu; FusionFixHub opens after the game exits when it is installed.

## Not included

- **Controller:** the game is played with the mouse (turn-based tactics) and has no controller support; only the plugins tab reads a controller.
- **Cutscene borders:** the story is told in movies and dialog windows; there are no in-engine cutscenes.

## Known limits

- The interface keeps the game's own pixel size: at very high resolutions, such as 4K, the mission panels are small. A lower resolution makes them larger; in Fullscreen and Borderless the picture is then scaled to the screen.
- The window size is set at startup; resizing the window while playing and Alt+Enter aren't supported.
- With a HUD aspect ratio, the tabs of empty squad slots, which the game keeps behind the left screen edge, stay at the screen edge.
- The in-game options panel and other mission screens (inventory, journal, dialogs) keep their pixel size in the middle of the screen.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `game.exe`, preserving the folders in the archive.
3. Launch the game; configure the fix in the Options screen's plugins tab, on fusionfix.io or in FusionFixHub. Restart the game when an option requires it.

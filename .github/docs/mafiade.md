<div align="center">

**Mafia: Definitive Edition Fusion Fix** removes the stutter of high polling rate mice, makes the menu cursor follow the mouse directly and can skip the startup screens and the "Press Enter" screen.

[Website](https://thirteenag.github.io/wfp#mafiade) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/MafiaDefinitiveEdition.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **High polling rate mice** — with a 4000 or 8000 Hz mouse the game stuttered heavily while the mouse moved, with single frames taking half a second. A dedicated input thread reads mouse reports in batches. Each frame, the game receives the accumulated movement, wheel input and button state through its usual DirectInput poll. The message loop also limits mouse-move processing so that a stream of reports cannot keep the frame waiting. Always on.
- **Mouse camera** — the camera had a top turning speed, so fast mouse flicks stopped short, and the game dropped a small part of the mouse movement in every frame, so slow movements turned less than they should. Now the same mouse movement always turns the camera by the same angle. The controller is unchanged. Always on.
- **Menu cursor** — the game moved its menu cursor by the raw mouse movement through its own speed curve, and counted every move twice, so the cursor never matched the Windows pointer and felt sluggish on slow moves and too fast on quick ones. In menus, the pause menu and the map, the cursor now sits exactly where the Windows pointer is, with the pointer speed and acceleration set in Windows; hovering, clicking and dragging the map follow it. Controller cursor movement is unchanged. Always on.

## Options

- **Skip intro** — On by default: the game goes straight on past the middleware logos, the disclaimer page and the 2K and Hangar 13 logo movie. Signing in to the profile and loading still happen as before. Off shows the screens as in the original game. Needs a restart.
- **Skip "Press Enter"** — On by default: the title goes straight to the main menu, without the "Press Enter to start" screen. Off shows it as in the original game.
- **Check for updates** — Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and names it in the help line of the Plugins list; FusionFixHub opens when you close the game. Off makes no network request.

---

## Settings and hub

Options › Plugins, in the main menu and in the pause menu, lists the fix and the other installed plugins in the game's own settings list. A plugin's page has its preset, its settings with their values and Restore defaults; settings marked * apply after a restart, and the line under the list describes the selected one. Up/Down select, Left/Right change the value, Enter opens a plugin's page, Escape goes back to the row it came from, and the game's Reset key and Restore defaults ask the game's own question before resetting the plugin. Page Up/Page Down and Home/End jump through the list. The mouse and a controller work as on the game's other settings pages; in the main menu the shoulder buttons jump a page. fusionfix.io and FusionFixHub change the same settings. The fix creates `plugins/MafiaDefinitiveEdition.FusionFix.cfg` on first start. Vanilla shows the startup screens and the "Press Enter" screen; Recommended and Enhanced skip them. Texts are available in English, French, German, Italian and Spanish. The text language can be selected in the settings editor.

## Known limits

- The game already has widescreen, its own window modes, resolution list, field of view slider and controller support, so the fix adds nothing there.
- First-time settings and 2K account screens that need a choice are not skipped.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `mafiadefinitiveedition.exe`, preserving the folders in the archive.
3. Launch the game as usual.

<div align="center">

**Mafia III: Definitive Edition Fusion Fix** removes the stutter of high polling rate mice, adds a borderless window for the game's windowed mode and starts straight at the main menu.

[Website](https://thirteenag.github.io/wfp#mafia3de) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia3DefinitiveEdition.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **High polling rate mice** — with a 4000 or 8000 Hz mouse the game hitched while the mouse moved. The fix reads the mouse in batches instead of report by report and stops the game's message loop from stalling on mouse moves. Mouse look keeps exactly the same movement and sensitivity. Always on.
- **Crash on quit** — the game could crash while closing, for example when closed from the title screen. It now closes cleanly; settings and saves are written as before. Always on.

## Options

- **Window mode** — applies while FULLSCREEN is off in the game's display options. Borderless (default) runs the game in a borderless window covering its monitor at the desktop resolution, sharp on monitors with display scaling. Windowed shows the game's framed window. FULLSCREEN on is unchanged. Applies at once.
- **Skip intro** — On by default: the game starts straight at the main menu, without the middleware and studio logos and the save warning screen. Off shows them as in the original game. Needs a restart.
- **Check for updates** — Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and names it in the help line of the Plugins list; FusionFixHub opens when you close the game. Off makes no network request.

---

## Settings and hub

Options › Game ends with a Plugins row that lists the fix and the other installed plugins in the game's own settings list, the way the Controls page opens its keyboard page. A plugin's page has its preset, its pages and Restore defaults; settings marked * apply after a restart, and the text under the value describes the selected one. Up/Down select, Left/Right and the mouse wheel change the value, Enter opens a page or applies a preset, Escape goes back to the row it came from, and the game's Reset key and Restore defaults ask the game's own question before resetting the plugin. Page Up/Page Down and Home/End jump through the list. The mouse and a controller work as on the game's other settings pages. The fix creates `plugins/Mafia3DefinitiveEdition.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change the same settings. Vanilla shows the intro screens; Recommended and Enhanced skip them. The window mode remains your choice when switching presets. Texts are available in English, French, German, Italian and Spanish. The text language can be selected in the settings editor.

## Known limits

- The game already has widescreen, fullscreen, a resolution list, a field of view slider and controller support, so the fix adds nothing there.
- While the borderless window is in use the game renders at the desktop resolution, whatever resolution the options show.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `mafia3definitiveedition.exe`, preserving the folders in the archive.
3. Launch the game as usual.

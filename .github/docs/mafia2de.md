<div align="center">

**Mafia II: Definitive Edition Fusion Fix** removes the lag of high polling rate mice, makes slow mouse movements turn the camera fully, can start the game straight at the main menu and adds a Plugins page to the game's Options.

[Website](https://thirteenag.github.io/wfp#mafia2de) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia2DefinitiveEdition.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **High polling rate mice** — the fix moves the game's DirectInput mouse registration to a separate thread that reads raw reports in batches. While the game window is in front and the cursor is over its client area, the fix also stops Windows from generating legacy mouse messages for those reports. Mouse look keeps the same movement and sensitivity. The window's title bar and other programs keep their usual mouse behaviour. Always on.
- **Mouse camera** — the game dropped a small part of the mouse movement in every frame, so slow movements turned the camera less than they should, and even less at a high frame rate. Now the same mouse movement always turns the camera by the same angle. The controller is unchanged. Always on.

## Options

- **Skip intro** — On by default: the game starts at the main menu, past the 2K, Hangar 13 and d3t logo videos, the legal screen and "Press any key or button to continue". Off shows them as in the original game. Needs a restart.
- **Check for updates** — Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and names it in the help line of the Plugins list; FusionFixHub opens when you close the game. Off makes no network request.

---

## Settings and hub

**Options → Plugins** (in the main menu and in the pause menu) lists the fix and the other installed plugins with settings, such as Fusion Rain Droplets. Each opens a page in the style of the game's Video options: choose a value with left and right (keyboard, gamepad, or the arrows with the mouse), open a plugin or category with Enter or A, and go back with Escape or B. A line under the list describes the highlighted setting. Restore Defaults resets the plugin after a second press to confirm.

The fix creates `pc/scripts/Mafia2DefinitiveEdition.FusionFix.cfg` on first start. You can change it in the standalone FusionFixHub settings editor. Vanilla shows the intro; Recommended and Enhanced skip it. Texts are available in English, French, German, Italian and Spanish. The text language can be selected in the settings editor.

## Known limits

- The game already has widescreen, its own window modes, resolution list, frame rate limit and controller support, so the fix adds nothing there.
- The first loading screen stays on screen as long as the game needs to load; with Skip intro it is a plain loading screen instead of the legal notices.
- A 2K account prompt for a game without a linked account was not seen while testing; if it appears, it is shown as usual.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder (the one with the `pc` folder), preserving the folders in the archive.
3. Launch the game as usual.

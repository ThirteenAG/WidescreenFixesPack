<div align="center">

<img src="https://thirteenag.github.io/screens/rdr/main2.jpg" width="760" alt="Red Dead Redemption Fusion Fix">

**Red Dead Redemption Fusion Fix** skips the startup logos and, if you want, the title screen.

[Website](https://thirteenag.github.io/wfp#rdr) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/RedDeadRedemption.FusionFix/dllmain.cpp)

</div>

---

## Options

- **Skip intro** — On by default: the game starts at the title screen, past the Rockstar Games and Double Eleven logos. Off shows them as in the original game. Needs a restart.
- **Skip menu** — Off by default: the game shows the title screen and the list of game modes. On continues your latest story save right away, as if you chose Play and then Normal. Without a save, the game asks what to do, as it does after Normal. Main Menu in the pause menu still shows the title screen, so Hardcore and Undead Nightmare stay one choice away. Needs a restart.
- **Check for updates** — Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and names it in the help line of the Plugins list; FusionFixHub opens when you close the game. Off makes no network request.

The mouse pointer is hidden while you play with a controller and comes back as soon as you move or click the mouse.

Mice with high polling rates (up to 8000 Hz) no longer stall frames: the game handles one mouse move per frame and reads the movement itself, so none is lost.

---

## Settings and hub

Options › Plugins, on the title screen and in the pause menu, is a tab like the game's Gameplay or Graphics tabs: it lists the fix and the other installed plugins, and a plugin's page has its preset, its settings with their values and arrows, and Restore defaults (press it twice). The line under the list describes the selected row. Up/Down select, Left/Right change the value, Enter opens a page, Escape goes back to the row it came from; the controller and the mouse work as on the game's own tabs. The fix creates `plugins/RedDeadRedemption.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change the same settings. Vanilla shows the logos and the title screen; Recommended skips the logos; Enhanced skips the logos and the title screen. Texts are available in English, French, German, Italian and Spanish.

## Known limits

- The PC version already has widescreen, its own window modes, resolution list, anti-aliasing, frame rate options and controller support, so the fix adds nothing there.
- The "Precompiling shaders" screen still appears when the game needs it; it is real work, not an intro.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `RDR.exe`, preserving the folders in the archive.
3. Launch the game as usual. `PlayRDR.exe` is a launcher and `RDRMessage.exe` is a companion tool; neither needs the fix.

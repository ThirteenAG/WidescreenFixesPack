<div align="center">

**L.A. Noire Fusion Fix** skips the startup logo movie and the legal screen, can continue from your latest save without the main menu, can show what the detective will say during an interview, and makes the view follow the mouse directly.

[Website](https://thirteenag.github.io/wfp#lanoire) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/LANoire.FusionFix/dllmain.cpp)

</div>

---

## Options

- **Skip intro** — On by default: the game starts at the loading screen, past the logo movie and the legal screen. Off shows them as in the original game. Needs a restart.
- **Skip menu** — Off by default: the game shows the main menu. On continues from your latest save right away; without a save, the main menu shows so you can start a new game. The main menu opened later from the pause menu shows as usual. Needs a restart.
- **Interrogation lines** — See the detective’s opening line beside Truth, Doubt and Lie in the game’s language. Lie shows the accusation before you choose evidence. When a line can’t be previewed, the usual label stays in place. Off by default. Restart the game after changing this option.
- **Mouse sensitivity** — Multiplies the mouse speed set in the game’s options, for looking and aiming, from 0.1 to 5. Applies right away.

## Mouse

Walking, driving and aiming follow the mouse directly: the view turns in the frame the mouse moves, and quick movements are no longer cut off. A mouse with a high polling rate loses nothing. The sensitivity and the inverted axis in the game’s options keep working. Examining objects and the controller stay as they are.

---

## Settings and hub

The fix creates `plugins/LANoire.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Vanilla shows the logo movie and the legal screen; Recommended and Enhanced skip them. Only Enhanced skips the main menu and turns on interrogation lines. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `LANoire.exe`, preserving the folders in the archive.
3. Launch the game as usual.

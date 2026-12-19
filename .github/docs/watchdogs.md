<div align="center">

**Watch Dogs Fusion Fix** turns the camera by the mouse movement itself, plays the game's 5.1 mix at full level on stereo speakers and headphones, keeps physics and cloth smooth and at the right speed at high frame rates, skips the startup logo movie and the legal screen, and can continue the last save without the title screen and the main menu.

[Website](https://thirteenag.github.io/wfp#watchdogs) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/WatchDogs.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Mouse** — The game drives the camera with the mouse as if it were a stick: faster movements turn much further than slow ones over the same distance, the turn depends on the frame rate, and aim assistance pulls the view. The camera now turns by the same angle for every count of the mouse, at any speed, frame rate and polling rate (up to 8000 Hz), without aim assistance. The game's mouse sensitivity and invert settings still apply.
- **Stereo sound** — The game always mixes for 5.1 speakers and leaves the fold-down to stereo to Windows' audio engine, which plays it about 9 dB too quietly, dialogue included. On stereo output the 5.1 mix is now folded down with the standard levels, at full volume. 5.1 and 7.1 output are unchanged.
- **High frame rates** — Physics and cloth were made for 30 FPS. Above 60 FPS, Aiden, cars and the L-Train carriages moved unevenly from frame to frame, and from 60 FPS up, coats and clothes moved too fast. Both now move evenly and at the correct speed at any frame rate.

---

## Options

- **Skip intro** — On by default: the game goes from the loading screen straight to the title screen, past the Ubisoft logo movie, and the legal screen only fades in and out. Off shows them as in the original game. Needs a restart.
- **Skip menu** — Off by default: the game shows the title screen and the main menu. On passes the title screen by itself and continues the last save, as the Continue button does. Without a save the main menu is shown. Needs a restart.

---

## Settings and hub

The fix creates `bin/plugins/WatchDogs.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Vanilla shows the logo movie and the legal screen; Recommended and Enhanced skip them. Only Enhanced skips the title screen and the main menu. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the `bin` folder, preserving the folders in the archive.
3. Launch the game as usual.

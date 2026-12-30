<div align="center">

**Watch Dogs Fusion Fix** turns the camera by the mouse movement itself, plays the game's 5.1 mix at full level on stereo speakers and headphones, keeps physics and cloth smooth and at the right speed at high frame rates, loads faster with a frame rate cap, skips the startup logo movie and the legal screen, and can continue the last save without the title screen and the main menu.

[Website](https://thirteenag.github.io/wfp#watchdogs) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/WatchDogs.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Windowed mode** — Windows 11 keeps the corners square. At desktop resolution the picture fills the monitor, with the title bar off screen and the taskbar behind the game.
- **Mouse** — The game drives the camera with the mouse as if it were a stick: faster movements turn much further than slow ones over the same distance, the turn depends on the frame rate, and aim assistance pulls the view. The camera now turns by the same angle for every count of the mouse, at any speed, frame rate and polling rate (up to 8000 Hz), without aim assistance, on foot, when aiming and when driving. The view keeps turning as you press or release the aim button, and the turn speed changes smoothly. In a vehicle the camera waits after a mouse movement before it turns back behind the vehicle, as it does with a stick. At 50% sensitivity, a steady movement of 1,000 counts per second gives the original turn rate on foot, while aiming and while driving. The sensitivity sliders keep their original response, and both invert settings still apply.
- **Stereo sound** — The game always mixes for 5.1 speakers and leaves the fold-down to stereo to Windows' audio engine, which plays it about 9 dB too quietly, dialogue included. On stereo output the 5.1 mix is now folded down with the standard levels, at full volume. 5.1 and 7.1 output are unchanged.
- **Intercepted calls** — The profiler waits for the conversation to finish so its timer no longer cuts off the last words.
- **Bad Blood train** — In the opening mission of Bad Blood, the northbound train could disappear at Ryborn station with the player on board. The train now stays, so the ride continues.
- **Engine sound in vehicles** — The game hears everything from Aiden's head. In a vehicle that is the driver's seat, right beside the engine, so the engine sounded from one side and swapped sides as the camera turned around the vehicle. In a vehicle, sound is now heard from a point just behind the vehicle as the camera sees it, so the engine sounds from the middle.
- **High frame rates** — Physics and cloth were made for 30 FPS. Above 60 FPS, Aiden, cars and the L-Train carriages moved unevenly from frame to frame, and from 60 FPS up, coats and clothes moved too fast. Both now move evenly and at the correct speed at any frame rate.
- **Startup** — Behind its splash screen, the game examined the whole computer twice through DxDiag, which could take 30 seconds or longer, and at the first start it also tested the processor for 12 seconds. It now gets the same information right away, and the processor test takes less than 3 seconds. The graphics options and the default graphics quality stay the same.
- **Loading screens** — The game loads a little on every frame it shows, so a frame rate cap or V-Sync slowed loading down: about 30 seconds at 30 FPS against about 10 uncapped. While a loading screen is up, frames are no longer held back by the cap or V-Sync, so loading goes faster at any frame rate cap; the loading screen is still shown 30 times a second.
- **Loading animation** — The W logo draws stroke by stroke from the start of loading, even with V-Sync off or an external frame rate cap.
- **Movie colours** — The game showed its videos with too much contrast: dark areas turned black, bright areas turned white and colours were too strong. The logo movie, the main menu background, full-screen movies and the billboards and screens in the city now show the colours they were made with, Bad Blood included.
- **Resolution in fullscreen** — Changing the resolution in fullscreen could crash the game: it set up the new fullscreen picture while the old one still held the screen. The old one now lets go of the screen first.

---

## Options

- **Frame rate limit** — Unlimited by default. Choose a limit from 30 to 1,000 FPS. Loading screens keep their own timing.
- **Anisotropic filtering** — 16x by default: textures stay sharp on every surface seen at an angle, such as pavements, roads and walls, at any texture quality. The game filters each kind of surface differently, and many not at all, so they turn blurry a short distance away. 4x and 8x raise every surface to at least that degree; Game keeps the game's own filtering. Needs a restart.
- **Music Volume Drop in Trains** — 12 dB by default, as in the original game: the phone's music gets 12 dB quieter while Aiden is inside an L-Train. Choose a drop from 0 to 12 dB in steps of 1; 0 keeps the music at full volume. Changes apply at once, also on board.
- **Skip intro** — On by default: the game goes from the loading screen straight to the title screen, past the Ubisoft logo movie, and the legal screen only fades in and out. Off shows them as in the original game. Needs a restart.
- **Skip menu** — Off by default: the game shows the title screen and the main menu. On passes the title screen by itself and continues the last save, as the Continue button does. Without a save the main menu is shown. Needs a restart.

---

## Settings and hub

The fix creates `bin/plugins/WatchDogs.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Vanilla keeps the game's own texture filtering and shows the logo movie and the legal screen; Recommended and Enhanced use 16x anisotropic filtering and skip them. Only Enhanced skips the title screen and the main menu. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the `bin` folder, preserving the folders in the archive.
3. Launch the game as usual.

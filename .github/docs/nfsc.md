<div align="center">

<img src="https://thirteenag.github.io/screens/nfsc/attract.jpg" width="760" alt="Need for Speed: Carbon - Fusion Fix">

**Need for Speed: Carbon Fusion Fix** adds proper widescreen support, corrects HUD and FOV, shows movies at their original aspect ratio, adds modern gamepad support, adds frame pacing and selected high-frame-rate corrections and offers lighting and effects from the Xbox 360 version.

[Website](https://thirteenag.github.io/wfp#nfsc) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/NFSCarbon.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Menu camera** - use the right stick in Photo Mode during a race and the right stick or mouse drag to look around your car while customizing it

- **Race Wars** - cars no longer overlap in the intro to the Gold Challenge Series race in Silverton
- **Bloom** - bright windows and signs no longer shine through cars during race intros.
- **Light flares** - streetlights and vehicle lights stay visible when many lights are in view
- **Headlights** - distant headlights stay visible with motion blur enabled.
- **Menu icons** - the sort buttons return to white after you switch paint finishes

<img src="https://thirteenag.github.io/screens/nfsc/menu.jpg" width="460" align="right" style="margin: 0 0 16px 24px;" alt="Widescreen menu">

- **Resolution** - native support for any display resolution, including ultrawide
- **Aspect Ratio** - corrected for all rendered elements; the front end fits screens narrower than 4:3
- **HUD** - repositioned and scaled to match the active aspect ratio, anchored at the screen edges; optional constraint in Plugins (4:3, 16:9, 21:9, 32:9, or a custom ratio set on fusionfix.io or in FusionFixHub), applied at once when changed
- **Field of View** - corrected for widescreen, matching the Xbox 360 version; **FOV Scale** also offers the original PC field of view or a mathematically correct hor+ one
- **Movies** - Original Aspect keeps the whole picture in the original frame. With Fill Screen, HD movies fill the screen, also when bars are part of the file. Movies that started silently and froze now play normally.
- **Lighting** - Console Lighting uses the Xbox 360 lighting, including the rear-view mirror. Headlights shining ahead no longer light up the road behind you in the mirror. Off keeps the original PC lighting. Vanilla and Recommended keep it off; Enhanced turns it on. Changing it requires a restart
- **Car Shadows** - opacity reduced to match the Xbox 360 version; the shadows no longer partly disappear on curbs and sidewalks
- **Xenon Effects** - fixed alpha blending state for sparks and contrails
<br clear="both">

<img src="https://thirteenag.github.io/screens/nfsc/race2.jpg" width="360" align="left" style="margin: 0 24px 0px 0;" alt="Gameplay">

- **High frame rates** - the game simulates at the frame rate limit with precisely paced frames, and the car and the camera move by the time every frame is shown, so it stays smooth also with V-Sync or another frame rate limiter; contrails, sparks and NOS trails look the same at any frame rate, with the effect rate limits working for every car, not just one; NOS trails keep the length and shape they have at 60 FPS, without gaps and without reaching ahead of the car
- **Loading speed** - loading screens no longer take longer at lower frame rates: the game used to load one piece per frame, so at 60 FPS loading took much longer than without a frame rate limit; it now loads as much as is ready while the loading screen keeps animating
- **Crash Fix** - saved progress is no longer lost after loading a profile, which was often followed by a crash
- **Display Loss** - the game no longer crashes when another program takes the screen in exclusive fullscreen or changes the display mode; it waits until the display is back
<br clear="both">

---

## New Options

- **Zoom** - use LT and RT or the mouse wheel while customizing your car, including when painting the wheels. Photo Mode now lets you frame a wider shot or a close-up in the garage and on the road. LT and RT also zoom the world map.

<img src="https://thirteenag.github.io/screens/nfsc/race3.jpg" width="360" align="right" style="margin: 0 0 0 24px;" alt="Visual effects">

- **In-Game Options** - window mode follows resolution, picture and movie options follow brightness, FOV follows the car camera, and HUD aspect ratio constraint follows the interface options. The remaining settings are under one **Plugins** category in the Options menu, also available while paused. It lists the fix first, then other loaded plugins with settings; each opens its page: its preset, its settings or a row per category that opens them, and Restore Defaults. Every list scrolls through the screen's rows, and Back returns one level, to the row you came from. Extra settings remain available in Plugins. The game's defaults reset the added controls on the current page. Settings are stored in `NFSCarbon.FusionFix.cfg` next to the plugin and can also be changed on fusionfix.io or in FusionFixHub.
- **Menu Text** - added settings keep the native font size and complete values. Long plugin values continue on timed pages. Select a setting to read its full name, value and description below the list; longer help continues on timed pages, six seconds a line. A separate notice appears after the first change that needs a restart; its OK returns to the plugin list
- **Presets** - the fix's Plugins page offers Vanilla, Recommended and Enhanced (accept twice to apply). Vanilla keeps the original presentation and 60 Hz simulation rate with bug fixes; Recommended and Enhanced enable the corresponding improvements. Window mode, language and control preferences stay as they are
- **Race Wars racers** - choose 12 (Vanilla and Recommended) or 20 (Enhanced) for offline Race Wars events, including your car. Restart the game to apply the change.
- **Language** - the game's language in Plugins (Gameplay), after a restart; only languages whose text files are installed are listed
- **Cutscene Borders** - the black bars of the in-game cutscenes (race intros, canyon duel intros and other scenes played in the game's engine): Off, Letterbox (the bars above and below of the console versions, which the PC version never drew), Pillarbox (side bars that keep the scene at 16:9 on wider screens) or Both (the default). Off shows the whole picture across the screen, like the original PC version. **Animated Cutscene Borders** slides the bars in and out with the scene like the consoles; off shows them at once. The story scenes are movies (see Movies)
- **Skip Intro** - bypass the startup movies (EA logo, PSA, attract movie) and the title screen, straight to the game menu; other movies still play
- **Display Mode** - borderless, bordered, resizable, or borderless fullscreen; in every mode the game gets the full resolution on scaled desktops
- **FPS Limit** - synced to the monitor refresh rate, twice the refresh rate, or a fixed value (restart needed)
- **Controller Settings** - all 29 driving controls can be remapped on a gamepad.
- **Pause Menu** - press Start again or press B to resume the race.
- **On-screen keyboard** - with a controller, the game's own on-screen keyboard opens for the alias name. Press LT (L2 on PlayStation) or click the case key beside the numbers to switch between capital and small letters. Typing on a real keyboard still works.
- **Gamepad Support** - Xbox, PlayStation, Switch and other controllers through [Xidi](https://github.com/samuelgr/Xidi) using XInput (PlayStation and Switch pads use Steam Input or DS4Windows): modern default controls with independent analog triggers, controller button names in the controls menu, console button icons in the front end, and gamepad buttons for all front end actions (Xbox or PlayStation icons, Xbox in Auto, PlayStation when chosen in the menu); Xbox pads get the same controls when Xidi isn't loaded, with both triggers on one axis (pressing both at once cancels them out)
- **Controller Buttons** - The menu background no longer shows through the button icons
- **Stick Dead Zones** - separate dead zones for the left and right stick, in percent (default 10)
- **Vibration** - the controller vibrates as in the console versions: collisions, nitrous, sliding and spinning tires, rough ground and engine damage. The game's own Rumble option in the controller settings turns it on or off. Force feedback wheels keep their own effects.
- **Field of View** - multiplies the driving camera field of view from 0.5 to 2.0 (default 1.0) and applies while the game runs; native angle limits still apply
<br clear="both">

<img src="https://thirteenag.github.io/screens/nfsc/race4.jpg" width="360" align="left" style="margin: 0 24px 0px 0;" alt="Racing">

- **Custom Save Directory** - redirect user files to any subfolder in the game directory
- **Registry-Free Settings** - optionally saves all game settings to `settings.ini` instead of the registry
- **Motion Blur** - turn motion blur off without losing other effects such as screen flashes or light trails; while the game is paused (menus, messages) the frozen picture behind them has no motion blur, so it looks the same at any frame rate
- **Contrails** - turn off the wind trails behind fast cars
- **Rain Droplet Size** - adjusts the size of the on-screen rain droplets
- **Console Gamma** - a custom gamma curve that creates a more contrasted image with deeper colors; off by default, on in the Enhanced preset
- **SMAA** - enhanced subpixel morphological antialiasing as a post-processing effect; on by default, off in the Vanilla preset
- **AA Artifact Fix** - hides the 1px lines at the screen edges caused by MSAA (top and left, or all sides)
<br clear="both">

---

## Camera

<img src="https://thirteenag.github.io/screens/nfsc/camera.gif" width="400" align="right" style="margin: 0 0 16px 24px;" alt="Mouse look in-game">

- **Mouse/Stick Look** - free look for the chase cameras with the right stick or the mouse. Like the car camera of GTA San Andreas, the look direction stays fixed in the world while the car turns; after the return delay the camera eases back behind the car. Experience *Need for Speed: Carbon* like never before with new camera angles. Free look, stick and mouse sensitivity, invert look, horizontal-only right stick, return delay and return speed are in Plugins.
<br clear="both">

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://thirteenag.github.io/screens/nfsc/main1.jpg" alt="Before 4:3"> | <img src="https://thirteenag.github.io/screens/nfsc/main2.jpg" alt="After 16:9"> |
| Original 4:3 output | Correct 16:9 aspect ratio with proper HUD and FOV |
| <img src="https://thirteenag.github.io/screens/nfsc/vanilla_stretched_ultra.png" alt="Before stretched ultrawide"> | <img src="https://thirteenag.github.io/screens/nfsc/vanilla_fixed_ultra.png" alt="After fixed ultrawide"> |
| The game would also be stretched in ultrawide | Fusion Fix makes it work with any aspect ratio |

</div>

---

## Window and focus

- **Pause When Unfocused** - on by default: the game pauses and mutes while another window is active, like the original. Turn it off to keep the game running in the background.
- **Mouse Pointer** - the pointer stays hidden during movies, loading screens, race cutscenes and driving. It returns when you use the mouse in menus.
- **Confine Cursor** (on fusionfix.io and in FusionFixHub, on by default) keeps the pointer inside the game window while you play. Switching to another window, dragging the window, system menus and turning the setting off release it.
- **Raw Mouse Input** - free look reads the mouse without Windows pointer acceleration and without losing movement at high polling rates.
- **Check for Updates** - off by default; when on, the game asks fusionfix.io once per start whether a newer version of the fix is out and tells you in the main menu.
- In windowed modes the window opens centered on the monitor it is on.

The driving FOV multiplier keeps the original field of view at 1.0 and adjusts the driving camera.

The added in-game settings use English when Russian is selected.

**Display Mode** offers Fullscreen, Windowed with borders or desktop Borderless, plus resizable and borderless-at-render-size modes. Changes apply after a restart. After updating from an older release, choose the mode again.

## Known limits

- The frame-rate setting requires a restart and also selects the simulation rate. Unlimited rendering and separate limits for menus and loading are not supported.

---

## Installation

1. Download the `.zip` from this release.
2. Extract the contents directly into the game folder - the same folder as `NFSC.exe`. Keep `Xidi.32.dll` and `Xidi.ini` next to it for gamepad support (`dinput8.dll` loads Xidi).
3. Launch the game once to create `scripts\NFSCarbon.FusionFix.cfg`. The modern gamepad layout is set up the first time a controller is used; **Reset to defaults** in the controller settings restores it.
4. Change the settings in the game's Options menu under Plugins, in FusionFixHub, or on fusionfix.io. Restart the game when an option requires it.

| Gamepad | Race / free roam | Front end |
|:---|:---|:---|
| Left stick | Steer | Navigate |
| RT / LT | Accelerate / Brake, reverse | |
| A | E-brake | Select |
| B | Nitrous | Back |
| X | Speedbreaker | On-screen button |
| Y | Change camera | On-screen button |
| RB / LB | Shift up / down | Next / previous |
| View | Reset car | Quit at the main menu, on-screen button elsewhere |
| Menu | Pause | Start |
| LS / RS | Look back / Crew ability | |
| LS + RS | | Quit |
| D-pad right / left | Messages / World map | Navigate |
| D-pad up | Engage (events, shops) | Navigate |
| Right stick | Free look | Rotate the car |

<details>
  <summary> Contributors (click to expand) </summary>

@AeroWidescreen

</details>

---

## Notes

FusionFixHub can change the settings while the game runs. Menu Text Language is on fusionfix.io and in FusionFixHub, on the Compatibility page; Automatic follows the game language. Presets don't change the compatibility settings.

## Support the project

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

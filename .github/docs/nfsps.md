<div align="center">

<img src="https://thirteenag.github.io/screens/nfsps/attract.jpg" width="760" alt="Need for Speed: ProStreet - Fusion Fix">

**Need for Speed: ProStreet Fusion Fix** adds proper widescreen support, corrects HUD and FOV, fits movies to the screen, adds modern gamepad support, runs smoothly at any refresh rate and resolves crashes and game-breaking bugs.

[Website](https://thirteenag.github.io/wfp#nfsps) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/NFSProStreet.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Zoom** - use the mouse wheel while customizing your car, or LT and RT in the menus and part lists. Photo Mode lets you zoom in closer.
- **Light flares** - streetlights and vehicle lights stay visible when many lights are in view

<img src="https://thirteenag.github.io/screens/nfsps/menu.jpg" width="460" align="right" style="margin: 0 0 16px 24px;" alt="Widescreen menu">

- **Aspect Ratio** - corrected for all rendered elements, including ultrawide; the front end is scaled down to fit screens narrower than 16:9, and 16:10 is no longer stretched. On screens wider than 16:9, loading screens, the race match-up and the Race Day map get black sides instead of the world or the parked menu objects beside them, the dimmed backdrop behind dialogs and menus reaches both edges and the options menus' parked lists stay out of view; the resizable window follows its own shape
- **HUD** - repositioned and scaled to match the active aspect ratio; **HUD Aspect Ratio Constraint** (Options > Interface, under the game's HUD options) is Auto (the whole screen, the HUD at its edges), 4:3, 16:9, 21:9, 32:9 or a custom ratio set on fusionfix.io or in FusionFixHub, applied live
- **Field of View** - corrected for widescreen, matching the Xbox 360 version; **FOV Scale** also offers the original field of view or a mathematically correct hor+ one
- **Startup** - the game no longer hangs or crashes now and then when an intro movie starts or is skipped
- **Movies** - Original Aspect keeps the whole picture in the original frame. With Fill Screen, HD movies fill the screen, also when bars are part of the file.
- **Cutscenes** - the in-engine scenes (race intros, the kings' scenes, the endings) use the widened field of view like the game. **Cutscene Borders** (Options > Plugins > Fusion Fix > Movies & Cutscenes, applied at once): Off, Letterbox (the bars above and below of the console versions, which the PC version never drew), Pillarbox (side bars that keep the scenes at 16:9 on wider screens) or Both (the default). Off shows the whole picture across the screen, like the original. **Animated Borders** lets the bars slide in and out with the scene (the default) or shows them at once. The race intros have no letterbox in their data, so Letterbox shows bars only in scenes that have them
- **Resolutions** - every display mode of at least 640x480 is listed in the video options, instead of a few fixed ones
- **Default Resolution** - a first start (no saved settings) uses the desktop resolution, also with Windows display scaling above 100%
- **High frame rates** - the game simulates at the frame rate limit with precisely paced frames, and the car and the camera move by the time every frame is shown, so it runs smoothly at any refresh rate, also with V-Sync or another frame rate limiter; speech and texture animations keep their timing, and the drag race burnout grip is the same at any frame rate
- **Loading speed** - loading screens no longer take longer at lower frame rates: the game used to load one piece per frame, so at 60 FPS loading took much longer than without a frame rate limit; it now loads as much as is ready while the loading screen keeps animating
- **Brake Lights** - come on with any amount of brake, not only when ABS pulsed the brake fully
- **Brightness** - the brightness setting is applied at launch, with the game's own brightness curve
- **Settings** - a crash no longer resets the game's settings on the next start
- **Xenon Effects** - sparks are drawn with additive blending, like on the Xbox 360
- **Character Shadows** - flaggers, crews and the people around the cars cast shadows at the race day hub and on the track, like on the Xbox 360
- **Post-Race Fix** - prevents the post-race screen from getting stuck on the Continue button
- **Title Screen** - uses its HD background
<br clear="both">

---

## Stability & Compatibility

<img src="https://thirteenag.github.io/screens/nfsps/race1.jpg" width="360" align="right" style="margin: 0 0 0 24px;" alt="Racing">

- **TrackStreamer Crash Fix** - a track section that didn't fit into the streaming pool could run the game out of memory; it now waits for space like every other section
- **FE Script Crash Fix** - `FE::Object::SetScript` skips objects whose memory was already released
- **Display Loss** - the game no longer crashes when another program takes the screen in exclusive fullscreen or changes the display mode; it waits until the display is back
- **Achievements and PunkBuster** - the unused Xbox 360 achievement system and PunkBuster anti-cheat are disabled; improves stability
- **LAN Fix** - LAN games use IPv4, which fixes LAN mode on newer Windows versions
- **Online and LAN races** - keep running in the background; input is blocked while the window isn't focused
- **Booster Pack Thanks** - the DLC thanks screen on new profiles is skipped
<br clear="both">

---

## New Options

<img src="https://thirteenag.github.io/screens/nfsps/race2.jpg" width="360" align="left" style="margin: 0 24px 0px 0;" alt="Gameplay">

- **In-Game Options** - settings that belong to one of the game's options are listed next to it: Console Gamma, Movie Display, SMAA, Frame Rate and Display Mode under Graphics > Advanced, Shadow Resolution, Motion Blur and Sun Shafts under Graphics > World, HUD Aspect Ratio Constraint under Interface. Everything else is under one new **Plugins** entry of the Options menu (in place of Credits, and at the end of the race's pause Options, where the fix's page also has the graphics settings): it lists Fusion Fix first and then every other loaded plugin with in-game settings. Each opens its page: a **Preset** row first, the settings, and **Restore Defaults** last (accept, then accept again to confirm). When the settings come in several categories (Graphics, Movies & Cutscenes, Camera, Controls, Interface), each category is a sub menu like the game's own Graphics sub menus, and Preset and Restore Defaults are in a **Preset** sub menu first. All settings are stored in `NFSProStreet.FusionFix.cfg` next to the plugin, which the fix writes with every setting and a comment above each; settings can also be changed on fusionfix.io or in FusionFixHub.
- **Presets** - Vanilla (no free look, a 60 FPS limit, no cutscene borders, no SMAA or raw mouse, intros shown), Recommended (the defaults) or Enhanced (adds console gamma, sun shafts and 4096 shadows), picked with left/right on the Preset row of the fix's page and applied with accept, then accept again to confirm; they never change window mode, language, sensitivities or controls
- **Language** - the game's language on the fix's Interface screen (after a restart), offering only the languages whose text files are installed. Korean, Chinese and Thai crash this exe and aren't offered (#665)
- **Skip Intro** - bypass startup FMVs
- **Skip Press Start** - the title screen continues by itself
- **Display Mode** - borderless, bordered, resizable, or borderless fullscreen; in every mode the picture is neither cropped nor blurred on scaled desktops
- **FPS Limit** - synced to the monitor refresh rate (the default), twice the refresh rate, or a fixed value from 30; the game itself limits races to 30 FPS
- **Controller Settings** - all 26 driving controls can be remapped on a gamepad.
- **On-screen keyboard** - with a controller, the game's own on-screen keyboard opens for the alias name. Typing on a real keyboard still works.
- **Gamepad Support** - Xbox, PlayStation, Switch and other controllers through [Xidi](https://github.com/samuelgr/Xidi) using XInput (PlayStation and Switch pads use Steam Input or DS4Windows): the Xbox 360 version's default controls, controller button names in the controls menu and console button icons in the front end (Xbox or PlayStation icons, Xbox in Auto, PlayStation when chosen in the menu); Xbox pads get the same controls when Xidi isn't loaded, with both triggers on one axis (pressing both at once cancels them out)
- **Controller Buttons** - The menu background no longer shows through the button icons
- **Stick Dead Zones** - separate dead zones for the left and right stick, in percent (default 10)
- **Vibration** - the controller vibrates as in the Xbox 360 version: hitting walls, landing, sliding and spinning tires, nitrous and hard hits of the shock absorbers. Can be turned off in the fix's Controls settings
- **Field of View** - multiplies the driving camera field of view from 0.5 to 2.0 (default 1.0) and applies while the game runs; native angle limits still apply; menus, movies and the garage keep theirs
- **Custom Save Directory** - redirect user files to any subfolder in the game directory
- **Registry-Free Settings** - optionally saves all game settings to `settings.ini` instead of the registry
- **Shadow Resolution** - configurable dynamic shadow resolution (1024 / 2048 / 4096 / 8192 in the menu, up to 16384 on fusionfix.io or in FusionFixHub)
- **Motion Blur** - turn motion blur off without affecting the other World FX
- **Sun Shafts** - rays of sunlight around trees, banners, cars and everything else in front of the sun; off by default, on in the Enhanced preset
- **Console Gamma** - a custom gamma curve that creates a more contrasted image with deeper colors (off by default, on in Enhanced)
- **SMAA** - enhanced subpixel morphological antialiasing as a post-processing effect (Off or SMAA), listed next to the game's own anti-aliasing; on by default, off in the Vanilla preset
- **AA Artifact Fix** - hides the 1px lines at the screen edges caused by MSAA (top and left, or all sides)
<br clear="both">

---

## Camera

<img src="https://thirteenag.github.io/screens/nfsps/camera.gif" width="400" align="right" style="margin: 0 0 16px 24px;" alt="Mouse look in-game">

- **Mouse/Stick Look** - free look for the chase cameras with the right stick or the mouse. Like the car camera of GTA San Andreas, the look direction stays fixed in the world while the car turns; after the return delay the camera eases back behind the car. With shifting on the right stick (as in the Xbox 360 layout), the stick only turns the camera sideways. Experience *Need for Speed: ProStreet* like never before with new camera angles. Free look, stick and mouse sensitivity, invert look, horizontal-only right stick, return delay, return speed and Field of View are on the fix's Camera screen (Options > Plugins > Fusion Fix).
<br clear="both">

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://thirteenag.github.io/screens/nfsps/main1.jpg" alt="Before 16:9"> | <img src="https://thirteenag.github.io/screens/nfsps/main2.jpg" alt="After 16:9"> |
| Original 16:9 output | Correct 16:9 aspect ratio with proper scaling |

</div>

---

## Window and focus

- **Pause When Unfocused** (Interface screen) - on by default: the game pauses and mutes while another window is active, like the original. Turn it off to keep the game running in the background; it then ignores the keyboard and pads until you switch back.
- **Mouse Pointer** - the pointer stays hidden during movies, loading screens, race cutscenes and driving. It returns when you use the mouse in menus.
- **Confine Cursor** (on fusionfix.io and in FusionFixHub, on by default, applies while the game runs) keeps the pointer inside the game window. Switching away, moving the window, opening system menus or disabling the setting releases it.
- **Raw Mouse Input** (Camera screen) - free look reads the mouse without Windows pointer acceleration and without losing movement at high polling rates.
- **Check for Updates** (Interface screen) - off by default; when on, the game asks fusionfix.io once per start whether a newer version of the fix is out and tells you in the main menu.
- In windowed modes the window opens centered on the monitor it is on.

**Display Mode** offers Fullscreen, Windowed with borders or desktop Borderless, plus resizable and borderless-at-render-size modes. Changes apply after a restart. After updating from an older release, choose the mode again.

Shadow Resolution can keep the game’s original quality-dependent sizes with Original (used by Vanilla), or override them after a restart.

## Known limits

- The fix needs version 1.1 of the game (`nfsps.exe` from patch 1.1 or a digital release); update an older disc version before installing it.
- The frame-rate setting requires a restart and also selects the simulation rate. Unlimited rendering and separate limits for menus and loading are not supported.

---

## Installation

1. Download the `.zip` from this release.
2. Extract the contents directly into the game folder - the same folder as `nfsps.exe`. Keep `Xidi.32.dll` and `Xidi.ini` next to it for gamepad support (`dinput8.dll` loads Xidi).
3. Launch the game once to create `scripts\NFSProStreet.FusionFix.cfg`.
4. Change the settings in the game's Options menu under Plugins (and next to the game's own options), in FusionFixHub, or on fusionfix.io. Restart the game when an option requires it.

<details>
  <summary> Contributors (click to expand) </summary>

@AeroWidescreen

</details>

---

## Notes

Presets don't change the compatibility workarounds.

Restore Defaults resets that plugin's settings. Setting values keep the menu's native text size; unusually long values and choice labels continue automatically every 12 seconds. An open choice list keeps its original values until it closes, then refreshes from the plugin. Selected settings show their full description beside the footer controls, with longer help continuing every 12 seconds. Changing a setting that needs a restart shows a separate acknowledgement notice. Settings that cannot change in the current state appear disabled and keep their help available.

Added menu text is shown in English when the game is set to Russian.

## Support the project

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

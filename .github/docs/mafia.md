<div align="center">

<img src="https://thirteenag.github.io/screens/mafia/main2.jpg" width="760" alt="Mafia: The City of Lost Heaven Fusion Fix">

**Mafia: The City of Lost Heaven Fusion Fix** adds proper widescreen support, corrects aspect ratio, HUD, field of view and FMV playback, and includes a range of quality-of-life improvements.

[Website](https://thirteenag.github.io/wfp#mafia) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Aspect Ratio** - corrected for all rendered elements
- **HUD** - repositioned and scaled to match the active aspect ratio; HUD Aspect Ratio Constraint 4:3 keeps the original centered HUD
- **Field of View** - corrected for widescreen; the field of view multiplier applies while the game runs and affects normal on-foot and driving cameras while preserving scripted, aiming and cutscene views. **Increased Cutscene FOV** lets cutscenes show more at the sides, above and below than their original framing; off by default
- **FMVs** - videos keep their own shape: with **Videos: Fill** they are as large as the screen allows, with **Original Aspect** they appear as in the original game, inside a centered 4:3 picture
- **Shadow Resolution** - choose the original size or 128 × 128 for sharper shadows under people and cars. Restart the game to apply the change.
- **Shadow Flickering** - fixed the z-fighting of shadows
- **Map / Text / Menus** - scaled to match the active aspect ratio, with centered 4:3 or widescreen map layouts
- **Loading Screens** - replaced loading pictures (TGA or BMP) keep the proportions of their image at every resolution: a 16:9 picture fills a 16:9 screen, and the mission name, the logo and the progress bar stay in their places on it. The original pictures look as before
- **Cutscenes** - restores the original 4:3 shot composition and fits its visible image to the screen; borders can be off, letterbox, pillarbox, or both, with optional sliding animations
- **Selected Menu Row** - the line under the selected row is thick and bright red, as on PlayStation 2, at every resolution
- **UI Scaling** - radar blips, crosshair details and the cursor scale with resolution
- **Controller Look Speed** - the right stick turns the camera at the same moderate speed at any frame rate, on foot, while aiming and in the car, with finer control near the center
- **Looking Back in Cars** - looking back keeps the chase camera at its usual distance, even while aiming a gun or with Free Camera in Cars turned off. Release the look button to return smoothly.
- **Controls Page in a Car** - the Player Controls page shows the same controller buttons in a car as on foot, and no longer lists saved controller assignments that the chosen layout replaces
- **Inventory with a Controller** - the inventory names the controller's buttons, X drops the selected weapon, and screenshot keys no longer switch the prompts to the keyboard. A button that chooses something in the inventory or another menu, or closes it, does nothing else in the game until it is pressed again, so that choosing a weapon with A doesn't crouch or jump
- **Weapons in a Car with a Controller** - with the Modern layout, D-pad Down changes to the next weapon while driving, as the mouse wheel does, and LB to the previous one while the transmission is automatic; with the Mafia II layout, D-pad Left and Right change the weapon in a car as they do on foot while the transmission is automatic, and the left stick click opens the inventory
- **Walking with the Left Stick** - with the Modern and Mafia II layouts, tilting the left stick slightly walks and tilting it fully runs
- **Skipping Videos with a Controller** - A, B or Start skips the start-up videos and the intro film, in every controller layout, as any key does on the keyboard
- **Sniper Binding** - saved sniper-mode controls are retained when loading a profile
- **Game Over Audio** - restores the game-over sound.
- **Pause Menu** - rain, water from broken hydrants and other looping sounds in the world pause and resume where they left off.
- **Mission Script Timing** - above 60 FPS, mission scripts keep the speed they have at 60 FPS, so timed events such as the Free Ride Extreme sea monster and bombs no longer run faster at high frame rates
- **Refresh Rates Above 255 Hz** - fullscreen uses the full refresh rate chosen in Setup (for example 280 or 360 Hz) instead of a wrong low one
- **Display Changes** - no crash when the screen mode changes while another program takes over the screen, for example during a display mode switch or a graphics setting change
- **Loading a Mission** - no crash while a mission with rain or other particle effects loads after another one
- **Closing the Game** - no crash when quitting after a shootout; bullet marks no longer lose graphics memory each time they are reused

---

## New Options

- **Eye Animations** - restores the original character models with moving eyes from `A2.dta`, bypassing their static-eyed replacements in `A8.dta`; loose replacement models remain supported
- **Car Scratches** - restores the original 1.0 scratch opacity on 1.1 and 1.2, while retaining native 1.0 behavior
- **Original Race Difficulty** - on 1.1 and 1.2, race opponents drive at their version 1.0 speeds again (1.1 slowed the easier opponent levels and changed how they wait for the player), which makes the Fair Play race harder; applies while racing
- **Radar Map** - draws the PC city map inside the radar with a smooth circular mask, Xbox-sized car footprints and smooth speed-based zoom. Zooms out between 0 and 60 km/h (about 37 mph), doubling the visible world range; the map and blips scale together with resolution. The red cross at the destination is thicker and has a black edge, so it stands out on the map's red roads. On the race track, the city map is hidden and the radar remains visible.
- **Free Camera on Foot** - the camera turns freely around the player with the mouse or right stick and shows the whole body. The player walks where you steer relative to the view and keeps standing as he is while you look around. With a controller the camera turns after him when he walks to the side, so the left stick alone takes him around corners. While aiming, shooting or fighting he faces the crosshair, with strafing as usual, and with a gun the camera moves over his right shoulder. The change camera key turns the view behind him. Off by default, which keeps the original camera; turn it on with the **Free Camera on Foot** option
- **Free Camera in Cars** - optional free car camera controlled by mouse or right stick. While aiming and shooting, the view rotates independently from the current orbit position, retaining native camera collision and weapon targeting. Turn it on with the **Free Camera in Cars** option; it uses the game's look bindings, sensitivity, inversion and stick deadzones. Automatic return delay and speed are configurable
- **Water** - reflective water: the sea, the harbor and the river reflect the sky, the city and the ships in moving waves. The reflection blends with the game's own water depending on the viewing angle, and the sun leaves a highlight on the waves. **Reflective (High Quality)** draws the reflection at full resolution, **Reflective** at half resolution, **Original** keeps the game's water. Works with and without the bundled D3D8-to-D3D9 wrapper; with it, the waves and the sun highlight are drawn in more detail
- **Draw Distance** - sets how far the world is drawn. The native Plugins menu includes the distance setting. The advanced editor in FusionFixHub also lets you limit which original distances the fix overrides.
- **FPS Limit** - live gameplay and race frame pacing, with a default of 60 FPS; choose a limit, Monitor refresh rate, or Unlimited
- **Portable engine settings** - Mafia reads its initial engine configuration from Setup.exe and saves subsequent engine settings in the fix's configuration file.
- **Window Mode** - fullscreen, framed window or borderless; the chosen mode applies at startup. Alt+Enter switches between fullscreen and the last window mode and keeps the framed window's position. The framed window keeps the chosen resolution on high-DPI displays
- **Toggle Crouch** - press the crouch control once to crouch and again to stand up, instead of holding it. Works with the keyboard, mouse buttons and the controller, with whatever control you assigned. Under a low ceiling you stand up as soon as there is room, and the inventory or the pause menu doesn't end the crouch. Off by default
- **Vibration** - the controller vibrates as in the Xbox version: when you shoot, are hit, land after a fall, crash a car or slide with it. Works with every controller layout and is on by default
- **Stick Deadzones** - configurable deadzones for the left and right stick (otherwise the camera just spins on its own)
- **Xbox 360 Gamma** - a custom gamma curve that produces a higher-contrast image with deeper colors
- **SMAA** - enhanced subpixel morphological antialiasing as a post-processing effect
- **Multisampling (MSAA)** - smooths the edges of roofs, wires, cars and characters with 2, 4 or 8 samples per pixel, or as many as the graphics card supports up to that number. Fades, loading screens, videos and the game over screen are covered right up to the screen edges. Works in every window mode and together with SMAA. **Off** keeps the antialiasing chosen in Setup.exe
- **Anisotropic Filtering** - keeps road, pavement and wall textures sharp at flat viewing angles, from 2x to 16x, and helps against thin or bald spots in the hair of character models. The HUD, the menus and the text stay as they are

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://thirteenag.github.io/screens/mafia/main1.jpg" alt="Before 4:3"> | <img src="https://thirteenag.github.io/screens/mafia/main2.jpg" alt="After 16:9"> |
| Original 4:3 output | Correct 16:9 aspect ratio with proper HUD and FOV |

</div>

---

## Settings and menu

The fix creates `scripts/Mafia.FusionFix.cfg` on first launch; FusionFixHub can change the settings while the game runs. Presets: **Vanilla** (the original game with only its bugs fixed: no free camera, Xbox radar, eye animations or draw distance override, original water, texture filtering and edges, original intro and cutscene bars), **Recommended** (the defaults: SMAA, 4x multisampling, 16x anisotropic filtering, reflective water, skip intro and both cutscene borders) and **Enhanced** (adds the free camera on foot, 8x multisampling and the console gamma).

In game, **Options** (title menu and pause menu) has one added row, **Plugins**: it lists Mafia Fusion Fix first, then every other loaded plugin with settings. Each plugin's page starts with its Preset row (left/right to choose, Enter twice to apply), lists its settings and ends with Restore Defaults (Enter twice; resets that plugin's settings to their defaults). A plugin with several categories lists them, each opening its own list. A list longer than the screen scrolls with Up and Down, Page Up/Page Down, Home/End, the mouse wheel or the marks beside its first and last rows; Back returns to the row you came from. The selected option's help is shown under the list. Mafia's Options have only Control and Audio pages (video settings are in Setup.exe), so all of the fix's settings are on its own page. Press **F1** for the selected option’s complete help text. Closing help returns to the same option. Use Up and Down or Page Up/Page Down to scroll long help. The Plugins menu shows a restart warning at the bottom while a restart-only change is pending.

HUD Aspect Ratio Constraint, Multisampling, Anisotropic Filtering, Water, Cutscene Borders, Animated Cutscene Borders, Videos (including during playback), Free Camera on Foot, Free Camera in Cars with its return delay and speed, Controller Layout, Vibration, Gameplay FOV Multiplier, Increased Cutscene FOV, Pause on Focus Loss, Raw Mouse Input, Toggle Crouch, Gamepad Icons, FPS Limit and Check for Updates apply at once. Resolution changes require a restart. Confine Cursor is also available in the native plugin menu.

**Raw Mouse Input** keeps the game’s native relative DirectInput mouse movement and removes its per-frame movement cap. Sensitivity and inversion remain controlled by the game. **Gamepad Icons** offers Xbox, PlayStation and Nintendo artwork; Auto uses Xbox. The bundled Xidi wrapper connects XInput controllers to the game’s native DirectInput controls.

**Controller Layout: Modern** adds controller bindings alongside your saved keyboard and mouse controls. **Mafia II** does the same with the default controls of Mafia II. Choose **Original** to use your saved controller assignments instead. Changing layouts does not overwrite your saved controls. The Controls pages show the keyboard or mouse binding alongside the controller picture of the chosen layout.

With Modern, the left stick moves (a slight tilt walks, a full tilt runs), the right stick looks, RT fires and LT uses the game's sniper aim. A jumps, B crouches, X reloads and Y interacts. The bumpers change weapons; clicking the left stick changes walking speed, and clicking the right stick hides the weapon. Back opens the map and Start pauses. In menus, use the stick or D-pad to navigate, A to confirm, B to go back and Y for help. Start pause and menu navigation also work with the Original layout.

For the Modern and Mafia II layouts, Gamepad Camera Speed adjusts the right stick independently of mouse sensitivity. With Original, the right stick follows the game's Aiming sensitivity sliders. Invert Gamepad Y reverses the stick's vertical look relative to the game's own inversion setting. Both apply immediately.

While driving, RT accelerates and LT brakes, both by how far they are pressed, and the left stick steers. A uses the handbrake, X/B change gears and the left stick click sounds the horn. LB changes to the previous weapon with the automatic transmission and operates the clutch with the manual one. RB fires and the right stick click reloads. D-pad Up toggles the speed limiter, Down changes to the next weapon, Left changes manual/automatic transmission and Right changes the camera.

With Mafia II, on foot:

| Control | Action |
|---|---|
| Left stick / right stick | Move (slightly tilted: walk) / look |
| RT / LT | Fire / sniper aim |
| RB / LB | Reload / jump and climb |
| X | Whistle |
| Y | Action, enter a car |
| A | Crouch |
| B | Hide weapon |
| Left stick click / right stick click | Inventory / objectives |
| D-pad Left / Right | Previous / next weapon |
| D-pad Down | Drop weapon |
| Back / Start | Map / pause |

While driving:

| Control | Action |
|---|---|
| RT / LT | Accelerate / brake and reverse |
| Left stick / right stick | Steer / look |
| LB | Look back |
| A / B | Speed limiter / handbrake |
| X / Y | Horn / leave the car |
| Right stick click | Change the camera |
| RB | Fire |
| Left stick click | Inventory, also changes the weapon |
| D-pad Left / Right | Automatic transmission: previous / next weapon. Manual transmission: gear down / up |
| D-pad Up / Down | Manual or automatic transmission / reload |
| Back / Start | Map / pause |

**Check for Updates** is off by default. When enabled, an available update appears in the native Plugins menu.

Long plugin names may be shortened in the list; select a row to read its full name in the help area.

If **Plugins** is missing from Options, configure the fix in FusionFixHub or on fusionfix.io.

## Known limits

- Draw Distance is an absolute distance in metres, rather than a multiplier.

- The title menu retains its original frame clock. The live limiter and frame-rate counter cover gameplay. The game simulates in whole milliseconds and originally never ran faster than 62.5 FPS outside races (races were not capped). Game speed stays correct at any limit, but above 60 FPS each frame's step is rounded to a whole millisecond (6 or 7 ms at 144 FPS, 2 ms at 500 FPS), so movement and car physics run in less even steps. Unlimited stops at about 1000 FPS, the engine's one-millisecond minimum.
- Controller artwork replaces native binding labels; the tutorial hints that name default keys and the screen lines that name menu keys (the car viewer's "H - show mode", where X switches the mode on the controller, the inventory's "Enter-Select, X-Drop", and the race results' "F2 to Hide Results", where Back hides them) show the controller buttons while the controller was used last; a key or mouse click switches them back. The key-assignment window keeps "Esc - Exit": there a controller button is assigned rather than closing the window.
- On versions 1.0, 1.1 and 1.2, open **Options → Plugins** to change settings. All three versions support controller menu navigation and pausing with Start.

---

## Installation

1. Download the `.zip` from this release.
2. Extract the contents directly into the game folder - the same folder as `Game.exe` and `LS3DF.dll`. On Steam this is the inner `Mafia` folder (`steamapps\common\Mafia\Mafia`); the outer folder also has a `Game.exe`, but not the rest of the game.
3. Launch the game once to create `scripts/Mafia.FusionFix.cfg`.
4. Configure the fix on fusionfix.io, in FusionFixHub or in the game's menu, then restart the game for settings that require it.

> [!NOTE]
> Multisampling and anisotropic filtering work with and without it. **Xbox 360 Gamma**, **SMAA**, and controller artwork require the D3D8 to D3D9 wrapper, which is bundled and enabled by default in `d3d8.ini` (`UseD3D8to9=1`).

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

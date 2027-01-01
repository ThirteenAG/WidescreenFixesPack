<div align="center">

<img src="https://thirteenag.github.io/screens/nfstherun/attract.jpg" width="760" alt="Need for Speed: The Run - FusionFix">

**Need for Speed: The Run Fusion Fix** unlocks the frame rate, including cutscenes, fixes crashes, improves the windowed mode, adds a free-look camera, extra graphics options, unlock options and quality-of-life improvements.

[Website](https://thirteenag.github.io/wfp#nfstherun) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/NFSTheRun.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Crash Fix** - fixes the random crashes during races, where the renderer met an object whose mesh streaming had already freed
- **Effects crash** - fixes the crash when many effects play at once, as at the first explosion of Stage 8, Event 5
- **Post-race crashes** - fixes crashes in the post-race and reward screens and when leaving a stage from the post-race screen
- **Crash when leaving a race** - fixes a rare crash when quitting a race while other cars are still looking for their way
- **Minimap Fix** - fixes parts of the road missing on the minimap
- **Missing road** - the road no longer goes missing after a reset or on entering the next part of the route, with the car falling through it
- **Car lighting** - tyre marks on the road no longer make parts of your car lit and motion blurred like the road
- **Police lights** - the police car Jack takes in Chicago keeps its emergency lights on after the scene in which he drives off
- **Scene sounds** - sounds of scenes no longer play twice above 30 FPS
- **Stage Select** - a stage played from Stage Select keeps its final time after a restart instead of showing as locked
- **Audio freeze** - fixes a freeze when a sound plays at an extreme pitch
- **Challenge Series** - Escape gets back out of the Challenge Series list when playing offline, instead of starting to sign in
- **Display scaling** - the game gets the full resolution on scaled desktops, and its window has square corners on Windows 11
- **High frame rates** - snow spray, drift smoke and dirt dust no longer fill the screen above 30 FPS, the wheels turn on every frame, and the engine sound no longer gets stuck at one tone; trees knocked down by avalanches, the planes over Chicago and opening car doors move smoothly
- **Cutscene effects** - the depth of field blur and the film grain of the security camera scenes look as strong at high resolutions as at 720p
- **Cutscene crash** - fixes an occasional crash when a cutscene starts
- **Cutscene cars** - cars in cutscenes no longer stay without mirrors and trim for most of a scene above 30 FPS; their detailed models load first
- **Shadows** - shadows start right at the object that casts them instead of a short way off, in cutscenes and races: cups and bottles on a table, faces, and the spoiler on your car's boot
- **Dialogue** - speech no longer stops in the middle of a line while the game is loading in the background
- **Smooth Reflections** - the car reflections move with the car on every frame instead of 30 times a second
- **Controllers** - Xbox controllers always have the right buttons and working triggers, on any controller slot and when connected during the game; the game uses the controller you pressed last
- **Vibration** - works again after the controller was disconnected and reconnected, and stops while another window is active
- **Button prompts** - show controller or keyboard icons for the device you used last, in menus and races

---

## New Options

<img src="https://thirteenag.github.io/screens/nfstherun/introskip.jpg" width="360" align="right" style="margin: 0 0 0 24px;" alt="Gameplay">

- **Skip Intro** - enables faster loading by bypassing startup FMVs and login prompts; without the Origin client running the game no longer waits for it at startup
- **Field of View** - multiplies the race camera's field of view (0.5 to 2.0, default 1.0, applies at once); cutscenes and scripted shots keep their own
- **Window Mode** - the game's Windowed setting as the game's own window, a framed window that can be resized, or borderless (the default), sized to the selected resolution. Custom window sizes are kept when a level loads, with the game rendering at that size and a wider horizontal view on wider windows. The window is centered on its current monitor when the style is reapplied.
- **Confine Cursor** (on fusionfix.io and in FusionFixHub, on by default) - keeps the pointer inside the game window while the game is active; switching to another window releases it
- **Unlock Frame Rate** - the game uses the VSync setting from its options everywhere, so it isn't held at 30 FPS in races and load screens; in game version 1.0 the race camera moves on every frame as well
- **Unlock Cutscenes** - cutscenes and quick-time events also run above 30 FPS. The camera, characters and cars move together on each frame, with smoother motion just after camera cuts. The world around a scene no longer disappears when the scene starts.
- **Frame Rate Limit** - applies at once: Game limit keeps the game's own, Refresh rate uses the display's, or a number from 30 to 1000 (turn VSync off in the game's settings to go above the refresh rate)
- **Console Gamma** - a custom gamma curve that creates a more contrasted image with deeper colors; off by default, on in the Enhanced preset
- **Depth of Field** - off keeps the whole picture sharp in cutscenes; on by default, off in the Enhanced preset
- **Motion Blur** - off keeps the surroundings sharp at speed; on by default and in every preset
- **Ambient Occlusion** - soft shadows in corners, under cars and where objects meet, from an effect the game has but never turns on. Lamps, signs and lit windows keep their full brightness and glow. On by default, off in the Vanilla preset
- **Street Lamp Shadows** - cars, posts and rails cast shadows in the light of street lamps, which the game has only for a few lights. Up to three lamps around the car have them at a time; the low lamps with round globes stay without. On by default, off in the Vanilla preset
- **Headlight Shadows** - cars, posts and rails block the headlights of your car and of the nearest other car within 60 metres, and cast shadows. Lamps and headlights share three shadow maps, and headlights come first, so fewer street lamps have shadows with it. Off by default, on in the Enhanced preset
- **Road Shadows** - bridges, raised roads, support pillars, walls and roadside barriers cast shadows in sunlight and headlights. Some tunnels and underpasses get darker, as sunlight no longer leaks in. Off by default, on in the Enhanced preset
- **Far Shadows** - the last band of sun shadows reaches 650 metres instead of the few hundred metres many levels give it, so trees, hills and buildings further down the road cast shadows too. The shadows near the car stay as sharp. Off by default, on in the Enhanced preset
- **Full Car Reflections** - bridges, overpasses and other objects that the game leaves out of the car reflections show in them too. Off by default, on in the Enhanced preset
- **Water Reflections** - the sky, buildings and bridges reflect at water level. Road reflections stay the same. Off by default, on in the Enhanced preset
- **Hide Barrier Reflections** - the orange arrow barriers at corners no longer show up as bright white shapes in the car reflections; the barriers themselves stay. On by default, off in the Vanilla preset
- **Sun Shafts** - rays of sunlight around trees, buildings, cars and everything else in front of the sun; off by default, on in the Enhanced preset
- **Anti-Aliasing** - SMAA (the default) smooths edges before the HUD is drawn and keeps fine detail sharper than the game's own FXAA, which has no option in the game; FXAA keeps the original, Off uses neither
- **Takedown cutscenes** - wrecking a police car shows the wreck in slow motion with black bars. Off keeps the race camera, the HUD and the controls, so you drive on without a break; the XP, the messages and the chase stay the same. On by default and in every preset
- **Hide HUD in takedowns** - hides the race HUD while the camera shows a wrecked police car; messages and XP stay. Off by default, on in the Enhanced preset
- **Hide Autolog times** - hides the comparison with the stage leader or the closest friend under the race time; the race time, your position and everything else stay. Off by default and in every preset
- **Automatic quick time events** - quick time events play out by themselves like cutscenes: no button prompts and no objective or goal text during them; their slow motion stays. Can only be changed in the main menu. Off by default and in every preset
- **Anisotropic Filtering** - minimum anisotropic filtering level (16 by default), from the next level loaded
- **Shadow Resolution** - higher shadow map resolution than the game offers. Restart after changing it. Shadow draw distance follows the level’s native settings.
<br clear="both">

<p align="center"><img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/nfstherun/river.webp" width="760" alt="The Chicago River at night with Water Reflections"><br><sub>The Chicago River with Water Reflections</sub></p>

---

## Camera

<img src="https://thirteenag.github.io/screens/nfstherun/camera.gif" width="400" align="right" style="margin: 0 0 16px 24px;" alt="Mouse look in-game">

- **Mouse/Stick Look** - free look for the chase camera with the right stick or the mouse. Like the car camera of GTA San Andreas, the look direction stays fixed in the world while the car turns; after the return delay the camera eases back behind the car. Experience *Need for Speed: The Run* like never before with new camera angles. Return delay, return speed, stick and mouse sensitivity, invert look and horizontal-only right stick are on the fix's Camera page.
- **Raw Mouse Input** - on by default: free look reads the mouse's own movement, without Windows pointer acceleration and without losing movement at high polling rates.
- Press **LS + RS** simultaneously to toggle between the original Free Look camera and the new one.
<br clear="both">

---

## Unlocks

- **Unlock All Cars** - unlocks all vehicles in the garage
- **Unlock Challenges** - unlocks all challenge content
- **Unlock Everything** - unlocks all content in the game

---

## In-Game Options

- **Plugins** - one new entry in the game's Settings menu, in the main menu and in the race's pause menu. It lists the Fusion Fix first and then every other loaded plugin with in-game settings. Each opens its page: a **Preset** row first (Vanilla, Recommended or Enhanced, applied when picked), then the settings by section (Display, Camera, Controls, Graphics, Game). Left and right change a setting at once; the help line at the bottom describes the highlighted row. All settings are stored in `plugins/NFSTheRun.FusionFix.cfg` and can also be changed on fusionfix.io or in FusionFixHub.
- The main menu takes its menus when it first appears, so after picking a preset, or a change made outside the game, the main menu's pages show the earlier values until the game is started again; the race's pause menu always shows the current values. When a changed setting applies after a restart, or a newer version of the fix is out (**Check for Updates**, off by default; asks fusionfix.io once per start), the help line of the Plugins entry says so.

---

## Installation

1. Download the `.zip` from this release.
2. Extract the contents directly into the game folder - the same folder as `Need For Speed The Run.exe`.
3. Launch the game once to create `plugins/NFSTheRun.FusionFix.cfg`, then configure options in the game (Settings > Plugins), on fusionfix.io or in FusionFixHub.
4. Launch the game.

---

## Widescreen

- **Aspect ratio and field of view** - the game's own: the 3D view takes its aspect ratio from the viewport and keeps the vertical field of view (Hor+). The fix adds no aspect code; Field of View multiplies the race camera on top.
- **HUD and menus** - the race HUD's edge widgets follow the screen edges. **HUD Aspect Ratio Constraint** can instead keep them within a centered 4:3, 16:9, 21:9, 32:9 or custom box; Auto uses the available width. Menus and centered or projected HUD elements retain their original layout.
- **Cutscenes** - in-engine, framed for 16:9; the game draws no letterbox bars of its own. **Cutscene Borders** (Display page, applies at once): Pillarbox puts black bars at the sides on screens wider than 16:9, so a cutscene shows its original 16:9 framing; Letterbox widens the cutscene's view to the whole 16:9 frame on narrower screens and puts bars above and below; Both (the default) does each where it applies; Off shows the full picture across the screen, like the original. Subtitles and menus stay in their 16:9 box and are never covered.
- **Videos** - VP6 movies are drawn into a 1280x720 texture that the Scaleform screens show, so they keep 16:9 like the menus; there is no separate full-screen movie path to change. Skip Intro skips the startup movies.
- **Window modes** - fullscreen is the game's own Fullscreen option; Window Mode chooses how its windowed mode looks. Switching back to the game's own window takes effect on the next start. The game keeps running in the background when another window is active, like the original.
- **Settings** - in the game (Settings > Plugins), on fusionfix.io or in FusionFixHub, in English, French, German, Italian and Spanish (by default the game's language picks the in-game text). Skip Intro, Unlock Frame Rate, Unlock Cutscenes, Shadow Resolution and the unlocks apply after a restart, Anisotropic Filtering and Automatic quick time events from the next level, all other settings at once. Presets don't change window mode, sensitivities, invert look, horizontal-only stick look or the deadzone.
- **Ambient occlusion** - the engine's own effect, with the Ambient Occlusion setting (Graphics page).
- **Anti-aliasing** - SMAA, the game's own FXAA or none, with the Anti-Aliasing setting (Graphics page).

## Known limits

- Separate movie display modes are not supported.
- The garage monitor "shake" in one cutscene also happens in the original at 30 FPS.
- Button prompts have Xbox and keyboard icons only.

## Support the project

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

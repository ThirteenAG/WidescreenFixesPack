<div align="center">

<img src="https://thirteenag.github.io/screens/gta3/main2.jpg" width="760" alt="Grand Theft Auto III Fusion Fix">

**Grand Theft Auto III Fusion Fix** adds proper widescreen support, corrects HUD, FOV and cutscene letterboxing, and includes a range of quality-of-life improvements.

[Website](https://thirteenag.github.io/wfp#gta3) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTA3.FusionFix/dllmain.cpp)

</div>

---

## Fixes

<table>
<tr>
<td width="58%" valign="middle">

- **Aspect Ratio** - corrected for all rendered elements
- **HUD** - repositioned and scaled to match the active aspect ratio; optional constraint (Auto, 4:3, 16:9, 21:9, 32:9, or custom), also for rampage counters and the replay text; configurable scale for HUD, radar and subtitles; the weapon icon and other HUD pictures show no stray line at their edges at any HUD size or resolution
- **Field of View** - corrected for widescreen
- **Resolution List** - every video mode of 640x480 and more is listed, whatever video memory the game detects
- **Other Plugins** - no crash at launch when another plugin changes the same places in the game's code
- **Default Resolution** - a first start (no settings file) uses the desktop resolution in 32-bit colour, also with Windows display scaling above 100%
- **Cutscenes** - FOV and letterboxing adjust properly with the aspect ratio
- **Player Setup** - the player model keeps the size of the original menu at every field of view
- **Sky** - smooth color gradients without visible bands
- **Display Changes** - no crash when another program takes the screen or changes the display mode while the game runs; the game picks up again once the screen is free

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gta3/hud.jpg" width="360" alt="Widescreen HUD">

</td>
</tr>
</table>

---

## New Options

<table>
<tr>
<td width="58%" valign="middle">

- **In-game menu** - the fix's settings are in the game's own menu, in the main menu and in the pause menu, each with a short description under the list. Console gamma, field of view and anti-aliasing are rows of **Options > Display Setup**, next to brightness, draw distance and the resolution; the game's Restore Defaults there resets them too. Everything else is under **Options > Plugins**: the fix first, then every other plugin with settings (such as Fusion Rain Droplets and III.VC.SA.WindowedMode, which sets the window mode). Each plugin's page has its own Preset row (Vanilla, Recommended, Enhanced; press twice to apply), its settings or a row per category that opens them, and Restore defaults. Every list scrolls with Up and Down, Page Up/Page Down, Home/End, the mouse wheel or the scroll bar's arrows, and Back returns to the row you came from. Most settings apply at once, the others at the next start. When another mod has changed the game's menu screens, the Plugins pages stay out of the menu and the settings are in the settings file, on fusionfix.io and in FusionFixHub
- **Settings** - stored in `GTA3.FusionFix.cfg` next to the `.asi`, which the fix writes on its first start with every setting and a comment above each. Change settings in the game, on fusionfix.io or in FusionFixHub (also while the game runs)
- **Cutscene Borders and Frame Rate Limit** - the Display Setup rows Cutscene Borders (off, letterbox, pillarbox, or both; letterbox and pillarbox by default) and Frame Limiter (unlimited, the monitor's refresh rate, or 30 up to 240 FPS; any value up to 1000 in the settings file, on fusionfix.io and in FusionFixHub) are settings of the fix: presets, the website and FusionFixHub set them too. Above 30 FPS, timers, mission countdowns, HUD flashing, particles, smoke, the handbrake and the wheels' rolling resistance, fading sounds, clouds and script-moved gates and lifts keep the game's original speed, an exploded car falls back to the ground instead of staying in the air, and a tap of the horn switches the siren of emergency vehicles on and off while a longer press sounds the horn, as at 30 FPS
- **Field of View** - a multiplier (0.5 to 2.0) of the gameplay cameras' field of view, on top of the widescreen correction; cutscenes keep theirs, and the scopes, first-person aims and scripted cameras keep their own zoom.
- **Skip Intro** - starts with the loading screen and the main menu, without the logo videos (on by default, after restart)
- The intro videos keep their 4:3 shape, centred with black bars at the sides: never cut off or stretched
- **Animated Cutscene Borders** - the borders slide in and out
- **Menu Aspect Ratio** - the menus and their mouse input stay in a centered area of this aspect ratio (16:9 by default; Auto uses the whole screen). A resolution chosen in Display Setup in a window resizes the menus and the game picture with it, without stretching
- **Menu Frame Rate Limit** - a separate frame rate limit for the menus (60 FPS by default)
- **HQ Radar Disc** - draws the radar's ring at a higher resolution when the game's own texture is used
- **Light Squares Up Close** - car headlights and taillights keep their square glow when the car is near the camera, as in the original game (Vanilla preset); off by default, which shows it only on cars further away

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gta3/menu.jpg" width="360" alt="In-game options">

</td>
</tr>
<tr>
<td colspan="2" valign="middle">

- **Controllers** - Xbox and other XInput controllers work without extra mods, in the menus too, with vibration (Vibration setting). While a controller is used, the controls screen shows its buttons. **Modern Controls** use the Definitive Edition's default layout: hold LT to aim over the shoulder and walk or run while shooting (the sniper rifle and rocket launcher use their scope, the left stick zooms), RT fires, B attacks, A sprints, X jumps, Y enters, LB takes the next weapon, RB puts the camera behind you, R3 looks behind; in vehicles RT accelerates, LT brakes, A fires the vehicle's weapon, RB is the handbrake, X/B look left/right, L3 is the horn, d-pad up starts a side mission, d-pad right changes the radio station, d-pad left sets off a car bomb. The PC game has no weapon or radio wheel, so those are single presses, and d-pad left on foot takes the previous weapon. Off keeps the original PS2 layout. With GInput installed, the fix leaves controllers to GInput
- **Mouse** - raw relative movement, always on, keeps the game's sensitivity and inverted-axis settings. Buttons, wheel and menu cursor keep their native behavior; GInput handles its own input when installed. Window modes come from the III.VC.SA.WindowedMode plugin.
- **Button Icons** - prompts and help texts show the buttons of the device you used last: controller icons (Auto uses Xbox; PlayStation or Nintendo can be selected manually) and keyboard and mouse keys as icons; they switch as soon as you change device
- **Free Camera** (on in the Enhanced preset) - the rotating cameras of the later games, for the right stick and the mouse alike. On foot the camera turns freely around the player, who walks and runs where you steer, under the camera; it goes behind the player on the camera-behind button and while shooting. Hold the aim button (the right mouse button, or LT with Modern Controls) or fire a gun to aim: the camera moves over the player's right shoulder, the player turns with it and the shots go where the crosshair points; the scope weapons keep their scope. In vehicles a chase camera swings behind the way you drive, with its own distance and height for each kind of vehicle; the right stick, or the mouse when it doesn't steer, turns it, and the tank's turret and the fire truck's water cannon follow it. Camera speed and inverted look are adjustable
- **Update Notice** - optional, off by default: tells you once in game when a newer version of the fix is out
- **Keep Radio Station** (off in every preset) - every vehicle with a radio plays the station you listened to last (or keeps the radio off), instead of a station of its own; police radios and stations set by a mission stay as they are

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **No Island Loading** - loads all island data at once, removing the loading screen between islands
- **Zone Cull Fix** - disables zone culling so objects stop disappearing

</td>
<td width="42%" valign="middle" align="center">

<img src="https://github.com/user-attachments/assets/b92987de-9b82-4c25-ae9e-1f879154910b" width="360" alt="Seamless world">

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **Anti-Aliasing** - Off or SMAA
- **Forced MSAA** - enables multisampling at any supported level (in the settings file and FusionFixHub)
- **AA Artifact Fix** - hides the 1px lines MSAA leaves at the screen's edges: at all sides (default) or only at the top and left

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gta3/msaa.jpg" width="360" alt="Antialiasing">

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **Console Gamma** - a custom gamma curve that produces a higher-contrast image with deeper colors
- **Widescreen Menu Background** - fills the screen with the menu background; turn it off to show the whole background with black borders. Transparent Menu takes precedence
- **Transparent Menu** - makes the menu background transparent with a blur

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gta3/gamma.jpg" width="360" alt="Xbox 360 gamma">

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **Speed Sensitive FOV** - FOV increases with car speed
- **VCS Camera Shake** - enables GTA: Vice City Stories style camera shake in vehicles at high speed; **Shake Start Speed** and **Shake Intensity** set the speed it starts at and how strong it is
- **Text Outline** - replaces text shadows with a thin or thick outline (thick by default)

</td>
<td width="42%" valign="middle" align="center">

<img src="https://github.com/user-attachments/assets/1f62e1bc-a508-49a3-a7cb-77a5d9b3e1c5" width="360" alt="Gameplay options">

</td>
</tr>
</table>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://thirteenag.github.io/screens/gta3/main1.jpg" alt="Before 4:3"> | <img src="https://thirteenag.github.io/screens/gta3/main2.jpg" alt="After 16:9"> |
| Original 4:3 output | Correct 16:9 aspect ratio with proper HUD and FOV |
| <img src="https://thirteenag.github.io/screens/gta3/vanilla_stretched_ultra.jpg" alt="Before stretched ultrawide"> | <img src="https://thirteenag.github.io/screens/gta3/vanilla_fixed_ultra.jpg" alt="After fixed ultrawide"> |
| The game would also be stretched in ultrawide | Fusion Fix makes it work with any aspect ratio |

| <img src="https://thirteenag.github.io/screens/gta3/vanilla_fixed_ultra169.jpg" alt="Hud constraint"><br>An option to constrain the HUD is also available |
|:---:|

| <img src="https://github.com/user-attachments/assets/305b8d1f-97cb-4f93-92f2-75fa1a9b0b85" alt="Animated cutscene borders"><br>Animated cutscene borders |
|:---:|

</div>

---

## Known limits

- There is no built-in window mode or cursor confinement: window modes and playing on while the game is in the background come from the separate III.VC.SA.WindowedMode plugin, which adds its own page under **Options > Plugins**.
- The menu's Frame Limiter goes up to 240 FPS; higher values, up to 1000, are set in the settings file, on fusionfix.io or in FusionFixHub.
- The field-of-view multiplier leaves cutscenes, scopes, first-person aiming and scripted cameras unchanged.

---

## Installation

1. Download the `.zip` from this release.
2. Extract the contents directly into the game folder - the same folder as `gta3.exe`.
3. Launch the game. Change the settings in **Options > Display Setup** and **Options > Plugins**, on fusionfix.io, or in FusionFixHub. The fix creates `scripts\GTA3.FusionFix.cfg` on its first start.
4. Anti-aliasing, console gamma and the transparent menu need d3d8to9, which the included Ultimate ASI Loader (`d3d8.dll`) provides with `UseD3D8to9=1` in `scripts\global.ini`.

> [!NOTE]
> Installing [SilentPatch](https://silentsblog.com/mods/gta-iii/) is strongly recommended - it's the perfect companion to this fix and essentially required, fixing numerous bugs, crashes and progression issues.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

You need to tell Wine explicitly to use the correct DLL overrides required for this plugin. There's more than one way to achieve it.

**Method 1**: `WINEDLLOVERRIDES` variable lets you temporarily specify DLL overrides. It can be used from a command line as well as in the Steam launcher. In the case of the command line, simply prepend the usual start command with:

```
WINEDLLOVERRIDES="d3d8=n,b"
```

For Steam, head to the game's properties and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="d3d8=n,b" %command%`.

**Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Grand Theft Auto III in `$HOME/.steam/steam/steamapps/compatdata/12100/pfx`. Then you need to run `winecfg` with that path:

```
WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/12100/pfx" winecfg
```

Select the `Libraries` tab and fill the combo box with the name of the library you wish to override and hit `Add`. You can verify that it's been added to the list below with `(native, builtin)` suffix. Then close the window with the `OK` button.

Related Wine documentation:
* [More on DLL overrides](https://wiki.winehq.org/Wine_User's_Guide#DLL_Overrides)
* [More on WINEDLLOVERRIDES method](https://wiki.winehq.org/Wine_User's_Guide#WINEDLLOVERRIDES.3DDLL_Overrides)

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Project2DFX

<div align="center">

**[III.Project2DFX](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gta3)** - a visual upgrade that pairs perfectly with this Fusion Fix. It adds the Project2DFX LOD corona effect to Grand Theft Auto III, lighting up the entire city with thousands of distant lamppost and streetlight glows and greatly extending the draw distance.

[Download](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gta3) · [Website](https://fusionfix.io/p2dfx)

<img src="https://raw.githubusercontent.com/ThirteenAG/III.VC.SA.IV.Project2DFX/refs/heads/master/.github/docs/videos/iii_demo.webp" alt="III.Project2DFX">

</div>

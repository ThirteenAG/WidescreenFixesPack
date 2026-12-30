<div align="center">

<img src="https://thirteenag.github.io/screens/gtasa/main2.jpg" width="760" alt="Grand Theft Auto: San Andreas - Fusion Fix">

**Grand Theft Auto: San Andreas Fusion Fix** adds proper widescreen support, unlocks every resolution, corrects HUD, FOV and cutscene letterboxing, and includes a range of quality-of-life improvements.

[Website](https://thirteenag.github.io/wfp#gtasa) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTASA.FusionFix/dllmain.cpp)

</div>

---

## Fixes

<table>
<tr>
<td width="58%" valign="middle">

- **Resolution** - unlocks all resolutions in Advanced Display Options, including ultrawide
- **Other Plugins** - no crash at launch when another plugin changes the same places in the game's code
- **Default Resolution** - a first start (no settings file) uses the desktop resolution, also with Windows display scaling above 100%
- **Aspect Ratio** - corrected for all rendered elements
- **HUD** - repositioned and scaled to match the active aspect ratio; optional constraint (Auto, 4:3, 16:9, 21:9, 32:9, or custom), also for the wanted stars, mission names and rampage counters; configurable scale for HUD, radar, subtitles and weapon icons
- **School Results** - the results panel is centered under the medal at driving, bike, boat and flight school
- **Field of View** - corrected for widescreen
- **Cutscenes** - FOV and letterboxing adjust properly with the aspect ratio
- **Sky** - no longer distorts in widescreen, and its color gradients are smooth, without visible bands

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/hud.jpg" width="360" alt="Widescreen HUD">

</td>
</tr>
</table>

---

## New Options

<table>
<tr>
<td width="58%" valign="middle">

- **In-game menu** - the fix's settings are in the game's own menu, in the main menu and in the pause menu. Console gamma is a row of **Options > Display Setup** (after Brightness), field of view and SMAA rows of its **Advanced** screen (after Widescreen and the game's Anti Aliasing); the game's Restore Defaults there resets them too. Everything else is under **Options > Plugins**: the fix first, then every other plugin with settings (such as Fusion Rain Droplets and III.VC.SA.WindowedMode, which sets the window mode). Each plugin's page has its own Preset row (Vanilla, Recommended, Enhanced; press twice to apply), its settings or a row per category that opens them, and Restore defaults, with the selected setting's description at the bottom of the screen. Every list scrolls with Up and Down, Page Up/Page Down, Home/End, the mouse wheel or the arrows beside it, and Back returns to the row you came from. Most settings apply at once, the others at the next start (the page then says so above its rows)
- **Settings** - stored in `GTASA.FusionFix.cfg` next to the `.asi`, which the fix writes on its first start with every setting and a comment above each. Change settings in the game, on fusionfix.io or in FusionFixHub (also while the game runs)
- **Field of View** - a multiplier (0.5 to 2.0) of the gameplay cameras' field of view, on top of the widescreen correction; cutscenes keep theirs.
- **Skip Intro** - starts with the loading screen and the main menu, without the title screens and logo videos (on by default, after restart)
- The intro videos keep their 4:3 shape, centred with black bars at the sides: never cut off or stretched
- **Animated Cutscene Borders** - the borders slide in and out
- **Menu Aspect Ratio** - the menus and their mouse input stay in a centered area of this aspect ratio (16:9 by default; Auto uses the whole screen)
- **Fullscreen Map** - the pause menu's map fills the whole screen, whatever the menu aspect ratio (on by default)
- **Menu Frame Rate Limit** - a separate frame rate limit for the menus (60 FPS by default)
- **HQ Radar Disc** - draws the radar's ring at a higher resolution when the game's own texture is used
- **In-Game Options** - a Cutscene Borders mode (off, letterbox, pillarbox, or both) and the Frame Limiter option turned into a full FPS selector (off, 30 up to 240 FPS), both available right in the Display menu and also in the settings file, FusionFixHub and the presets. Above 30 FPS, mission countdowns and other timers, HUD flashing, the burning of an upside-down car, lightning, the spinning-down of vehicles and objects, and script-moved gates and doors keep the game's original speed, an exploded motorcycle falls back to the ground instead of staying in the air, and a tap of the horn switches the siren of emergency vehicles on and off while a longer press sounds the horn, as at 30 FPS
- **Subtitles** - large subtitle sizes stay on screen

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/menu.jpg" width="360" alt="In-game options">

</td>
</tr>
<tr>
<td colspan="2" valign="middle">

- **Controllers** - Xbox and other XInput controllers work without extra mods, in the menus too (Start opens and closes the pause menu, B goes back), with vibration. **Modern Controls** (Enhanced preset) use the Definitive Edition's default layout: hold LT to aim over the shoulder and walk or run while shooting, RT fires, B attacks, A sprints, X jumps, Y enters, LB takes the next weapon, RB is the action button and answers the phone, L3 crouches, d-pad left shows the stats; in vehicles RT accelerates, LT brakes, A is the nitro, RB the handbrake, X/B look left/right, d-pad right changes the radio station, d-pad right and left answer yes and no; as a passenger RT fires the drive-by, aimed with the right stick; in aircraft LB/RB are the rudder. The PC game has no weapon or radio wheel, so those are single presses. Off keeps the original PS2 layout. On the map A sets the target and Y shows the legend. Vibration can be turned off. With GInput installed, the fix leaves controllers to GInput
- **Mouse** - raw relative movement keeps the game's sensitivity and inverted-axis settings. Buttons, wheel and menu cursor keep their native behavior; GInput handles its own input when installed.
- **Button Icons** - prompts, help texts and the menus' hints at the bottom of the screen show the buttons of the device you used last: controller icons (Auto uses Xbox; PlayStation or Nintendo can be selected manually) and keyboard and mouse keys as icons; they switch as soon as you change device. Camera speed and inverted look are adjustable
- **Update Notice** - optional, off by default: tells you once in game when a newer version of the fix is out
- **Keep Radio Station** (off in every preset) - every vehicle with a radio plays the station you listened to last (or keeps the radio off), instead of a station of its own; emergency vehicles, vehicles without a radio and stations set by a mission stay as they are

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **HUD Scaling** - configurable width and height scale for the HUD, radar and subtitles
- **Weapon Icon** - the weapon icon keeps its proportions

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/scaling.jpg" width="360" alt="HUD scaling">

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **Transparent Menu** - makes the menu background transparent with a blur
- **Disable Speed Blur** - turns off the motion blur overlay of fast vehicles; the other post-processing stays
- **Console Gamma** - a custom gamma curve that produces a higher-contrast image with deeper colors
- **AA Artifact Fix** - hides the 1px lines MSAA leaves at the screen's edges: at all sides (default) or only at the top and left
- **Anti-Aliasing** - Off or SMAA

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/graphics.jpg" width="360" alt="Graphics options">

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **Pause on Focus Loss** - on opens the pause menu when the game window loses the focus, also with III.VC.SA.WindowedMode's own pause off; off keeps the game running in the background
- **Crosshair Fix** - disables the small white dot shown while aiming with some weapons
- **Text Outline** - replaces text shadows with a thin or thick outline (thick by default)
- **VCS Camera Shake** - enables GTA: Vice City Stories style camera shake in vehicles at high speed; **Shake Start Speed** and **Shake Intensity** set the speed it starts at and how strong it is

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/gameplay.webp" width="360" alt="Gameplay options">

</td>
</tr>
</table>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://thirteenag.github.io/screens/gtasa/main1.jpg" alt="Before 4:3"> | <img src="https://thirteenag.github.io/screens/gtasa/main2.jpg" alt="After 16:9"> |
| Original 4:3 output | Correct 16:9 aspect ratio with proper HUD and FOV |
| <img src="https://thirteenag.github.io/screens/gtasa/vanilla_stretched_ultra.jpg" alt="Before stretched ultrawide"> | <img src="https://thirteenag.github.io/screens/gtasa/vanilla_fixed_ultra.jpg" alt="After fixed ultrawide"> |
| The game would also be stretched in ultrawide | Fusion Fix makes it work with any aspect ratio |

| <img src="https://thirteenag.github.io/screens/gtasa/demo.webp" alt="Animated cutscene borders"><br>Animated cutscene borders |
|:---:|

</div>

---

## Known limits

- There is no built-in window mode or cursor confinement: window modes come from the separate III.VC.SA.WindowedMode plugin, which adds its own page under **Options > Plugins**.
- The menu's Frame Limiter goes up to 240 FPS.
- The field-of-view multiplier leaves cutscenes unchanged.

---

## Installation

1. Download the `.zip` from this release.
2. Extract the contents directly into the game folder - the same folder as `gta-sa.exe`. The fix needs the 1.0 US executable of the game (the 1.0 US `gta_sa.exe`, also as `gta-sa.exe`); the Steam and Rockstar Games Launcher executables must be downgraded to it first.
3. Launch the game. Change the settings in **Options > Display Setup** and **Options > Plugins**, on fusionfix.io, or in FusionFixHub. The fix creates `scripts\GTASA.FusionFix.cfg` on its first start.

> [!NOTE]
> Installing [SilentPatch](https://silentsblog.com/mods/gta-sa/) is strongly recommended - it's the perfect companion to this fix and essentially required, fixing numerous bugs, crashes and progression issues.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

You need to tell Wine explicitly to use the correct DLL overrides required for this plugin. There's more than one way to achieve it.

**Method 1**: `WINEDLLOVERRIDES` variable lets you temporarily specify DLL overrides. It can be used from a command line as well as in the Steam launcher. In the case of the command line, simply prepend the usual start command with:

```
WINEDLLOVERRIDES="vorbisFile=n,b"
```

For Steam, head to the game's properties and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="vorbisFile=n,b" %command%`.

**Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Grand Theft Auto: San Andreas in `$HOME/.steam/steam/steamapps/compatdata/12120/pfx`. Then you need to run `winecfg` with that path:

```
WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/12120/pfx" winecfg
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

**[SA.Project2DFX](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtasa)** - a visual upgrade that pairs perfectly with this Fusion Fix. It adds the Project2DFX LOD corona effect to Grand Theft Auto: San Andreas, lighting up the entire state with thousands of distant lamppost and streetlight glows and greatly extending the draw distance.

[Download](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtasa) · [Website](https://fusionfix.io/p2dfx)

<img src="https://raw.githubusercontent.com/ThirteenAG/III.VC.SA.IV.Project2DFX/refs/heads/master/.github/docs/videos/sa_demo.webp" alt="SA.Project2DFX">

</div>

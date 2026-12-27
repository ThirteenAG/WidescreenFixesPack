<div align="center">

<img src="https://thirteenag.github.io/screens/scda/main2.jpg" width="760" alt="Splinter Cell: Double Agent Fusion Fix (PC)">

**Splinter Cell: Double Agent Fusion Fix (PC)** corrects widescreen scaling and field of view, adds raw mouse input and controller support, and offers shadow, glow, and lighting options.

[Website](https://thirteenag.github.io/wfp#scda) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCellDoubleAgent.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** — Set the output resolution on fusionfix.io or in FusionFixHub.
- **Aspect ratio** — Correct widescreen aspect ratio scaling.
- **HUD** — Correct HUD scaling for widescreen.
- **Field of view** — Adjust the normal following camera live; 1.00 is neutral and extra widening is bounded to 150°.
- **Cinematics** — Cutscene Borders keeps the authored framing. Both adds side bars on wider screens and top/bottom bars on narrower screens; Off fills the screen with a Hor+ view.
- **Videos** — Keep the movie’s own aspect ratio with borders where needed.

### Input and compatibility

- **Mouse input** — Add raw mouse input support.
- **Gamepad** — Support controllers through [Xidi](https://github.com/samuelgr/Xidi).
- **Audio** — Restore EAX support through [DSOAL](https://github.com/kcat/dsoal).
- **AI hearing** — Fix the [AI hearing issue](https://www.youtube.com/watch?v=uX_FcPvM64c).
- **Loading videos** — A loading video ends as soon as the level is ready. Spoken briefings play on: press Enter, Space, Esc or A on the controller to end them, also while the level is still loading.
- **Story movies** — The movie after the first mission and the credits can also be skipped with Enter, Space, or A and B on the controller.
- **Faster loading** — Levels start without the long wait after the loading video, and no longer flash on screen before they begin.
- **Quick saves** — Quick saves are no longer deleted after several loading screens, F8 loads quick saves made in another level, and Continue finds the newest save of the profile.
- **Switching away from the game** — Alt-Tab, minimizing and resolution changes no longer end in a black screen or a crash, also with the minimap open and during saves and videos.
- **Crash in the prison mission** — Fix a random crash while the first prison level loads.
- **Water** — Pools and other water no longer flash black.
- **Background sounds** — Ambient sounds no longer go silent when another object with a sound disappears, and a rare crash from the same cause is fixed.
- **Loading screens** — The loading picture is shown whole with black bars. On screens wider than 16:9, loading videos and their caption strips keep the 16:9 layout in the middle of the screen.
- **Startup crash** — Fix the crash on startup that otherwise needs the `-ll` command line switch.

## Options

- **Shadows** — Increase shadow resolution, and keep dynamic shadows and lights visible four times farther away than the game's highest setting.
- **Glow, bloom and reflections** — Increase the resolution of glow, bloom and reflection effects.
- **Blur** — The picture behind lock picking, keypads and other close-ups is blurred as strongly as on Xbox 360, or stays sharp.
- **Console gamma** — The darker, higher-contrast picture of the Xbox 360 version. On by default.
- **Brightness in a window** — The brightness setting and the gamma of each level also work in a window, so the picture is the same as in fullscreen.
- **Vision mode transitions** — Switching night, thermal and electronic vision wipes across the screen as on Xbox 360.
- **Separate scope vision** — The SC20K scope has its own vision mode as on Xbox 360: switch it while aiming and the picture around the scope keeps its mode.
- **Anisotropic filtering** — Keep textures sharp at steep viewing angles, up to 16x.

### Startup and frame rate

- **Frame rate limit** — Limit FPS up to 60, the highest rate at which AI and physics work correctly; 60 FPS by default.
- **Skip intro** — Skip startup intros.
- **Forced walk** — Run during forced-walk sections.
- **Save location** — Keep profiles and saves in Documents\My Games\Splinter Cell Double Agent or in the Save folder of the game instead of the hidden ProgramData folder. Saves already made are not moved; copy them from ProgramData\Ubisoft\SplinterCell4\Save\Offline to keep playing them.

### Lighting

- **Goggles** — Keep the original lights, which change with your visibility, or pick one of the Splinter Cell Blacklist suit light colors: Classic Green, Topaz, Voron Red, Navy, Pink, Violet, White, Gold, Amber or Ghost Blue.
- **RGB lighting** — Support [Logitech G LIGHTSYNC RGB Lighting](https://www.logitechg.com/innovation/lightsync-rgb.html).
- **Suit indicators** — Use Blacklist-style indicators that respond to the player's visibility.
- **Console lighting** — Lights are as bright as on Xbox 360, twice the strength of the PC version, and levels lose the blue tint the PC version puts over them. In Cozumel, the lamp at the ship's deck door hangs where it does on Xbox 360, so the door frame is no longer pure white. Each area has the tones, glow and fog of the Xbox 360 version, clouds, glass, smoke and the view under water included: New York is no longer nearly black, and Kinshasa is not washed out. Together with **Console gamma**, this gives the Xbox 360 picture. Night vision has the brightness and tones of the Xbox 360 version, without the grey haze.
- **Antialiasing (SMAA)** — Smooths jagged edges on railings, cables and characters. Text and the HUD stay sharp. Has no effect while the game's own antialiasing is on.
- **Night vision softness** — Optionally gives night vision the soft, blurred picture of the Xbox 360 version. Works together with **Console lighting**.
- **Thermal vision grain** — The grain has the size and strength it has on Xbox 360, instead of almost disappearing at high resolutions.

---

## Settings

Open Options > Plugins > Splinter Cell Double Agent Fusion Fix in the single-player menu, including from Pause > Options. On/off options show On or Off, while indicator and color choices use names. Each list scrolls with Up and Down, Page Up/Page Down or the shoulder buttons, Home/End or the mouse wheel; categories open their own list, and Back returns to the row you came from. The selected option's help is shown under the list; F1 opens all of it. FusionFixHub and fusionfix.io also configure the fix. HUD aspect ratio changes apply to the HUD after the next loading screen: Auto puts the HUD at the screen edges, 4:3 keeps the original layout. The gameplay FOV multiplier changes the normal following camera; aiming, cinematic and minimap views keep their own framing.

Raw Mouse Input has a separate sensitivity multiplier. Raw Mouse Data bypasses Windows mouse speed and acceleration. Sensitivity changes apply while playing and are kept when changing presets. The live frame rate limit defaults to 60 FPS; Monitor follows the display refresh rate up to 60. Higher rates are not offered because AI and physics misbehave above 60 FPS.

The fix never changes the game's own ini files. Native Graphics Overrides (off by default, in the configuration file) uses the graphics values from the fix's configuration instead of the game's Video menu; leave an individual value empty to keep the game's choice. Controller bindings from the fix are used only for buttons that have no binding in the game's settings, so bindings changed in the game's menu are kept. A custom loading image can be placed beside the plugin with the same filename and a `.png` extension.

Window Mode selects fullscreen, a framed window or borderless and applies on restart. A framed window uses the chosen client resolution; borderless renders at the target monitor’s resolution. Pause on Focus Loss and Confine Cursor apply immediately. Check for Updates is off by default; enabling it shows an available update in the game’s own menu.

Gamepad Icons uses Xbox labels in Auto; PlayStation and Nintendo labels are selected manually. Gamepad Camera Speed scales the right stick live, with 1.00 preserving the game’s speed and deadzone. Use the game’s own Invert Look Up/Down option for vertical inversion. Vibration can be disabled independently. Controller input stays with the game and the bundled Xidi.

The fix covers the single-player game only; the multiplayer game (SCDA-Online) is not changed.

## Known limits

- The frame rate is limited to 60 FPS, because AI and physics misbehave above it.
- The fix covers the single-player game only; SCDA-Online is not changed.
- HUD aspect ratio changes reach the HUD after the next loading screen.
- Some custom window sizes are absent from the game's resolution list; set them with the fix's resolution settings. If the display reports fewer than seven modes, some entries can repeat.

## Configuration

The added settings and help text are available in English, French, German, Italian and Spanish. Choose Text Language in FusionFixHub to override the automatic choice. If the game language cannot be identified, English is used.

Recommended uses the default setup. Vanilla and Enhanced offer alternative presets. Settings marked for restart take effect on the next launch. If Plugins is unavailable in your game version, use FusionFixHub or the generated `.cfg` file.

Vanilla uses the original shadow, glow and reflection resolutions, the original light brightness and shadow distance, keeps forced walking and disables the added RGB lighting. Single Core Affinity is an experimental compatibility option for loading hangs; it is off by default and can reduce performance.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game’s installation folder, preserving its directory structure. The included files belong under `SCDA-Offline/System`.
3. Launch the game to create `SCDA-Offline/System/scripts/SplinterCellDoubleAgent.FusionFix.cfg`.
4. Configure in Options > Plugins, on fusionfix.io or in FusionFixHub. Live settings apply while playing; the menu identifies settings that require a restart.

> [!WARNING]
> Non-Windows users (Proton/Wine) need to perform a **DLL override**.
>
> <details>
> <summary>Click here for details</summary>
> <br>
>
> You need to tell Wine explicitly to use the correct DLL overrides required for this plugin. There's more than one way to achieve it.
>
> ###
>
> **Method 1**: `WINEDLLOVERRIDES` variable lets you temporarily specify DLL overrides. It can be used from a command line as well as in the Steam launcher. In the case of the command line, simply prepend the usual start command with:
>    ```
>    WINEDLLOVERRIDES="winmm,dinput8,dsound,dsoal-aldrv,Xidi.32=n,b"
>    ```
> For Steam, head to the game's properties and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="winmm,dinput8,dsound,dsoal-aldrv,Xidi.32=n,b" %command%`.
>
>  ![steam-wine-dll-override](https://silentsblog.com/assets/img/setup/steam-wine-dll-override.png)
>
> **Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Splinter Cell: Double Agent in `$HOME/.steam/steam/steamapps/compatdata/13580/pfx`. Then you need to run `winecfg` with that path:
> ```
> WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/13580/pfx" winecfg
> ```
> Select the `Libraries` tab and fill the combo box with the name of the library you wish to override and hit `Add`. You can verify that it's been added to the list below with `(native, builtin)` suffix. Then close the window with the `OK` button.
>
> ![winecfg-dll-override](https://silentsblog.com/assets/img/setup/winecfg-dll-override.png)
>
> Related Wine documentation:
> * [More on DLL overrides](https://wiki.winehq.org/Wine_User's_Guide#DLL_Overrides)
> * [More on WINEDLLOVERRIDES method](https://wiki.winehq.org/Wine_User's_Guide#WINEDLLOVERRIDES.3DDLL_Overrides)
> </details>

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

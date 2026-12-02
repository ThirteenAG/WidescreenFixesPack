<div align="center">

<img src="https://thirteenag.github.io/screens/scct/main2.jpg" width="760" alt="Splinter Cell: Chaos Theory Fusion Fix">

**Splinter Cell: Chaos Theory Fusion Fix** corrects widescreen scaling and field of view, adds raw mouse input and controller support, and restores EAX audio through DSOAL.

[Website](https://thirteenag.github.io/wfp#scct) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SplinterCellChaosTheory.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** — Set the output resolution on fusionfix.io, in FusionFixHub or in the game's menu.
- **Aspect ratio** — Correct widescreen aspect ratio scaling.
- **HUD** — Correct HUD scaling for widescreen.
- **Field of view** — Adjust the field of view for widescreen.
- **Videos** - Original shows them as the game does, whole inside its centred 4:3 frame with black bars around them; Fill fits the whole movie to the screen. Nothing is cut off or stretched.
- **Window modes** — Fullscreen, windowed or borderless, using the game's own window mode (the game always forced fullscreen at startup). Alt+Enter switches between fullscreen and the window mode. A window is centered; at the desktop resolution its frame lies outside the screen. Sharp on high-DPI displays, no rounded corners on Windows 11. Changing the window size rebuilds native render targets so the scene and HUD follow the new aspect ratio.

### Input and compatibility

- **Mouse input** - Use raw mouse input with a separate sensitivity multiplier, and choose whether Windows mouse speed and acceleration apply.
- **Gamepad** — Support controllers through [Xidi](https://github.com/ThirteenAG/Xidi). Choose Xbox, PlayStation or Nintendo button labels for the Joystick page of the Controls menu; Auto uses Xbox. While the controller was used last, loading screen tips and co-op training messages name its buttons and sticks instead of keys and the mouse, in every language. Vibration can be disabled independently. Camera sensitivity and inversion use the game’s own Joystick options. The d-pad moves through the interaction list (up and down) and the quick inventory instead of switching vision modes while they are open.
- **Audio** — Restore EAX support through [DSOAL](https://github.com/kcat/dsoal).
- **Saved settings** — Prevent settings from resetting on each launch.
- **High frame rates** — Camera hit, tilt and shake effects, ledge grabs while falling, cloth and animated textures keep their normal speed above 60 FPS.

## Options

- **Frame rate limit** — Choose 30–1000 FPS, Unlimited or Monitor. The default is 60 FPS.
- **Steam overlay** — Off by default. Turn it on to start the Steam overlay when the game runs from Steam; on some PCs it lowers the frame rate.
- **Skip intro** — Skip startup intros.
- **Loading prompt** — Continue automatically when a mission finishes loading (on by default).
- **Save location** — Keep profiles and saves in Documents\My Games\Splinter Cell Chaos Theory or in the Save folder of the game instead of the hidden ProgramData folder. Profiles already made are not moved; copy them from ProgramData\Ubisoft\Tom Clancy's Splinter Cell Chaos Theory\Profiles to keep playing them.

### Graphics and lighting

- **Shadows** — Increase shadow resolution, or switch to hard shadows with sharp edges and the usual darkness (Shader Model 2.0 and 3.0).
- **Goggles** — Give Sam's goggle and suit lights one of the Ops Suit Light colors from Blacklist, or keep the original lights.
- **RGB lighting** — Support [Logitech G LIGHTSYNC RGB Lighting](https://www.logitechg.com/innovation/lightsync-rgb.html).
- **Suit indicators** — Use Blacklist-style indicators that respond to the player's visibility.

---

## Settings

Open **Settings → Plugins** to configure this fix and other installed plugins. Each plugin has its own presets and Restore Defaults. Each list scrolls with Up and Down, Page Up/Page Down, Home/End or the mouse wheel; categories open their own list, and Escape returns to the row you came from. The selected setting's help is shown under the list; **F1** shows the complete description, and Escape returns.

**Window Mode** sits below Resolution on the native Display page. Choose fullscreen, windowed or borderless, then restart when prompted. The Display page's Default button also resets Window Mode.

Choose the resolution, HUD aspect ratio and gameplay field of view in FusionFixHub or on fusionfix.io. The gameplay FOV multiplier changes the normal following camera; aiming, gadgets and cinematic views keep their own framing. Extra widening stops at 150 degrees across, while 1.0 preserves the intended framing.

Video Widescreen Mode offers Original aspect (the game's centred 4:3 frame) and Fill (the default, the whole screen); both show the whole video. Story videos use the same setting. Video framing and gameplay FOV changes apply while playing.

Some videos contain black bars in the video itself; they stay visible.

Raw Mouse Input has a separate sensitivity multiplier. Raw Mouse Data bypasses Windows mouse speed and acceleration. Sensitivity changes apply while playing and are kept when changing presets.

The frame rate limit applies immediately. In the CFG, use a number from 30 to 1000 for a fixed limit, 0 for Unlimited, or -1 to follow the refresh rate of the monitor displaying the game.

Pause When Unfocused pauses through the game’s own pause and sound handling. Turn it off to keep a windowed game running in the background. Confine Cursor can be changed independently of raw input.

Check for Updates is off by default. When enabled, a newer release is announced in a native menu page; Back returns to the previous menu.

The added settings menu is for single-player. Co-op and multiplayer use their own menus. Versus runs from its own executable (Versus\System\SCCT_Versus.exe), which the fix does not cover.

## Known limits

- The fix covers single-player; co-op and multiplayer use their own menus, and Versus (`SCCT_Versus.exe`) is not covered.
- Window mode, resolution, raw mouse input, the startup skips and shadow options apply after a restart.
- Some videos have black bars in the video itself; they stay visible.
- The field-of-view multiplier leaves aiming, gadgets and cinematic views unchanged.

## Configuration

The added settings text is available in English, French, German, Italian and Spanish. Choose Text Language in FusionFixHub to override the automatic choice. If the game language cannot be identified, English is used.

Recommended uses the default setup. Vanilla and Enhanced offer alternative presets. Settings marked for restart take effect on the next launch. The supported layouts are the original retail and Steam single-player executables.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game’s installation folder, preserving its directory structure. The included files belong under `System`.
3. Launch once to create the `System/scripts/SplinterCellChaosTheory.FusionFix.cfg`, then configure the fix in FusionFixHub or on fusionfix.io. Options marked for restart need a new launch. Video framing, the gameplay FOV multiplier, frame rate limit, focus pause and cursor confinement apply live.
4. Launch the game.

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
>    WINEDLLOVERRIDES="msacm32,msvfw32,dinput8,dsound,dsoal-aldrv,Xidi.32=n,b"
>    ```
> For Steam, head to the game's properties and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="msacm32,msvfw32,dinput8,dsound,dsoal-aldrv,Xidi.32=n,b" %command%`.
>
>  ![steam-wine-dll-override](https://silentsblog.com/assets/img/setup/steam-wine-dll-override.png)
>
> **Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Splinter Cell: Chaos Theory in `$HOME/.steam/steam/steamapps/compatdata/13570/pfx`. Then you need to run `winecfg` with that path:
> ```
> WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/13570/pfx" winecfg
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

Goggles Light Color offers the ten Ops Suit Light colors from Blacklist: Classic Green, Topaz, Voron Red, Navy, Pink, Violet, White, Gold, Amber and Ghost Blue. Original keeps the game's own lights. Changing the color requires a restart.

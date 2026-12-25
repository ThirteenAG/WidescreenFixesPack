<div align="center">

<img src="https://thirteenag.github.io/screens/secondsight/main2.jpg" width="760" alt="Second Sight Fusion Fix">

**Second Sight Fusion Fix** corrects resolution handling, aspect ratio and field of view for widescreen displays, adds window modes, a frame rate limit, HUD and cutscene framing options, and skips the startup logos.

[Website](https://thirteenag.github.io/wfp#secondsight) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SecondSight.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Resolution** — The game's Graphics Options list every resolution the monitor offers (each at its highest refresh rate) instead of five 4:3 modes, and the game starts at the resolution chosen there.
- **Aspect ratio and field of view** — Correct widescreen projection for gameplay, cutscenes and the 3D menus, with the original tuned framing; it follows a resolution change.
- **Menus** — The menus stay in their 4:3 frame in the middle of the screen.
- **Display scaling** — The game gets the full resolution on scaled desktops.
- **Mouse** — Looking and aiming follow the mouse exactly: the same movement always turns the view by the same angle, in the same frame, at any speed and frame rate, and slow movements are no longer lost. This applies to the view behind the player, to first person and to aiming; when the aim reaches the edge of its range, the player turns with the mouse. After looking up or down, the camera behind the player returns to its height, as in the original game. With a wall close behind it, the camera still gives way as in the original game. The mouse sensitivity in the game's options still applies.
- **Frame rate** — The game no longer drops to a few frames per second when the PC has been running for many days.
- **Controller** — The PC version reads only the keyboard and mouse. The fix comes with Xidi, which turns an Xbox-compatible controller into the game's default keys and mouse: left stick move, right stick look, RT fire, LT aim, A, B, X, Y, LB, RB and the D-pad on the console buttons' keys, stick clicks crouch and zoom, Start the in-game menu. The layout is in `Xidi.ini`; keep the game's default controls for it.

## Options

- **Window mode** — Fullscreen, Windowed or Borderless, then restart. Windowed gives a centred window whose picture area is exactly the chosen resolution. A window as big as the monitor puts its frame outside the screen. Borderless covers the monitor and renders at its resolution. The selected game resolution applies again in Windowed or Fullscreen mode.
- **Frame rate limit** — The monitor's refresh rate (default), off, or a number of frames per second; applies at once.
- **HUD aspect ratio** — Auto keeps the HUD at the screen edges; a ratio such as 16:9 keeps it in a centred box of that shape, the left part at the box's left edge and the right part at its right edge. Applies at once.
- **Cutscene borders** — Letterbox keeps the game's bars above and below cutscenes; Pillarbox keeps the picture at 4:3 between side bars on wider screens; Both (default) does both and shows the original framing; Off fills the screen. Applies at once.
- **Movie framing** — How the logo videos at the start are shown on wider screens: the whole video inside the game's centred 4:3 frame (Original) or fitted to the screen (Fill, default); nothing is cut off.
- **Field of view** — A multiplier (0.5–2.0, default 1.0) on the gameplay camera, limited to 150 degrees horizontally; applies at once. Cutscenes keep their own.
- **Skip intro** — On by default: the game starts at the title screen, past the logo videos and the copyright screen. Needs a restart.
- **Pause in background** — In a window mode, On pauses the game while another window is active. Off keeps it running. Applies at once. Closing the window while the game is paused quits it.
- **Raw mouse input** — On by default. Reads the mouse directly, so slow movements and mice with a high polling rate lose nothing. Off reads it through DirectInput. Needs a restart.
- **Mouse sensitivity** — A multiplier (0.1–5.0, default 1.0) on the mouse speed set in the game's options, for looking and aiming. Applies at once.
- **Confine cursor** — Keeps the mouse cursor inside the game window while the game is active.
- **Check for updates** — Off by default. When on, the fix asks fusionfix.io once per start whether a newer version is out and names it in one line under the game's logo on the title screen; FusionFixHub opens when you close the game.
- **Resolution width / height** — Only in the cfg and FusionFixHub's text editor: override the resolution chosen in the game. 0 uses the game's choice.

---

## Settings and hub

The game's Options page (in the main menu and in the PDA) has a **Plugins** entry: it lists the fix and the other installed plugins with settings, each with its own pages in the style of the game's Options page. Point at a row and click to open it or change its value (the arrows step it), the wheel or Page Up/Down scroll long lists, and Back or Esc returns. Settings that need a restart say so in their description.

The fix creates `scripts/SecondSight.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io can change it, also while the game runs. Vanilla shows the intro, keeps the game's own cutscene bars, runs at the game's own frame rate and plays the logo videos with black bars; Recommended and Enhanced skip the intro, add side bars in cutscenes, fit the logo videos to the screen and limit the frame rate to the monitor's. Window, resolution and input settings aren't changed by presets. Texts are available in English, French, German, Italian and Spanish.

The settings-language choice in FusionFixHub or the settings file selects the language of the update notice; Automatic follows the language of Windows.

## Known limits

- Button prompts name the keyboard keys also when a controller is used.
- The menu logo may still sit partly above the top edge in some views.
- Wider views (field of view above 1.0) can show through-wall rendering in some locations.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/SecondSight.FusionFix.cfg` with every setting.
4. Pick the resolution in the game's Graphics Options and configure the fix under Options > Plugins, in FusionFixHub or on fusionfix.io. Restart when an option requires it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

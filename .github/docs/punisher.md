<div align="center">

<img src="https://thirteenag.github.io/screens/punisher/main2.jpg" width="760" alt="The Punisher Fusion Fix">

**The Punisher Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, field of view and video scaling for widescreen displays.

[Website](https://thirteenag.github.io/wfp#punisher) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ThePunisher.FusionFix/dllmain.cpp)

</div>

---

The included ASI loader provides Direct3D 8 to 9 conversion. Keep `d3d8.dll` and `d3d8.ini` together beside `pun.exe`. The `punisher.exe` setup launcher starts `pun.exe` to play the game.

Adds custom resolution, widescreen camera correction, a HUD and subtitles that keep their size at every resolution, a round sniper scope on every screen shape, and menu/video framing fixes. Leather, hair and metal show glossy highlights from the brightest nearby light, as on the PS2; the PC version never drew them. The menus and loading screens retain their original proportions in a centered 4:3 area. On wider screens the main menus have black side borders; in the pause menu the paused game stays visible at the sides.

Install the release in the game directory. Configure it in the game's menus, on fusionfix.io or in FusionFixHub.

## Settings

Open **Options → Plugins → The Punisher Fusion Fix** for presets, window mode, cutscene borders, video framing, graphics options, intro skipping and the update check. **Game Settings** also contains **HUD Aspect Ratio**, **HUD Scale**, **Subtitle Scale**, **Crosshair Scale** and **FOV Multiplier** beside the game's options.

A plugin's settings are one list, or a row per category that opens its own list. The selected option's description is shown under the rows, and **Back** returns to the row you came from. Each plugin has its own preset and Restore Defaults action; those actions leave the joined Game Settings values unchanged. The game's confirmed **Restore Default Settings** action also resets the added Game Settings values. A restart notice appears when an option needs the game to restart.

| Setting | Values | Default |
|---|---|---|
| Resolution width and height | 0 = desktop resolution, or a size; Hub/settings file; restart | 0 |
| HUD aspect ratio | Auto for full HUD width, or 4:3, 16:9, 21:9/custom up to 32:9; live | Auto |
| HUD scale | 0.50–1.25; 1.00 is the size at 640x480, at any resolution; live | 1.00 |
| Subtitle scale | 0.50–1.50; subtitles in play and in cutscenes, separate from the HUD; live | 1.00 |
| Crosshair scale | 0.50–1.25; the aiming reticle and the menu pointer, separate from the HUD; 1.00 is the size at 640x480; live | 1.00 |
| FOV multiplier | 0.5–2.0; larger values widen the view up to 150° horizontally; live | 1.0 |
| FPS limit | 30–1000, monitor refresh rate, or Unlimited; live | 60 |
| Video framing | Original aspect or Fill; live | Fill |
| Text language | Auto follows the Windows display language, or choose English, French, German, Italian or Spanish; Hub/settings file | Auto |
| Skip intro | On or Off; restart | On |
| Window mode | Fullscreen, Windowed or Borderless; applies at once (Borderless with a resolution other than the desktop's: restart) | Fullscreen |
| Pause when unfocused | On pauses while another window is active; live | On |
| Confine cursor | On keeps the cursor inside the active game window; live | On |
| Cutscene borders | Off, Letterbox, Pillarbox or Both; live | Both |
| Animated cutscene borders | On slides the borders like the original; Off shows them at once; live | On |
| Controller buttons | Auto (Xbox), Xbox, PlayStation or Nintendo button glyphs in prompts; live | Auto |
| Check for updates | Off makes no network request; live | Off |
| Anisotropic filtering | Off, 2x, 4x, 8x or 16x; sharper ground and walls at an angle; menus and text stay as they are; live | 16x |
| Multisampling | Off, 2x, 4x or 8x, limited to what the graphics card supports; smooths the edges of the 3D scene; live | 4x |
| PS2 colour levels | On uses the black and white levels of the PS2 version; Off keeps the lighter PC blacks; live | On |

Vanilla shows the intro and uses the original letterbox and video framing. Vanilla turns anisotropic filtering, multisampling and PS2 colour levels off; Recommended uses 16x filtering and 4x multisampling, Enhanced 16x and 8x, both with PS2 colour levels. Recommended and Enhanced skip the intro and use Fill for videos. HUD, subtitle and crosshair scale are 1.00 in all presets. The bundled videos are encoded at 4:3. Fill enlarges the theatrical clip using its verified black edges. It keeps the complete picture and titles visible. Hub texts are available in English, French, German, Italian and Spanish.

In-engine cutscenes keep their original framing: the full width of the original picture in a 16:9 frame. Narrower screens show the original bars above and below, wider screens get bars at the sides. With the borders off, cutscenes fill the screen with the gameplay view. The FOV multiplier does not change cutscenes.

With **Check for updates** on, a notice appears in the Plugins page when a newer version is available; FusionFixHub opens after the game exits when it is installed in the game folder.

Windowed mode centers the exact rendering client size in the monitor work area. At desktop resolution the client covers the monitor, with the frame outside it. Borderless uses the desktop resolution. The cursor is released when the game loses focus or confinement is disabled. The HUD and the subtitles keep their proportions and take up the same share of the screen at every resolution, with panels anchored to the screen or selected HUD aspect. The sniper scope keeps its round shape and its dark surround reaches the edges of the screen, whatever the HUD scale.

The fix’s own text is available in English, French, German, Italian and Spanish. Choose **Text language** in FusionFixHub or the settings file; Auto follows the Windows display language. Reopen the menu after changing it.

## Controller

An Xbox-style controller works without setup: the bundled Xidi (`Xidi.32.dll` and `Xidi.ini` beside `pun.exe`) turns it into the game's default keys and mouse, laid out like the console versions. PlayStation and Switch controllers work through Steam Input or DS4Windows.

| Button | Play | Menus |
|---|---|---|
| Left stick | Move | Select |
| Right stick | Look and aim | Cursor |
| RT / LT | Fire / alternate fire, throw | |
| A | Grab and use, continue | Accept |
| B | Quick kill | Back |
| X / Y | Reload / next weapon | Delete (X) |
| LB / RB | Crouch / jump and dodge | Previous / next page |
| Left / right stick click | Release held enemy / fine aim | |
| D-pad | Up: pick up weapon, down: Slaughter Mode, left: pistol, right: rifle | Select |
| Back / Start | Help / pause | Back |

In cutscenes A shows the next shot and Start skips the cutscene. While the controller was used last, prompts, tutorials and the screens' footers show its buttons with the console versions' button symbols, the choice of an interrogation method and the interrogation help name the sticks; after keyboard or mouse input they show the keys again. Changed key bindings are not followed by the controller layout.

Mouse input is read in batches on a separate thread. The game still applies its mouse sensitivity and handles button and wheel events.

## Known limits

- The field-of-view multiplier also affects scripted gameplay cameras outside cutscenes. Portraits and other menu views keep their original framing.
- Live resizing and Alt+Enter switching are unavailable; change Window Mode in the menu instead.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

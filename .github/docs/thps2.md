<div align="center">

<img src="https://thirteenag.github.io/screens/thps2/main2.jpg" width="760" alt="Tony Hawk&#x27;s Pro Skater 2 Fusion Fix">

**Tony Hawk's Pro Skater 2 Fusion Fix** corrects resolution handling, aspect ratio, HUD scaling, and field of view for widescreen displays.

[Website](https://thirteenag.github.io/wfp#thps2) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TonyHawksProSkater2.FusionFix/dllmain.cpp)

</div>

---

## Settings

Open **Options → Plugins → Tony Hawk Pro Skater 2 Fusion Fix** for the fix's settings and presets. Plugins is the last row of the Options menu on the main menu and of the in-game pause menu. `scripts/TonyHawksProSkater2.FusionFix.cfg` is created on first start; fusionfix.io and FusionFixHub change the same settings.

Up and Down choose a row, Left and Right change a value, Enter steps it forward, and Escape (controller B in the pause menu) returns one level to the row you came from. A long list shows as many rows as the menu holds and moves with the selection; "..." marks rows above or below. The fix's page holds **Preset** (applies only to this plugin), a row per settings group and **Restore defaults**. The selected row's description runs two lines at a time under the list. A restart notice appears there when a changed option needs the game to restart, and disappears when the value is set back.

| Setting | Values | Default |
|---|---|---|
| Resolution width and height | 0 = desktop resolution, or any size, including sizes the monitor doesn't list; Hub/settings file; restart | 0 |
| Window mode | Fullscreen, Windowed or Borderless; restart | Fullscreen |
| Field of view | 0.5–2.0; larger values widen the skating camera; live | 1.0 |
| HUD aspect ratio | Auto for the whole screen width, or 4:3, 16:9, 21:9, 32:9 or a custom ratio; live | Auto |
| Video aspect | Original aspect or Fill; live | Fill |
| Skip intro | Skip the publisher and studio logos and the intro movie at startup; restart | On |
| Confine cursor | On keeps the cursor inside the active game window; Hub/settings file; live | On |
| Check for updates | Off makes no network request; live | Off |

Vanilla shows the logos and the intro movie; Recommended and Enhanced skip them. The intro can still be watched in **Options → Movies**. Texts are available in English, French, German, Italian and Spanish; Automatic uses English, and **Text Language** in FusionFixHub selects another one.

## What the fix does

- **Any resolution and aspect ratio** from 5:4 to 32:9, with square pixels. The 3D view keeps the original vertical view and shows more at the sides (Hor+).
- **Default resolution:** width and height 0 use the desktop resolution, also with Windows display scaling above 100%.
- **HUD:** with **HUD aspect ratio** on Auto, the score and special meter sit at the left edge of the screen and the stance icon and the goal list at the right edge; the timer, trick names and balance meter stay centered. A ratio keeps them in a centered box of that shape. In HORSE the shared score stays centered. Nothing is stretched.
- **Menus and 2D screens** (main menu, options, skater and level select, loading screens) keep their 4:3 layout in the middle of the screen. On screens narrower than 4:3, such as 5:4, they fit the width with black bars above and below. The level-select globe and the level preview video sit inside their frames.
- **Movies** keep their picture proportions. **Original aspect** fits the entire frame inside the centered 4:3 area. **Fill** fits the picture to the full screen and removes the black bars built into the opening movie and Neversoft logo.
- **Window modes** at any Windows display scaling, without rounded corners: Windowed opens a centered window with exactly the chosen client size, also for sizes the monitor doesn't list. In windowed modes the window is not minimized when another window becomes active; the game keeps running in the background and takes keyboard input again when you return.
- **Closing the game** with the window's close button works on the title screen, during loading, while skating and in the pause menu.
- **Other programs taking the screen** (a display mode change, a full-screen program or window coming to the front) while the game starts, loads a level or plays no longer quit it; it waits and continues.

Controllers: the game reads gamepads through DirectInput and uses the first one by itself; the bundled Xidi presents an Xbox controller to it with the game's default layout (A jump, B grab, X flip, Y grind, LB and RB spin, LT nollie, RT switch, Start pause). **Options → Player Controls** changes the bindings; with Control Select on Gamepad it lists the controller's button names (A, B, LB, START...), and the end-of-heat screens of competitions say "Press A to continue" while the controller was used last. **Gamepad icons** (Gameplay) picks the names: Automatic and Xbox, PlayStation (CROSS, CIRCLE, L1...) or Nintendo; it applies at once. PlayStation and Switch pads work through Steam Input or DS4Windows set to Xbox controller mode.

**Frame rate limit** is 30–60 fps and can be changed live. Vanilla keeps the game's original 30 fps cap. Recommended and Enhanced use 60 fps.

## Known limits

- The window size is set at startup (resolution settings); resizing the window while playing isn't supported.
- The game has no letterboxed cutscenes, so there is no cutscene border setting; replays keep the game's own cameras.
- Button names are shown as words in the game's font; the game has no button pictures.

## Installation

Extract the release archive into the game folder, beside `THawk2.exe`, preserving its folders, then launch the game. Configure the fix in the game's Options → Plugins, on fusionfix.io or in FusionFixHub.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

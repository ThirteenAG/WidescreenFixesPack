<div align="center">

<img src="https://thirteenag.github.io/screens/thegodfather/main2.jpg" width="760" alt="The Godfather Fusion Fix">

**The Godfather Fusion Fix** corrects resolution handling, HUD scaling and field of view for widescreen displays.

[Website](https://thirteenag.github.io/wfp#thegodfather) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/TheGodfather.FusionFix/dllmain.cpp)

</div>

---

Adds widescreen resolution selection, correct menu proportions, native Plugins settings and a configurable frame rate limit.

Extract the release beside the game executable, preserving its folders. The fix uses `scripts/TheGodfather.FusionFix.cfg`. Configure it in the game, on fusionfix.io or in FusionFixHub.

Open **Options → Video → Plugins → The Godfather Fusion Fix**. On the Video page, press Y on an Xbox-layout controller to open Plugins. Each list scrolls with Up and Down, Page Up/Page Down (LB/RB on a controller), Home/End or the mouse wheel; categories open their own list, and Escape or B returns to the row you came from. F1 opens the complete help for the selected option. Escape on the plugins list returns to the same Video page and selection. Vanilla, Recommended and Enhanced presets retain essential corrections. A restart notice identifies options that need a new game session.

The native Video Resolution list includes all supported 32-bit display modes, sorted by width and height. Duplicate dimensions use the highest supported refresh rate. Select a mode and use the game's own OK button to apply it. Window Mode offers Fullscreen, Windowed and Borderless. A framed window follows the selected startup render size, including on a scaled desktop. Resizing the window by dragging its border changes the render size at once, in menus and in gameplay. The size is kept for the next start. The shadow under the character stays intact after a resize or after switching to another program.

Frame Rate Limit supports 30–1000 FPS, Unlimited (0) and Monitor Refresh Rate (-1). Vertical Synchronization requires a restart and can cap the frame rate at the display refresh rate; turn it off to use a higher limit. Recommended uses 60 FPS with VSync off.

Menus retain a centered 4:3 layout on wider displays and fit inside narrower windows. Character creation keeps the complete character preview visible.

HUD Aspect Ratio places the complete health, cash, weapon and radar groups at the screen edges with Auto, or inside a centered box with 4:3, 16:9, 21:9 or 32:9. Their sizes and proportions stay unchanged, including the 3D weapon picture beside the weapon name. Field of View Factor changes the normal gameplay view immediately; 1.0 is neutral, and larger values widen the view.

Cutscene Borders offers Off, Letterbox, Pillarbox and Both. Both shows the original 16:9 cinematic picture as large as the screen allows, with bars only where the screen is wider or narrower; Letterbox keeps the original bars above and below; Pillarbox limits the picture to its 4:3 frame; Off fills the screen with a wider view. The change applies immediately during a cinematic. Animated Cutscene Borders keeps the game's sliding top and bottom bars; Off shows and removes them at once.

Movie Framing offers Original Aspect, which shows the whole movie inside the game's centred 4:3 frame, and Fill, which fits the whole movie to the screen. Skip Intro controls the startup logo sequence.

Looking around, aiming and the view from behind a wall follow the mouse exactly: the same movement always turns the view by the same angle, at any hand speed and frame rate. The mouse sensitivity and the inverted axis in the game's options keep working. Raw Mouse Input (on by default) reads the mouse directly, so a mouse with a high polling rate loses nothing; it needs a restart. Mouse Sensitivity multiplies the speed set in the game's options, from 0.1 to 5.

Controller Icons offers Automatic (Xbox), Xbox, PlayStation and Nintendo artwork. Keyboard and mouse keep their own prompts. Controller Camera Speed scales right-stick camera turning (1.0 is the original speed), Invert Controller Y Axis reverses vertical right-stick camera motion, and Vibration turns controller rumble on or off; rumble stops while the game is paused or in the background.

The game no longer crashes when another program takes over the screen; it continues as soon as the screen is available again. Closing the window ends the game at once, and a save that is being written is finished first.

Pause When Unfocused stops simulation while the game is inactive. Confine Cursor (on by default) keeps the cursor inside the active game window and releases it while the game is in the background.

Check for Updates is off by default. When on, the fix checks once for a newer version and shows a notice in Plugins; FusionFixHub opens after the game exits when it is installed.

## Known limits

- Restart after changing Window Mode.
- A small part of the original tab border remains visible on Plugins pages.

The game keeps its native multisampling.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>


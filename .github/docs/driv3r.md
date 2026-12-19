<div align="center">

<img src="https://thirteenag.github.io/screens/driv3r/attract.png" width="760" alt="DRIV3R - Fusion Fix">

**DRIV3R Fusion Fix** improves widescreen support, corrects aspect ratio, HUD, FOV, and radar scaling, and includes quality-of-life improvements such as a free-look camera, modern controls, increased draw distance and functional turn indicators.

[Website](https://fusionfix.io/wfp#driv3r) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Driv3r.FusionFix/dllmain.cpp)

</div>

---

## Fixes

<img src="https://thirteenag.github.io/screens/driv3r/gameplay.jpg" width="460" align="right" style="margin: 0 0 16px 24px;" alt="Widescreen gameplay">

- **Resolution** - the resolution list always includes the highest resolutions at their highest refresh rate, and switching resolution no longer shows the game at the wrong size
- **Aspect Ratio** - corrected for ultrawide
- **Field of View** - corrected for widescreen using hor+ scaling
- **HUD / 2D Elements** - all 2D quads scaled and repositioned to match the active aspect ratio; HUD Aspect Ratio Constraint keeps them inside a centered 4:3, 16:9, 21:9 or 32:9 area
- **Radar** - position and scale corrected for any aspect ratio, including ultrawide
- **Mouse** - read every frame, without the original delay and dropped movement, so the menu cursor and mouse look respond like raw input
<br clear="both">

---

## New Options

- **Skip Intro** - bypass startup logos and notices while keeping story cinematics and Extras videos available
- **Videos** - Movies keep their proportions. Original shows them as the game does, whole inside its centred 4:3 frame with black bars around them; Fill fits the whole movie to the screen. Nothing is cut off or stretched. Recommended and Enhanced use Fill; Vanilla uses Original aspect.
- **Draw Distance** - added an option to increase draw distance
- **Window Mode** - choose fullscreen, a framed window or borderless
- **SMAA** - enhanced subpixel morphological antialiasing as a post-processing effect; restart to change
- **Frame Rate Limit** - choose a limit from 30 to 1000 FPS, follow the monitor refresh rate, or use Unlimited. The default is 60 FPS; demanding scenes may run below the selected limit.
- **Anisotropic Filtering** - sharper textures at steep viewing angles, up to 16x
- **Xbox 360 Gamma** - a custom gamma curve that produces a higher-contrast image with deeper colors; restart to change
- **Confine Cursor** - keeps the mouse cursor inside the game window
- **Pause on Focus Loss** - pauses the game while another window is active; off keeps it running in the background
- **Raw Mouse Input** - keeps every bit of mouse movement between controller updates, for smoother mouse look and menu cursor
- **Controller Icons** - Xbox, PlayStation or Nintendo button pictures wherever the game names a controller button
- **Controller Deadzone** - how far the sticks move before the game reacts
- **Vibration** - turns the controller's force feedback on or off
- **Modern Controls** - keyboard, mouse and Xbox controller bindings laid out like in modern games, used by new profiles and by Reset in the controls menu; the controller can also pause the game with Start
---

## Camera

<div align="center">

**Mouse/Stick Look** - orbit the camera around the vehicle with the mouse or the right stick, look back still works. Reset timeout, return speed, sensitivity, and vertical axis inversion are configurable on fusionfix.io, in FusionFixHub or in the game's menu.

<img src="https://thirteenag.github.io/screens/driv3r/demo.webp" alt="Demo">

</div>

---

## Turn Indicators

<div align="center">

<img src="https://thirteenag.github.io/screens/driv3r/indicators.gif" width="400" alt="Turn indicators">

**Turn indicators** activate automatically when turning a vehicle equipped with indicator lamps. Enable manual control in the game's Plugins menu, on fusionfix.io, or in FusionFixHub. Tap the configured keys or controller buttons to signal. Tap both together for the hazard lights.

</div>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://thirteenag.github.io/screens/driv3r/main1.jpg" alt="Before 16:9"> | <img src="https://thirteenag.github.io/screens/driv3r/main2.jpg" alt="After 16:9"> |
| Original 16:9 output | Correct 16:9 aspect ratio with proper HUD scaling |

</div>

---

## Settings

Open **Options → Plugins → DRIV3R Fusion Fix** from the main menu, or **Pause → Plugins → DRIV3R Fusion Fix** while playing. Each list scrolls with Up and Down, Page Up/Page Down or the shoulder buttons, Home/End, the mouse wheel or the scroll arrows; categories open their own list, and Back returns to the row you came from. Press **F1** for the selected option's help; use **Up / Down** to scroll long help and **F1 / Esc** to return. FusionFixHub and fusionfix.io offer the same settings. The first launch creates `scripts/Driv3r.FusionFix.cfg`.

Window Mode offers Fullscreen, a resizable window that starts centered, and Borderless at the monitor resolution. Restart to apply the setting. Alt+Enter switches between fullscreen and the last window mode. The game remembers the selected resolution and refresh rate.

The gameplay FOV multiplier can be changed while playing. A value of 1.0 keeps the corrected default view; the horizontal field of view is capped at 150 degrees. Confine Cursor keeps the pointer inside the active game window and releases it when the game loses focus. Modern Controls applies to new profiles and when resetting the game's controls.

Pause on Focus Loss stops the game while another window is active. Turning it off lets the game continue in the background.

Controller Icons offers Xbox, PlayStation and Nintendo artwork; Auto uses Xbox artwork. The bundled Xidi mapper connects XInput controllers to the game's native DirectInput controls. Modern Controls changes defaults for new profiles and Reset; it preserves existing saved bindings. A disconnected controller does not require changing the icon setting.

Check for Updates is optional and disabled by default. When enabled, an available release is announced in the game's Plugins page.

## Known limits

- The fix needs the game's Update 2 executable.
- Window Mode, SMAA and Xbox 360 Gamma apply after a restart.
- Modern Controls changes only new profiles and the controls menu's Reset; saved bindings stay as they are.
- There is no cutscene border setting.

## Configuration

The added settings text is available in English, French, German, Italian and Spanish. Choose Text Language in FusionFixHub to override the automatic choice. If the game language cannot be identified, English is used.

Recommended uses the default setup. Vanilla uses the game's original control defaults and disables the free camera, intro skipping, turn indicators, raw mouse input, the frame rate limit and additional graphics effects. Enhanced keeps the modern control defaults, increases draw distance and adds Xbox 360 Gamma. Presets keep your refresh-rate list setting. Settings marked for restart apply on the next launch. If Plugins is unavailable in your game version, use FusionFixHub or the generated `.cfg` file.

## Installation

1. Download the `.zip` from the release page.
2. Extract the contents directly into the game folder - the same folder as `Driv3r.exe` (Update 2 is required).
3. Launch the game once to create the `scripts/Driv3r.FusionFix.cfg`.
4. Configure the fix in FusionFixHub or on fusionfix.io. Restart the game when an option requires it.

---

## Support the project

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

<div align="center">

<img src="https://thirteenag.github.io/screens/kingkong/main2.jpg" width="760" alt="Peter Jackson&#x27;s King Kong Fusion Fix">

**Peter Jackson's King Kong Fusion Fix** corrects widescreen scaling and field of view, fixes timing and camera issues, and improves mouse and gamepad input in Gamer's Edition and Signature Edition.

[Website](https://thirteenag.github.io/wfp#kingkong) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/KingKong.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Compatibility** — Works with Gamer's Edition and Signature Edition (DirectX 9 and DirectX 8 executables).
- **Resolution list** — More display resolutions in the settings application. In a window the game uses the size you chose, also sizes your monitor has no display mode for.
- **Aspect ratio** — Correct widescreen aspect ratio scaling with a wider field of view.
- **HUD and menus** — Text, icons and menus keep their proportions. Menus stay in a centred 16:9 area on wider screens and the HUD can be kept in a centred box.
- **Field of view** — Adjust the field of view for widescreen.
- **Videos** — Original fits the whole video inside a centered 4:3 frame. Fill fits the visible picture to the screen at its own aspect ratio and removes the encoded black bars from the story and bonus movies. Subtitles remain visible.

### Timing and input

- **CPU timing** — Fix excessive game speed when CPU frequency exceeds 4.294 GHz.
- **Frame rate limit** — Limit FPS, or follow the monitor refresh rate.
- **Physics** — Physics runs in fixed steps at any frame rate; Kong To The Rescue and Chased by V-Rex no longer need a 30 FPS limit.
- **Camera shake** — Fix persistent shaking at 60 FPS after the first King Kong encounter and V-Rex encounters in the V-Rex and Call Kong levels.
- **Mouse input** — Use raw input for cursor and camera movement. Fast mouse movements turn the camera fully at every frame rate.
- **Swamp performance** — Fix very low frame rates in the Swamps and In the Mud levels on many graphics cards.
- **Fast loading** — Gamer's Edition textures load quickly without a texture cache.
- **Gamepad** — XInput controllers work through the included Xidi, in the game and in the settings application, including vibration.
- **Blur** — The stuck blur in Necropolis, Brontosaurus, In The Mud and New York is removed, and the damage overlay is no longer obscured.
- **Broken geometry** — Objects with broken geometry or textures in Gamer's Edition are hidden.

## Options

- **HUD aspect ratio constraint** — Auto spreads the HUD and on-screen text over the whole screen; a ratio such as 16:9 keeps them in a centred box. Menus keep their 16:9 layout on wider screens. Applies while the game runs.
- **Field of view** — Widen or narrow the view in play. Menus keep their framing, as do scripted cameras in Gamer's Edition.
- **Cutscene borders** — In Gamer's Edition, choose Off, Letterbox, Pillarbox or Both for scripted cameras. Changes apply while the game runs.
- **Mouse sensitivity** — Adjust the raw mouse multiplier while playing; enabling or disabling raw input requires restarting.
- **Window modes** — Choose fullscreen, windowed or borderless. The window keeps the size chosen in the settings application.
- **Vertical sync** — Synchronizes the picture with the display's refresh rate; on by default. Needs a restart.
- **Skip intro** — Skips the startup logo videos.
- **Skip title screen** — Goes from the title to the profile menu without waiting for "Press SPACE to continue". On by default; Vanilla keeps the title.
- **Pause when unfocused** — The game pauses while its window is in the background; turn it off to keep it running.
- **Confine cursor** — Keeps the cursor inside the active game window (on by default); it is released at once when the game is in the background or the option is off.

## Settings and rendering

Open **Options → Plugins** for settings and per-plugin presets, in the main menu and the pause menu of both editions. Each list scrolls with Up and Down (keys, d-pad or stick), Page Up/Page Down or the shoulder buttons, Home/End or the mouse wheel; categories open their own list, and Back (Esc, B or the Back button) returns to the row you came from. F1 shows the selected setting's details. The fix can also be configured in FusionFixHub or in `scripts/KingKong.FusionFix.cfg`. Restart the game after changing Window Mode, VSync, Skip Intro, or Raw Input Mouse. Text Language takes effect when the settings menu is reopened. The remaining settings take effect while the game runs.

When enabled, update checks run once and an available update is shown in Plugins.

The frame limiter method can only be changed in the settings file; it applies while playing. A limit of 0 is unlimited; -1 follows the monitor refresh rate. The game no longer needs the fix to restrict it to one CPU core. The fix doesn't write the game's video settings to the registry.

Widescreen, HUD, videos, input, timing and existing Direct3D 9 shader replacements remain supported. Texts are available in English, French, German, Italian and Spanish.

## Known limits

- Signature Edition: on screens wider than about 2.15:1 the dark background of the pause menu doesn't reach the sides of the screen.
- Signature Edition uses its widescreen view for scripted cameras, including any field-of-view multiplier you apply.
- The window can't be resized while the game runs (the game draws at the size it started with); choose the size in the settings application.
- Long menu entries continue on the next line.
- Gamer's Edition: a controller works out of the box with an Xbox 360 layout (Jack: A use/help, B magazines, LT arm, RT fire, RB reload, LS crouch, RS precise aim; Kong: A hit, B grab, X jump, Y rage; left stick moves) while no controller bindings are saved; SettingsApplication.exe changes them. While the controller is in use, the game's texts name its buttons instead of keys ("Press (A) to continue", "(A): Validate"), and switch back to the key names when a key or the mouse is used, also on texts already on screen. **Controller Buttons** (Plugins › Advanced) picks Xbox, PlayStation or Nintendo names for these texts and for the controls page's Default Joystick list.
- Some small effects, such as swinging chains, still move faster above 60 FPS.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/KingKong.FusionFix.cfg`.
4. Configure the fix in the game under Options → Plugins, on fusionfix.io or in FusionFixHub. Restart the game when an option requires it.

<details>
  <summary>Xbox 360 Control Scheme</summary>

<img width="1814" height="1417" alt="Xbox360ControlScheme" src="https://github.com/user-attachments/assets/e383ace8-434b-4ac4-addb-4be06102c294" />

</details>



<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

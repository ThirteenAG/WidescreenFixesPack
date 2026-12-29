<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re1/main.webp" width="760" alt="Jill in the storeroom">

**Resident Evil Fusion Fix** adds a complete resolution list, window modes, a frame rate limit, door skipping, visual filter choices, controller icons and Logitech RGB lighting, with a settings page inside the game.

[Website](https://thirteenag.github.io/wfp#re1) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvil.FusionFix/dllmain.cpp)

</div>

---

## Fixes

<table>
<tr>
<td width="58%" valign="middle">

- **Resolution list** - The game offers up to 127 distinct resolutions from its active display adapter. For longer lists, the fix keeps the current game size and the adapter's desktop size when they are supported, along with the ends of the supported range, then samples the remaining modes across the range.
- **Noise filter at high resolutions** - The film grain, scanlines and rolling bar of the noise filter are drawn in screen pixels, so they shrank at 1440p and above. They are scaled by whole multiples of the screen height over 1080; 1080p and below look as before.

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re1/resolutions.webp" width="360" alt="The video settings with 3840x2160">

3840x2160 in the video settings

</td>
</tr>
</table>

---

## New Options

The game has a new page: **Options > Plugins > Resident Evil HD Fusion Fix**, in the title and the pause menu. **F1** shows the whole help text.

- **Skip intro** - Go straight to the title without the logos. The save notice that only needs OK closes by itself. The opening movie stays.
- **Skip press any key** - Continue through the first title prompt automatically. Save and load confirmations keep their normal behavior.
- **Frame rate limit** - Set **FRAME RATE** to **VARIABLE** in the game's Video settings, then choose the limit in Plugins. 60 FPS by default; Monitor follows the display refresh rate and 0 is unlimited. The game's own 30 and 60 modes keep their timing. Rates above 60 can affect gameplay.
- **Movie framing** - Original shows movies inside the picture frame chosen by the game's Display option (Wide or Original). Fill uses the whole screen, so with Display set to Original a widescreen movie is no longer boxed in a 4:3 frame. Both keep the whole picture at its own shape, with black bars where needed. Changes apply during playback.
- **Pause when unfocused** - Pause the game while another window has focus, or keep it running in the background.
- **Mouse cursor** - Hide the mouse pointer after an idle interval while the game is focused. Moving the mouse shows it again at the same place. 0 keeps the pointer visible; Always hides it while the game is focused.
- **Door animations** - Skip door, stairs and lift transitions.
- **Window mode** - Fullscreen, Windowed with the exact size chosen in the game, or Borderless at the monitor resolution. Changes apply while playing, and Alt+Enter switches between fullscreen and the last window mode. The window stays sharp at high display scaling.
- **Confine cursor** - Keep the pointer inside the focused game window. Turning it off or changing focus releases it.
- **Classic key links** - Keyboard keys linked as in the original game: the fire and check keys work as one key (fire while aiming, check otherwise) and both confirm in menus, and the run key cancels in menus. Set the keys in the game's keyboard options, for example Space for fire and V for run. A key that is also the run or quick turn key isn't linked during play, so running never checks. Off by default; applies immediately.
- **Controller button icons** - Xbox, PlayStation or Nintendo button pictures. Auto uses Xbox. Keyboard names stay unchanged.
- **Menu language** - The language of the fix's menu. Automatic follows the display language chosen in the game's Language options.
- **Update notice** - Optionally check for a newer fix and show a notice in Plugins. Off by default; no request is made while it is off.
- **Color correction**, **Noise filter**, **Fog** - Optionally disable each of these effects. Fog is disabled in supported rendering passes; some fog effects may remain.
- **RGB lighting** - Support [Logitech G LIGHTSYNC RGB Lighting](https://www.logitechg.com/innovation/lightsync-rgb.html).

Logo and title prompt skipping, door skipping, the visual filters and RGB lighting need a restart; everything else applies while playing.

### Presets

- **Vanilla** - shows the logos and the title prompt, keeps door animations, plays movies in the frame of the game, never hides the cursor, turns RGB lighting off and keeps the 120 FPS limit of the game in VARIABLE mode
- **Recommended** (default) - skips the logos and the first title prompt, hides an idle cursor, lets movies fill the screen and limits the frame rate to 60 FPS
- **Enhanced** - Recommended plus door skipping

The visual filters are left on in every preset, and the window mode is always your own choice.

---

## Options compared

<div align="center">

| Fog on | Fog disabled |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re1/fog-on.webp" alt="Fog on"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re1/fog-off.webp" alt="Fog disabled"> |

</div>

<div align="center">

| Controller button icons: Xbox | Controller button icons: PlayStation |
|:---:|:---:|
| <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re1/icons-xbox.webp" alt="Controller button icons: Xbox"> | <img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/re1/icons-playstation.webp" alt="Controller button icons: PlayStation"> |

</div>

---

## Known limits

- The game draws its pre-rendered backgrounds, characters, HUD, item and map screens and cutscenes inside its own 16:9 (Wide) or 4:3 (Original) frame and adds black bars on other screens, so nothing is stretched or cut off at any aspect ratio. There is no need for a HUD Aspect Ratio Constraint, cutscene borders or a field of view setting.
- The game reads controllers itself, with its own button layout and vibration settings. The icon selection changes button glyphs; other controller artwork keeps the game's original graphics.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/ResidentEvil.FusionFix.cfg`.
4. Open the game's **Options > Plugins > Resident Evil HD Fusion Fix** page, or configure the fix in FusionFixHub. Restart when the menu shows a restart notice.

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

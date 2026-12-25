<div align="center">

**Sleeping Dogs Fusion Fix** puts the HUD at the sides of wide screens, keeps the whole height of the picture there, stops fast mouse turns from getting lost, makes the controller sticks react earlier, and adds a frame rate limit, borderless and centred windows, a field of view setting and a Plugins page in the game's own options.

For Sleeping Dogs: Definitive Edition.

[Website](https://thirteenag.github.io/wfp#sleepingdogs) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SleepingDogs.FusionFix/dllmain.cpp)

</div>

---

## Widescreen

Screens wider than 16:9 show more at the sides and the same height as 16:9; the game cut off the top and the bottom. The minimap, health, weapons, money, phone and objective text move to the sides of the screen, and objective markers use the whole screen. Menus keep their 16:9 layout.

## Mouse

- Fast turns turn as far as the hand moved. The game dropped everything above a small amount per frame.
- Mice with high polling rates, up to 8000 Hz, no longer slow the game down or keep the camera turning after the mouse has stopped.
- The camera no longer jumps when the cursor leaves the window.
- With the game's Raw Mouse option off, the camera follows the cursor again; it lost part of slow movements and turned the wrong way or not at all in fast ones.

## Controller

The sticks react earlier. The game ignored more than a third of their way; full tilt is as fast as before.

## Window

The picture has the size of the window in real pixels on screens with a higher DPI, and a window as large as the screen is no longer squeezed to fit above the taskbar.

The resolution list in the display options has every refresh rate of the monitor. The game only offered the highest one for each resolution.

## Options

They are in the game's menu under **Options → Plugins**.

- **Field of View** — Multiplies the field of view on foot and in vehicles. Aiming and cutscenes keep theirs.
- **HUD Aspect Ratio** — Auto uses the whole screen; a ratio keeps the HUD in a centred area of that shape.
- **Cutscene Borders** — Cutscenes stay 16:9 on wider screens, or fill the whole screen.
- **Window Mode** — Borderless or Windowed while the game's Fullscreen option is off.
- **Anisotropic Filtering** — 16x by default: roads, pavements and walls stay sharp at flat angles. Game follows the overall graphics quality. Needs a restart.
- **Frame Rate Limit** — Unlimited by default; a number, or the refresh rate of the monitor.
- **Skip Intro** — On by default: no logo video and no notice about automatic saving at start-up. Needs a restart.
- **Skip Title Prompt** — On by default: the title goes on to the main menu. Needs a restart.
- **Mouse Sensitivity** — Multiplies the game's own setting.
- **Confine Cursor** — Keeps the cursor inside the window while the game is in front.
- **Check for Updates** — Off by default. Shows a line on the Plugins page when a newer version is out.

---

## Settings and hub

The fix creates `plugins/SleepingDogs.FusionFix.cfg` on first start; FusionFixHub and fusionfix.io change its settings. Texts are available in English, French, German, Italian and Spanish.

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside `sdhdship.exe`, preserving the folders in the archive.
3. Launch the game as usual.

# Silent Hill: Shattered Memories Fusion Fix (PCSX2F)

[Source](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/SilentHillShatteredMemories.PCSX2F.FusionFix/main.cpp)

Widens the 3D view without stretching, keeps text, menus, the phone and movies in proportion and skips the startup screens.

## Features

- **Camera and FOV** - turns on the game's own 16:9 mode on wide screens and extends it: wider screens keep the vertical view and show more at the sides. FOV factor scales the 3D view from 0.5 to 2.0.
- **Text, menus and phone** - prompts, menus, the phone, the map and printed pages keep their original proportions in the middle of the screen. Fades, tape noise and other full-screen effects reach the real edges. HUD scale makes text, prompts and menus smaller (0.5 to 1.0).
- **Lens flare** - keeps its shape and stays at its light on every screen.
- **Cutscene borders** - Letterbox keeps the original bars above and below, Pillarbox keeps the original 16:9 picture with bars at the sides, Both combines them, Off fills the screen. The bars can slide as in the original or appear at once.
- **Movies** - shown whole and in proportion.
- **Skip intro** - goes straight to the title screen, past the notices and logo videos.
- **Shorter pauses between areas** - new areas are unpacked and copied faster, so opening a door holds the game up for a much shorter time.
- **Unthrottled loading** - the emulator runs without its speed limit while the game loads.
- **Controller icons** - prompts, menus and the keys of Harry's phone can show Xbox, PlayStation or Nintendo buttons.

## Installation

1. Download the fix archive from this release.
2. Use [PCSX2 Fork With Plugins](https://github.com/ASI-Factory/PCSX2-Fork-With-Plugins/releases/tag/latest).
3. Extract the plugin archive into the emulator folder, preserving its `PLUGINS` directory.
4. Set the emulator's aspect ratio or window size, then launch the game.

## Useful information

- Compatible version: **SLUS-21899** (crc: **61A7E622**).
- The game aims for 60 frames per second and drops to 30 in busy places, as on the console. For a steady 60, set the **EE Cycle Rate** of the emulator to 130% for this game.

## Settings

The settings are stored in `PLUGINS/SilentHillShatteredMemories.PCSX2F.FusionFix.cfg`, which the fix creates on the first start. Change them in FusionFixHub, on fusionfix.io or in the file. Display settings are read during play within about a second and after loading a save state. Skip intro and Controller icons apply the next time the emulated game starts.

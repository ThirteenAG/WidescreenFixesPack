# Mercenaries 2: World in Flames

Install `plugins/Mercenaries2.FusionFix.asi` into the game's `plugins` folder. The fix creates its settings file there on the first start. Put the optional `Mercenaries2.FusionRainDroplets.asi` there too. Keep the ASI loader beside `Mercenaries2.exe`.

Set `WindowMode = 1` for a resizable window or `2` for borderless. Restart the game after changing the setting. Alt+Enter switches between these two modes while playing. The window starts at the size specified by `ScrW` and `ScrH` in `Mercs2.ini`.

The resolution list includes ultrawide modes. Menus and the PDA stay centered. `HudAspectRatioConstraint = Auto` keeps the radar and prompts near the edges. On wider screens the HUD keeps the same edge margins as at 16:9 for a given screen height. Set the constraint to `16:9` to keep the HUD inside a centered 16:9 area. Raise `FOVFactor` above 1.0 to widen the view during play.

`SkipIntro` skips the EA and Pandemic logos. The story introduction still plays. Set `FMVWidescreenMode = 1` to fit the complete movie to the screen or `0` to fit it within a centered 4:3 area. Both modes preserve the aspect ratio.

`FPSLimit` sets the frame rate cap. Use `0` for unlimited or `-1` for the monitor refresh rate. The default is 60.

## Controls

Enable `RawInputMouse` and restart to use relative mouse movement for the camera. The fix reads queued mouse reports in batches for high polling rates. `ConfineCursor` controls whether the cursor stays inside the active game window during play.

Set `Accelerate`, `Brake`, `SteerLeft` and `SteerRight` independently of the on-foot controls. Use a single letter, a digit, `Up`, `Down`, `Left` or `Right`. Use `Default` to follow the game's keyboard binding.

Controller prompts use the game’s Xbox button icons. With `ModernControlScheme` enabled, controller triggers accelerate and brake in vehicles. Use the bumpers for weapons. Adjust `LeftStickDeadzone` and `RightStickDeadzone` separately to compensate for stick drift. `GamepadCameraSpeed` scales the right stick. Set `Vibration = 0` to disable rumble.

## Graphics

`SMAA` smooths edges before the game draws the HUD. Turn off the game's own anti-aliasing when using SMAA. `AnisotropicFiltering` requests up to 16× filtering for mipmapped textures, subject to device support. Restart after changing the filtering setting.

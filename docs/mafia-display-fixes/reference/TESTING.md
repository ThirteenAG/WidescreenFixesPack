# Windows acceptance matrix

Back up Setup.exe, scripts/Mafia.SetupDisplay.asi, scripts/Mafia.FusionFix.ini and settings.bin. Install with matching two-file release. Confirm the installer disables only the old BorderlessWindowed option. Confirm Setup displays all three checkboxes without overlap. Test every combination below, save, reopen, launch Game.exe directly and verify the corresponding mode.

| Fullscreen | Borderless Fullscreen | Borderless Windowed | Mode byte |
|---|---|---|---:|
| Off | Off | Off | 0 |
| On | Off | Disabled/off | 1 |
| On | On | Disabled/off | 2 |
| Off | Off | On | 4 |

Use a smaller-than-desktop resolution in mode 4: a centered frameless window of selected size must appear; refresh follows desktop. Mode 2 retains previous behavior. Verify changing Fullscreen clears/disables Borderless Windowed; clearing Fullscreen clears Borderless Fullscreen and enables Borderless Windowed. Test Autodetect and cancel as well. Test 280 Hz exclusive fullscreen, 60 Hz/default, intro movies, loading screens, normal gameplay and focus recovery. Test lower resolutions and other aspect ratios when available. Repeat launches; no standalone FMV fix has been implemented. Actual desktop mode switching and multi-monitor selection are not newly implemented.

PowerShell readback (from game directory):

```powershell
$l=Get-Content '.\savegame\settings.bin' | Where-Object {$_ -match '^LS3D_setup='}
[byte[]]$b=$l.Split('=')[1].Split(',') | ForEach-Object {[Convert]::ToByte($_,16)}
"Mode: $($b[0x15])"
"Refresh: $([BitConverter]::ToUInt32($b,14))"
```

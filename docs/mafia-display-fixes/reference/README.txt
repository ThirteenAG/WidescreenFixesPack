Mafia SetupDisplay — four display modes (test revision)
======================================================
Extract the two release files into the Mafia game directory, replacing the
old SetupDisplay ASI. Close the game and Setup, run Install.Setup.bat once.
The BAT reconstructs the new Setup.exe from verified stock or the prior
validated SetupDisplay executable, backs up the replaced executable, and
sets only [MAIN] BorderlessWindowed = 0 in scripts/Mafia.FusionFix.ini.
Keep the rest of FusionFix and its configuration. Do not retain duplicate
SetupDisplay plugins. No external launcher is required after installation.

Saved mode byte at LS3D_setup+0x15:
0 framed window, 1 exclusive fullscreen, 2 borderless fullscreen,
4 borderless windowed. Bit zero remains the exclusive flag; both 2 and 4
route to native windowed Direct3D. Mode 4 is enabled only with Fullscreen
unchecked. Mode 2 preserves fullscreen controls and auto-checks Fullscreen.
Mode 4 mirrors the supplied FusionFix binary's zero frame metrics, window
style mask and post-creation centering, with monitor-origin and error guards.
Both borderless modes use desktop signal refresh; mode 4 retains native
windowed display controls and selected window dimensions. Mode 2 behavior
is unchanged from the previous test build (not a new display-mode switcher).
No independent FMV patch exists. HRR and loading-screen hooks are unchanged.
Compatibility is scoped to verified Steam executable signatures, not all builds.

Rollback: save mode 0 or 1 first (or restore a pre-update settings.bin backup),
close Setup/Game, restore previous Setup.exe and previous ASI together, and
restore the backed-up INI if desired. Prior stock backup is not overwritten.
Back up the previous ASI yourself before extracting the new ZIP.

Build from source: Python 3, GNU as/objcopy, Clang and LLD.
python source/patch_setup.py /path/to/stock/setup.exe Setup.exe
python source/build_bridge.py
python source/build_package.py /path/to/stock/setup.exe /path/to/previous/DeviceIndependent.SourceTest.zip /path/to/output
cc -O2 -Wall -Wextra -Werror tests/test_loading_geometry.c -lm -o test_geometry
./test_geometry
python tests/verify_native.py stock/setup.exe stock/Game.exe stock/LS3DF.dll Setup.exe
No Windows execution in build environment; use TESTING.md for regression tests.

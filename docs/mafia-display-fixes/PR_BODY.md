# Suggested PR title

Fix high refresh-rate truncation, widescreen loading screens and native Setup display modes in Mafia

## Summary

Mafia has two independent 8-bit refresh-rate conversions that prevent valid display modes above 255 Hz from working correctly. On a 2560×1440, 280 Hz display, the original setup could enumerate 280 Hz but saved 24 Hz, and the engine could still request 24 Hz even after the setup value was corrected. Loading screens also retained a centered 4:3 layout on widescreen displays. Exclusive fullscreen intro movies sometimes played audio without a visible picture.

This contribution contains the tested reference implementation and a technical investigation describing the native code paths, the fixes and the suggested integration into current FusionFix. It also exposes four presentation modes through the original Setup dialog rather than requiring users to edit an INI or run an external launcher.

## Changes proposed

- Preserve the complete refresh rate when Setup saves a selected display mode and when LS3DF constructs exclusive fullscreen presentation parameters. Keep Default (0 Hz), supported native modes and windowed behavior unchanged.
- Stretch the complete centered loading-screen layout horizontally using the live renderer dimensions; leave vertical geometry, already-correct layouts and unrelated menus alone.
- Expose Windowed, Exclusive Fullscreen, Borderless Fullscreen and Borderless Windowed via native Setup checkboxes. Keep fullscreen-specific controls available for Borderless Fullscreen and make Borderless Windowed available only when Fullscreen is unchecked. Save the choice and restore it on reopening.
- Use module-relative patch locations, relocated operands and expected-byte checks; reject incompatible binaries instead of applying an unverified patch.
- Integrate with FusionFix's existing window and settings code rather than installing competing hooks. Do not distribute proprietary game executables.

## Validation

On the tested Steam installation, the user confirmed native 2560×1440 at 280 Hz via the monitor OSD, stable gameplay, focus recovery, visible intro movies, full-width loading screens, persisted Setup settings and the additional Borderless Windowed mode. Direct Game.exe launches work without the temporary debug launchers. The supplied Game.exe is Large Address Aware. The contributor also reports compatibility with native-address and LAA configurations; the attached reproducible static checks confirm the same code signatures with the LAA flag both clear and set, and unsigned 32-bit operand encoding at hypothetical high addresses. A separate non-LAA runtime trace is not included.

The geometry tests and native signature checks pass. Other game builds, monitors, GPUs, Windows revisions and the latest upstream build require regression testing. The intermittent black FMV symptom was not reproduced in the corrected tested launches, but there is no independent FMV patch and causality is not established.

## Integration / review

The reference build targets the previously tested Steam binaries and older FusionFix configuration format. Current upstream already owns window mode through `Window.ixx` and `MAIN.WindowMode` and uses a different native settings backend in `Misc.ixx`. Please see `INVESTIGATION.md` for evidence, precise addresses, integration points, migration requirements and compatibility limits. The attached source is a working reference, not a conflict-free diff against current master. The desired final outcome is one upstream `Mafia.FusionFix.asi` plus a source-built local Setup patch mechanism, without the separate companion ASI or duplicate borderless controllers.

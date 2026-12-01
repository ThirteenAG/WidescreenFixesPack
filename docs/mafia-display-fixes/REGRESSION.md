# Regression and release acceptance

This distinguishes tester observations from static verification and tests that still need to run against upstream. The standalone reference source is not an upstream build.

| Test | Evidence / status |
|---|---|
| Setup enumerates, selects, saves and reopens 280 Hz | Confirmed by tester; 63-byte record decoded with DWORD 280 |
| Native 2560×1440 exclusive fullscreen, 280 Hz | Confirmed in presentation memory and monitor OSD |
| Stable gameplay / focus recovery at 280 Hz | Confirmed by tester; actual Reset invocation not independently traced |
| Intro logos and cinematic visible | Confirmed on corrected launches; intermittent FMV causality not proven |
| Wide loading screen visually corrected | Confirmed on tested display |
| Borderless Fullscreen persistence and gameplay | Confirmed by tester |
| Borderless Windowed checkbox and behavior | Confirmed by tester for four-mode build; full transition matrix not individually logged |
| Native-address and Large Address Aware builds | Contributor reports both; static code checks pass with LAA bit clear/set; supplied binary has LAA set |
| Geometry math at 4:3/16:9/ultrawide/32:9, invalid inputs, repeated transforms | Reproduced static/unit tests; not all physical displays tested |
| Modern upstream integration | Not built or run yet |

## Windows acceptance tests for the upstream port

- [ ] Clean installation from verified stock Setup; install/upgrade twice; verify backup, checksum and rollback; reject unknown executables without changing them.
- [ ] Confirm 32-bit Setup UI, DPI scaling, keyboard tab order, Cancel, Autodetect, localization and each of the four checkbox combinations. Save & Exit and reopen before launching. Switch through all four modes, including mode 2 → mode 4 and back; ensure saved values and controls agree.
- [ ] Test Default, 60, 144, 240, 280 and other supported modes above 255 Hz (e.g. 360/480), when hardware supports them. Confirm dropdown value, stored value, engine presentation and actual signal; no hardcoded refresh rates.
- [ ] Launch direct Game.exe, no debugger or temporary launcher; confirm exclusive vs windowed presentation, standard framed window, centered frameless smaller window and monitor-filling borderless mode. Verify render vs desktop resolution and desktop refresh semantics; no unexpected desktop mode change.
- [ ] Test multiple monitors, mixed DPI, negative monitor origins, fullscreen optimizations, focus loss, Alt+Tab, Alt+Enter, device loss/reset, resize and normal exit. Verify stable output and saved settings are not silently changed.
- [ ] Repeat cold launches at each supported mode/rate; verify all intros display video and audio, retain MSAA and existing FMV options. Record repeat count and failures; investigate separately if the intermittent symptom returns.
- [ ] Test loading screens across missions, free ride, restarts, load/save, localized text, 4:3, 16:10, 16:9, ultrawide and 32:9. Check progress, logos, text, alignment, no cumulative scaling and unrelated menus unchanged.
- [ ] Independently run native and LAA/4GB-flag versions on Windows; exercise high-address allocations where practical. Check original and relocated bases, verify the signatures and ensure no flag is altered by the display patch.
- [ ] Verify different supported game builds (1.0, 1.1, 1.2 and renamed LS3DF variants) or explicitly disable incompatible corrections. Test with existing upstream window controller, settings migration, other supported mods and D3D8-to-D3D9 backend.
- [ ] Build through upstream CI/project, review hook ownership and cleanup, run the tests on representative Windows/driver versions, and document supported executable signatures.

A passing reference test does not mean that an upstream port passes. Keep the FMV outcome separate from the proven truncation fix. No assertion of future Windows/FusionFix compatibility should be made without regression testing.

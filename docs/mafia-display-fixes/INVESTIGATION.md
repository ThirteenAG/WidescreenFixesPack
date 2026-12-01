# Mafia (2002) — display and loading-screen investigation

**Maintainer handoff for ThirteenAG / WidescreenFixesPack**  
**Scope:** 32-bit Mafia Steam executables, tested companion implementation, proposed upstream integration.  
**Status:** functional Windows tests reported by the contributor; reference source reviewed and static checks reproduced. Not a merged upstream revision.

## 1. What the player experienced

The game offered 280 Hz in Setup.exe, but after saving and reopening it returned to Default. The same monitor worked at 240 Hz. Exclusive fullscreen also intermittently played the introductory audio while the video remained black. Borderless mode displayed the intros normally. Separately, widescreen loading screens showed vertical black bars even though gameplay filled the screen. The user wanted all display modes available in the game's original Setup UI, with the selected resolution and refresh rate retained rather than manually editing FusionFix's INI or using a temporary launcher.

These symptoms were traced using x32dbg, read-only memory captures, native disassembly, a saved-settings dump and temporary in-memory changes. The test target was a native 2560×1440, 280 Hz monitor, but the corrections use the selected settings and renderer dimensions, not those test values.

## 2. Refresh rates above 255 Hz (FIX-01)

### Why the original behavior failed

The Setup dialog enumerates a display mode with a full-width refresh-rate value. However, the selection handler converts the returned value to an unsigned byte before writing it to a 32-bit settings field. 280 is `0x118`, so the conversion drops the high byte and writes `0x18` (24). For frequencies above 255 Hz the low byte wraps. A saved unsupported value may then fail the native dropdown's readback match and cause Default to be selected. This is not a GPU driver or monitor enumeration failure.

A second independent narrowing happens on game startup: Game.exe reads only the low byte of its original 32-bit setting and stores it in the packed engine configuration. LS3DF then reads that byte and assigns the resulting number to the Direct3D presentation structure. Correcting Setup alone is therefore insufficient. Widening the packed field in place would risk corrupting adjacent fields or changing the native ABI.

### How the path was established

All locations below are RVAs relative to their own module; the addresses at the preferred bases are included for debugging reference only. The supplied Steam Game.exe prefers `00400000`, LS3DF.dll prefers `10000000`, and Setup.exe prefers `00400000` but relocated during debugging (e.g. `006B0000`). LS3DF was observed at `10000000`, `00E30000` and `00E10000` across launches.

| Stage | Module + RVA | Observed behavior |
|---|---|---|
| Setup selection | Setup + `1AB0` | `0F B6 D0`: `movzx edx,al`; EAX=0x118, EDX=0x18 |
| Setup store | Setup + `1AB3` | DWORD store to Setup + `502A` |
| Serialization | Setup + `1162` / `1168` | RegSetValueExA call and successful return, with 63-byte REG_BINARY payload |
| Persistent record | `LS3D_setup+0E` | Corrected bytes `18 01 00 00` saved, 280 Hz restored on reopening |
| Game setting | Game + `247EF2` | Full DWORD remained 280 after loading saved configuration |
| Game packing | Game + `1BF8F6` | `8A 0D F2 7E 64 00 88 4C 24 45`: read CL and copy one byte |
| Engine transfer | LS3DF + `6E7FF` | `rep movsd`, 56-byte configuration copy; byte at source + `29` already truncated |
| Engine consumption | LS3DF + `6F2F6` | `0F B6 0D E5 55 1C 10`: read packed byte into ECX at preferred base |
| Refresh assignment | LS3DF + `6F32F` | Store full ECX in presentation structure |
| Device creation | LS3DF + `6F6D5` / `6F6D8` | Native CreateDevice call / result |
| Presentation parameters | LS3DF + `1C52C0` | Windowed at +`1C`, fullscreen rate at +`2C` |

Initial exclusive fullscreen trace:

```text
HRR ASSIGN: ECX=24
HRR CREATE: Windowed=0 RefreshRate=24
HRR RESULT: HRESULT=0
```

A successful HRESULT alone does not mean the requested physical mode is correct. The corrected runtime parameters showed Windowed=0, 2560×1440, refresh 280, MSAA 4×. The user separately confirmed the monitor OSD and normal gameplay at that physical output frequency, including Alt+Tab recovery. An actual Reset invocation was not independently traced in that final run.

### What the patch changes

Setup: replace three bytes at RVA `1AB0` (`0F B6 D0`) with `8B D0 90` (`mov edx,eax; nop`). The following native DWORD store, display-mode enumeration, comparison, and serializer remain intact.

LS3DF: replace the seven-byte `movzx ecx, byte ptr [packedRefresh]` with a six-byte `mov ecx, dword ptr [originalGameRefresh]` plus a NOP. The original source address is resolved as `gameBase + 0x247EF2` and encoded at runtime. At the observed preferred Game.exe base the resulting bytes are `8B 0D F2 7E 64 00 90`. Do not hardcode the operand or reuse it for another executable build without proving the source. Keep Game.exe's packed-byte store and the native configuration structure intact.

The replaced instruction is in the exclusive path. Windowed presentation continues to request a fullscreen refresh value of zero. Default remains zero and a selected 60, 144, 240, 280, 360 or other supported integer rate is not truncated. Only the tested hardware rates have runtime evidence; a 32-bit field does not imply the monitor can physically accept every integer.

## 3. Black intro movies (FIX-02)

The original issue was intermittent, with audio audible but no picture during exclusive fullscreen playback. Borderless playback was visible. The investigation observed Bink decoding and reconstructed a valid RGB565 frame from a 983040-byte buffer (480 rows, 2048-byte pitch, 640 visible pixels per row). Native texture/draw calls had successful returns in some captures. Some debugger-assisted fullscreen runs showed device loss/recovery, but focus switching and breakpoint pauses can themselves cause those events. They are not sufficient evidence that the video decoder or device reset path is defective.

After applying the full-width refresh-rate correction, the Gathering of Developers logo, Bink logo and intro cinematic displayed correctly in the exclusive test at 280 Hz. The user also confirmed intro playback in the consolidated test build. We did not add a separate movie-rendering patch or disable MSAA. The appropriate conclusion is that the symptom was not reproduced after the correction on the tested system; the refresh defect is a plausible contributor, not a proven universal cause. Repeat normal launches in both exclusive and borderless modes at different supported rates before closing any upstream FMV issue. Preserve the existing FMV zoom and decoder behavior unless an independent defect is demonstrated.

## 4. Widescreen loading-screen bars (FIX-03)

### What was wrong

The loading screen used a centered legacy canvas. At 2560×1440 the observed root started at X=320 and had width 1920, leaving 320-pixel bars on each side. Its children formed a composite image, background, side panel, logo, title and progress elements. Moving a single texture did not correct the complete layout. The solution was to transform the root and all relevant direct child geometry together, preserving their relative positions and overlaps.

### How the render path was traced

The loading-specific call at Game + `1E3D80` returns to `1E3D85`; the shared rendering wrapper first updates positions at `1EA853`, then loads the root at `1EA858` and calls the recursive renderer at `1EA85C` (target `1E9D60`). The test hook wraps that call, checks the loading-specific caller and restores the original fields after rendering. This avoids applying the transformation to normal menus and avoids repeated per-frame accumulation.

| Object field | Offset |
|---|---:|
| ID | `04` |
| Absolute X / Y | `14` / `18` |
| Width / height | `1C` / `20` |
| Relative X / Y | `24` / `28` |
| Parent | `2C` |
| Child array begin/end/capacity | `34` / `38` / `3C` |

The reference obtains live renderer dimensions through the renderer pointer at Game + `247EE0` and vtable methods at offsets `70` and `74`. Root ID 1, root vtable Game + `226180`, a direct canvas child with ID `63` and the expected leaf vtables are checked before changing geometry. Unexpected, nested or invalid layouts fall through to native rendering. The exact captured object addresses were heap locations and are not used in the patch.

### The transformation

For a centered narrower canvas with left coordinate `rootX`, width `rootWidth` and actual render width `renderWidth`:

```text
scaleX = renderWidth / rootWidth
newChildX = (oldChildX - rootX) * scaleX
newChildWidth = oldChildWidth * scaleX
newChildRelativeX = newChildX
newRootX = newRootRelativeX = 0
newRootWidth = renderWidth
```

The vertical coordinates and heights stay unchanged. Snapshot and restore the original horizontal fields around the render call. The reference checks dimensions, centering, child count, identity, parentage and valid geometry; it skips full-width layouts. It is an intentional horizontal stretch rather than a crop or aspect-preserving fit.

The contributor confirmed the actual widescreen loading screen looked correct after the patch. Pure geometry tests cover 4:3/full-width no-op behavior, 16:9, 3440×1440, 4K, 32:9, invalid values and repeat mapping. These are mathematical checks, not claims that every resolution has been tested on physical hardware. Different loading layouts, localization, other aspect ratios, resets and exception/reentrancy safety should be tested upstream. A scope guard or an existing frontend render hook is preferable to a raw stack-frame dependency when porting to C++.

## 5. Native display-mode control (FIX-04 + bonus)

The original Setup UI exposes a fullscreen Boolean. Previously users had to change FusionFix's `BorderlessWindowed` INI option separately. The new native checkboxes expose the choice alongside the original Fullscreen control:

| Fullscreen | Borderless Fullscreen | Borderless Windowed | Saved mode | Intended output |
|---|---|---|---:|---|
| Off | Off | Off | 0 | Framed window |
| On | Off | Disabled/off | 1 | Exclusive fullscreen |
| On | On | Disabled/off | 2 | Borderless fullscreen |
| Off | Off | On | 4 | Frameless, selected-size window |

Checking Borderless Fullscreen enables Fullscreen and retains the native fullscreen controls. Unchecking Fullscreen clears Borderless Fullscreen and enables the Borderless Windowed checkbox. Enabling Fullscreen clears and disables Borderless Windowed. Standard windowed and borderless windowed keep the native windowed control restrictions. Save & Exit persists the choice until it is explicitly changed. The reference stores the mode byte at `LS3D_setup+15` without changing the 63-byte record length. Game's live copy is at Game + `247EF9`.

Setup's dialog resource ID 101 is extended from 40 to 42 controls with IDs `410` and `411`. The reference adjusts dialog placement and adds a position-independent callback in `.bmode` (RVA `F000`). The wrapper calls the original dialog procedure, normalizes the mode to a Boolean while editing, processes only appropriate click notifications and re-encodes the selected value before Save & Exit. An earlier implementation lost the selected state after saving because ordinary dialog notifications could overwrite it. The revised wrapper fixed persistence; the user verified the saved mode `2`, refresh `280`, and reopened settings. The additional mode `4` was subsequently confirmed by the user. Test cancel and Autodetect separately upstream.

Game's original Boolean conversion near Game + `1BF8C2` uses `NEG DL; SBB EDX,EDX; AND EDX,2`; the reference changes only the first two bytes to `SHR DL,1` so the carry flag reflects bit zero. This routes modes 0, 2 and 4 to windowed rendering and mode 1 to exclusive rendering. LS3DF metric-load sites `6E8A5`, `71F13`, `72010` and window-create site `6E9E0` redirect to the companion's wrappers. Mode 4 reproduces the tested older FusionFix's zero frame metrics, window-style mask and post-creation centering, with monitor-origin and error handling. Mode 2 preserves the prior companion behavior. Mode 0 passes through normal window metrics and styles; mode 1 delegates the original metric path.

The distinction matters: a borderless window is still a windowed Direct3D device. It cannot request exclusive refresh rates through `FullScreen_RefreshRateInHz`. Both borderless modes use the current desktop signal; mode 4 retains the selected window size and mode 2 behaved as full-screen sized on the tested native-desktop resolution. The reference does **not** implement independent desktop mode switching, guarantee a monitor-filling window for every non-native resolution, or select an arbitrary monitor. Do not claim that selecting 144 Hz on a 280 Hz desktop changes the physical signal in borderless mode. The upstream implementation should define render resolution versus window/output dimensions, follow the selected monitor and handle DPI and multi-monitor origins using the existing window controller.

## 6. Native addresses, ASLR and Large Address Aware compatibility

The supplied Game.exe has PE Characteristics `0x012F`, including `IMAGE_FILE_LARGE_ADDRESS_AWARE` (`0x0020`). The contributor reports validation with native-address and LAA-patched configurations. Our independent evidence is narrower: the supplied executable is LAA; the exact signatures and PE timestamp/image-size gate also match when only the LAA bit is cleared in a private in-memory copy. No executable was written by that test. The additional test encodes operands and rel32 branches using unsigned x86 arithmetic at both low and hypothetical high-bit addresses. It is not a Windows loader test, nor proof that heap allocations above 2 GiB were exercised. An independent non-LAA runtime log and high-address allocation stress run are still desirable.

`tests/verify_laa.py` and `tests/laa-results.txt` reproduce this distinction. The runtime patch uses the loaded module bases, not the screenshot's absolute addresses, and compares relocated operand bytes where required. The LAA flag does not change the RVAs or native code for a flag-only patch. It also does not itself relocate Game.exe or guarantee that Windows allocates memory above 2 GiB. Third-party patches which alter instructions or image metadata must be checked separately. Do not modify the LAA flag as part of these display fixes.

### Reference identity

| File | SHA-256 |
|---|---|
| Original Setup.exe | `3e9baf1fb7201d3ae21fbef3f573c539b74a70754d7f2fb03f38171983929b2b` |
| Supplied Game.exe (LAA set) | `71a445c90cacc28bca6c4cde3468d65012bafab8bef9e0a9ae8f3d5299b30730` |
| LS3DF.dll | `e211c85009440d6c032f2074d79184f074a9a046574648745c2594b4cef178a6` |
| Tested four-mode Setup.exe | `4fd93080783add0775e5a95fde0746bbb4b07449d5cd58fc89c6f79f53e1cbab` |
| Tested four-mode companion ASI | `0710d14088112d89944c60f097f501bd65b1a9cc3b92a77321721029a8d5f0d8` |

Reference runtime gates: PE32/x86, Game timestamp `72454562`, image size `2DAD76`; LS3DF timestamp `3EF851B2`, image size `1F3000`; local code checks must also pass. The stock Setup generator gates the complete input hash. Unsupported versions are skipped rather than blindly patched. The guards are useful version checks, not proof that arbitrary memory layouts are safe.

## 7. What to add, change or remove in current FusionFix

Current upstream was inspected through the public repository's master source; the search result for Window.ixx identified commit `f10753bbc51b866fca36dc320ed5dd4829c56741`. The following paths and functions are real upstream integration points, not assumptions about the older installed binary. Review against the exact base commit before merging.

| Upstream path | Proposed change |
|---|---|
| [`dllmain.cpp`](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia.FusionFix/dllmain.cpp) | Register a separately guarded Setup initialization and appropriate game/engine callbacks. Existing Init patterns explicitly do not match Setup.exe. Wait for the correct module rather than assuming it is loaded at process attach. Respect existing renamed LS3DF/LSV11/LSV10 support; verify each layout before enabling new hooks. |
| [`Misc.ixx`](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia.FusionFix/Misc.ixx) | Reuse `NativeSettings::Query/Write` and its file/registry fallback for both Setup and Game. Current portable serialization uses contiguous hexadecimal text via `FixSettings().EditCfgFile`; the older tested `settings.bin` has comma-separated bytes. Preserve existing settings and implement explicit migration if needed, not a second registry hook or a hardcoded legacy path. |
| [`Window.ixx`](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia.FusionFix/Window.ixx) | Extend the existing controller and `InitWindowMode`, `CreateWindowExAHook`, `SetWindowPosHook`, `ResolveResolution` path to distinguish the two borderless modes. Keep focus handling, cursor confinement, reset/recovery, resizing, DPI awareness and transient toggles. Replace the fixed startup mode selection with a validated native preference; do not install the reference metric/window hooks alongside this controller. |
| [`WidescreenFix.ixx`](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia.FusionFix/WidescreenFix.ixx) / frontend modules | Reuse renderer/presentation size tracking and integrate a loading-only horizontal transform with existing frontend geometry. Confirm the loading call sites/vtables for each supported game version. Do not apply a generic global HUD stretch. |
| [`LS3DF.ixx`](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia.FusionFix/LS3DF.ixx) | Add the full-width refresh source/presentation patch at the verified exclusive branch, using the existing engine module discovery and guarded pattern facilities. Coordinate with window mode before device creation. |
| [`settings.json`](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/Mafia.FusionFix/settings.json), localization / settings UI | Current `MAIN.WindowMode` has values 0/1/2 and is read by multiple modules. Migrate or synchronize it with the native Setup preference; do not leave two independent authorities. Preserve legacy preferences when no explicit native choice exists. Update descriptions/localization and schema together. |
| Setup patch generator / release workflow | Generate the modified Setup locally from a verified original or implement resource/dialog injection through FusionFix. Keep the 280 Hz selection correction. Never ship a complete proprietary Setup.exe or Game.exe in a PR. Back up files, verify signatures and make reinstall/upgrade safe. |

**Important semantic conflict:** current upstream `nWindowMode == 0` is treated as exclusive, nonzero as windowed, `2` as borderless. The reference's persisted mode values 0/1/2/4 are not numerically interchangeable. Use a typed display-mode enum and an explicit conversion at the native settings boundary. Maintain one authoritative persistent selection and a separate transient runtime state for focus/Alt+Enter transitions. A versioned marker or separate field in the existing settings backend is preferable for migration because legacy Boolean 0/1 alone cannot identify whether the user already adopted the new UI. Do not blindly map native mode `4` to `std::clamp(...,0,2)` or overwrite it with an old INI preference.

For the old tested package the BAT backs up and disables `[MAIN] BorderlessWindowed`; that is a migration step specific to the older build. Current master has a `MAIN.WindowMode` choice and the native settings backend noted above. Do not delete `WindowedModeWrapper`, unrelated INI/settings fields, shared window hooks or all portable registry behavior. When upstream supports native mode selection, remove the redundant companion ASI and its installer-specific window override; keep only the upstream implementation. Avoid two hooks patching the same instruction or IAT slot. The reference package is evidence and source to port, not something to layer onto modern master unchanged.

## 8. Future Windows and FusionFix updates

These fixes are independent of a particular display's refresh rate, GPU vendor and fixed resolution: they use the original user-selected DWORD, real renderer dimensions, loaded module addresses and documented Win32 window APIs. Use existing FusionFix callbacks and pattern checks, validate the surrounding native instructions and operand sources before writing, and log skipped patches. The reference verifies every site in a patch group before changing it, obtains writable protections, flushes the instruction cache and restores protections. It is not a transaction across independent fixes or a guarantee against concurrent execution. The upstream port should perform changes at a safe initialization boundary, use module size/address checks, preserve hook chaining, and test the rollback/failure paths. The current reference does not wait for a late-loading engine or implement general multi-build pattern resolution; the port should use upstream's module callbacks.

A Windows update usually does not rewrite the game binary, so these module-relative checks are less sensitive to DLL relocation or system module addresses. However, graphics drivers, DPI behavior, D3D8 translation, window composition, fullscreen optimizations and upstream hook ordering can change. No future update can be guaranteed compatible. If expected signatures change, disable the affected patch and report why rather than attempting an unverified write. Preserve the user's display settings; do not silently change the desktop mode. Re-run the regression checklist after Windows, driver, translator or FusionFix updates. Add signatures for other executable versions only after verifying their data layout and control flow.

## 9. Review package and acceptance criteria

The `reference/` folder contains the exact standalone source from the contributor's four-mode test package, tests and original build notes (no game binaries, no compiled ASI and no embedded executable delta). `verify_laa.py` is an additional static check written for this review. To reproduce the reference, use your own matching stock binaries. From `reference/` run:

```sh
python source/patch_setup.py /path/to/stock/Setup.exe Setup.exe
python source/build_bridge.py
cc -O2 -Wall -Wextra -Werror tests/test_loading_geometry.c -lm -o test_geometry
./test_geometry
python tests/verify_native.py /path/to/stock/Setup.exe /path/to/Game.exe /path/to/LS3DF.dll Setup.exe
python tests/verify_laa.py /path/to/Game.exe
```

The older `build_package.py` additionally requires the prior verified test archive containing the intermediate patched Setup.exe for its upgrade delta; that archive is intentionally not shipped here. It is optional for source review. Prefer a local, source-driven patch generator in the upstream distribution. The current source was not rebuilt into or tested as the latest upstream FusionFix; compilation and runtime validation of that integration remain open.

See `REGRESSION.md` for the acceptance matrix and `PR_BODY.md` for a suggested PR description. The primary evidence is the original code signatures, captured runtime values and user-confirmed output. The public review bundle excludes personal filesystem paths, raw debugger logs, proprietary game images and unrelated mods.

## Visual validation captures


![Capture-01](captures/Capture-01.png)


![Capture-02](captures/Capture-02.png)


![Capture-03](captures/Capture-03.png)


![Capture-04](captures/Capture-04.png)


# Release packaging

`packages.json` is the packaging contract. Source paths are relative to the
repository and destinations are relative to the ZIP root. `packages.schema.json`
provides editor completion. The PowerShell packager rejects unknown fields,
duplicate destinations, escaping paths, missing/empty inputs, ambiguous archive
members, incorrect architectures, mismatched symbols, and tool failures. ZIP inputs
also reject generated CFG files, legacy fix INIs, automation files, and bundled
DXVK/DLSS/FSR/XeSS/VKD3D graphics DLLs. Dependency and native-game INIs remain valid.

Each package lists build producers and dependency extraction rules. Every file committed
under `data/<package>/` is packed at the same place, without a list (`.gitkeep` excluded);
`git add` a new file before packaging locally. `files` is only for a file from elsewhere.
FarCry requires both architectures; MaxPayne also requires its MSVCP60 wrapper.
Selected releases automatically build every producer their packages need. A new
solution project without a manifest entry fails rather than being omitted.
Inactive data directories without build projects are not released.

Every PC plugin `.asi` must embed its settings description (`ASISETTINGS` resource).
Packages never contain `FusionFixHub.exe`; it is distributed through fusionfix.io only.
Developer builds (`-CrashDumps on`) get an empty `CrashDumps` folder next to the game's
executable: beside the ASI loader, else above the plugin's `scripts`/`plugins` folder.

PSP and PS2 builds put the settings description and every language from their validated
sources into the module after compilation, as ELF sections that aren't loaded
(`.asisettings`, `.asisettings.<lang>`). Validation, compilation and embedding failures stop
the build before deployment or release completion.

## Local commands

Packaging and orchestration use PowerShell 5.1 or newer. No Node.js, npm, Python,
or additional PowerShell modules are needed locally. Native builds still require
Visual Studio/MSBuild. The repository's 7za.exe and EmbedPDB.exe are used on Windows.
PowerShell 7 can run the packaging code on other systems with a 7z installation;
native building, PDB embedding, and Authenticode signing still require Windows tools.

Run `premake5.bat` first.

From a Visual Studio Developer shell, `build_release.bat` builds all Release
solutions and packages them as they finish, with signing off. It forwards extra
arguments such as `-Packages GTAVCDE.FusionFix` or `-NoDownload` to the PowerShell
coordinator and preserves its exit code.

```powershell
powershell -NoProfile -File tools/packaging/Release.ps1 -Mode after-build
powershell -NoProfile -File tools/packaging/Release.ps1 -Mode as-ready
powershell -NoProfile -File tools/packaging/Release.ps1 -Packages GTAVCDE.FusionFix -Signing off
powershell -NoProfile -File tools/packaging/Release.ps1 -Existing -Packages FarCry.FusionFix -Signing off
```

`-NoDownload` uses previously downloaded dependency archives. `-Existing` packages
outputs already built successfully and does not assert their commit/configuration.
`-Existing -Available` selects only packages with all producer outputs present;
AppVeyor uses it for its partial build. Required asset files still fail if missing.
GitHub builds use explicit build plans and completion records.

`before_packaging.bat` and `data/release.bat` are compatibility launchers for
`Download.ps1` and `Release.ps1 -Existing`. Their build/texture prerequisites apply.

## Scheduling and publication

`after-build` waits for every selected build to succeed before packaging.
`as-ready` packages once all producers of an individual package finish successfully,
including up-to-date builds. MSBuild imports `completion.targets` only for these
coordinated builds and atomically publishes records in a unique invocation folder.
Output existence alone never signals readiness. Two PowerShell runspaces package
concurrently, without spawning a PowerShell process for each package.

Pushes and pull requests build everything on five machines: `Release.ps1 -Part 2/5` (or `WFP_PART`) builds and packs
one machine's part. `Select-PackagePart` gives the last part every package with a 64-bit or console plugin and shares
the 32-bit ones by the number of their source files, so a new game needs no assignment. The `publish` job then
collects all packages, publishes the settings descriptions and moves the tags. It only runs after every part succeeds.

Master push nightlies use `as-ready`, require signing, and build Win64 first for
earlier artifacts. Other push/PR builds use `after-build` with signing off. Manual
public releases use `after-build` and require signing; public publishing and tag
updates remain gated on success.

GitHub's artifact API requires its JavaScript client. `upload.cjs` is a small,
GitHub-only adapter: it launches PowerShell and uploads atomically published ZIP
records, with four concurrent uploads. Its pinned npm dependency is installed only
in GitHub Actions. Local packaging does not load or invoke JavaScript.

Complete artifacts uploaded early remain available if a later build fails. The
run stays failed and public publishing does not proceed. Upload errors fail the
coordinator; started packaging and uploads settle before exit.

## Integrity and symbols

Inputs are copied into private staging folders. PDB embedding and signing affect
only staged binaries. Signing profiles are `required`, `optional` (when credentials
exist), and `off`. Both signing and Authenticode verification must succeed when
signing is enabled. Third-party binaries retain their upstream signatures.
The signer must match the configured PFX. For a private/self-signed certificate,
verification accepts only Windows' untrusted-root result, with an otherwise valid
code-signing chain whose root is included in that PFX. Invalid signatures and
digests still fail. No certificates are installed and no trust stores are changed.

`embedPdb: "if-present"` embeds when the binary has a CodeView PDB reference;
`"required"` also requires that reference. PDB GUID and age must match. Embedded
bytes are decompressed and compared before and after signing. A stale Debug PDB
beside a Release binary without a CodeView reference is ignored. Build symbol
settings are unchanged.

ZIPs are written privately, tested, extracted, and checked against every staged
file's SHA-256 before their final names appear under `data/Archives`. Uploads
consume only these completed archives. Selected old archives are removed before
work starts, so failures cannot substitute an earlier ZIP.

Dependency repositories, tags, asset patterns, nested archives, members, and
renames are defined in JSON. Downloads are checked for size, available upstream
digest, and archive integrity. Extraction must match exactly one member. No Actions
cache is used. Resolution hashes and package summaries are recorded under
`build/packaging/<id>`. The three externally supplied frontend texture directories
remain optional, following the corresponding plugin package's readiness.

## Manual UnrealScript compilation

Routine builds package the checked-in Splinter Cell `.u` files. After changing
UnrealScript sources, set `SCCOMPILE_PASSWORD` and manually run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/compile-splintercell-scripts.ps1
```

The helper uses a fresh build directory, checks compilation and all three outputs,
and updates EchelonHUD.u, EchelonIngredient.u, and UWindow.u. Review and commit
these generated files alongside the source changes. Routine CI receives no
sccompile password and does not invoke this helper.

## Verification

```powershell
powershell -NoProfile -File tools/packaging/Test.ps1
```

The tests cover manifest migration, real ZIP integrity, unchanged build outputs,
missing inputs, path/collision checks, symbols, signing failures, and the manual
compiler guard. Native and console completion flows are also exercised locally.

`TestSigning.ps1` is a Windows integration test using a disposable publisher
certificate, the real SDK signing tool and production timestamp server. It checks
signing, unchanged root trust, mismatched publishers, and modified binary rejection.

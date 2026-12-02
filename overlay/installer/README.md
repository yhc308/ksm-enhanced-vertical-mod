# Native mod installer

The installer is an independent Win32 C++17 application. No game source is modified.
`src/InstallerCore.cpp` owns target validation, protected paths, SHA256, staging,
transaction journals, recovery, legacy schema 2/3 migration and removal policies.
`src/Main.cpp` provides the localized GUI and non-interactive JSON command interface.
Both use the same `Engine::Run` implementation. Production and fault-test builds are separate.

## KSM 2.3.0 / 0.5.6-Beta6 release line

This checkout produces a separate KSM 2.3.0 installer with contract
`ksm-2.3.0-enhanced-skin-v1`. Earlier KSM branches and published setups are preserved.
For an older base: back up the whole game folder, remove its mod with the original
installer, apply the official KSM 2.3.0 update, then install this package. Do not
replace the original EXE while an old mod remains installed.

`compatibility/ksm-2.3.0-baseline.json` records the official updater and EXE provenance.
Only original EXE identity is hash-gated. Images, UI, settings and user files are
not eligibility hashes. Required BASS DLLs are checked for x64 PE exports without
loading them; BuildPackage.py checks the import list against the exact normal EXE.
The four native wipe/mask images are included unchanged. Identical existing native
files are unowned; removal restores the actual 2.3.0 first-install baseline.

Recovery journals use schema 2 and include the runtime contract and original EXE hash.
The installation ownership record stays at schema 4. Previously published 2.2
installers reject the new journal schema rather than ignoring its added fields. A foreign,
unidentified or changed-original journal is rejected before rollback or cleanup,
even when no installation state was committed. Recover old interrupted operations
with their original installer before changing KSM. Settings, records, songs, skins
and their user-owned links remain protected.

Build both normal and test installer stubs, then run:

```powershell
./installer/Build.ps1
./installer/Build.ps1 -TestEngine
python installer/tests/UpdateEngine.py
python installer/tests/InstallerRefresh.py
python installer/tests/CrossBaseJournal.py
python installer/tests/OnlineUpdates.py
python installer/BuildPackage.py --output <new-setup.exe> --build-information <final-normal-build.json>
python installer/tests/Upstream230.py --setup <new-setup.exe> --build-information <final-normal-build.json> --original23 <official-2.3-folder> --original22 <official-2.2-folder> --original21 <official-2.1-folder> --previous22-setup <published-2.2-setup.exe> --official-updater <official-2.3-updater.zip>
python installer/tests/Gui230.py --setup <new-setup.exe> --original23 <official-2.3-folder>
python scripts/VerifyMigration230.py
python installer/ValidateMigration230.py --setup <new-setup.exe> --build-information <final-normal-build.json> --game-verification <GAME_VERIFICATION.json>
python installer/PackageRelease.py --setup <new-setup.exe> --build-information <final-normal-build.json> --validation build/migration230-validation.json
```

ValidateMigration230.py binds the newly generated setup hashes, test-stub identity,
actual original transactions, cross-base recovery rejection, GUI and online checks
to the final normal game build and matching-production-source diagnostic evidence.
Previous 2.2 reports cannot satisfy this gate. Tests run in owned folders; GUI uses
a private desktop. No physical audio/input latency or GPU performance is inferred
from silent mock-audio/WARP runs. GUI notification injection is compiled only in
the test stub and requires an explicit fixture package; it is absent from production.

The output directory is `releases/ksm-2.3.0/<mod-version>/`. Publish the ZIP and
`update-info-ksm-2.3.0.json` together in the independent mod repository. A newer
release for another KSM may be announced with migration instructions, but this
setup's local install/update/remove engine remains strictly KSM 2.3.0-only.
A changed installation contract for the same KSM is also informational and does
not automatically authorize an in-place update.

The sections below retain historical implementation notes for earlier versions.

## Development build

Requirements on the build machine: Visual Studio 2022 C++ Build Tools / Windows SDK,
PowerShell and Python 3. These are not end-user dependencies.

From the project root:

```powershell
./installer/Build.ps1
./installer/Build.ps1 -TestEngine
python installer/tests/TestEngine.py
python installer/BuildPackage.py --output build/installer-0.5.4-beta4/KsmEnhancedVertical_0.5.4-beta4_Setup.exe --build-information <verified-build.json>
python installer/tests/UpdateEngine.py
python installer/tests/UpdateProduction.py --setup <assembled-setup.exe> --build-information <verified-build.json> --original <original-KSM-folder>
python installer/PackageRelease.py --setup <verified-setup.exe> --validation <validation.json> --build-information <verified-build.json>
```

Assembly and release scripts refuse to overwrite existing output files/directories.
Use a new output path for another build; intentionally select that path in the release
script. The fixed normal game build and checksum are enforced by BuildPackage.py.
Do not replace build/latest.json to point at a diagnostic executable.

## CLI

```text
KsmEnhancedVertical_0.5.4-beta4_Setup.exe --quiet --action inspect --target "C:\Games\KSM" --report "C:\Temp\inspect.json"
```

Actions: inspect / install / update / verify / remove. The optional language index is
`--language 0..4` (EN / JP / KR / SC / TC). Results use English JSON and exit codes
0 (success) or 2 (failure). Wait for the process when invoking this GUI-subsystem EXE
from scripts. Without --target, only the installer's directory is considered;
the process working directory is not used for automatic target selection.

## Data safety

Installation ownership schema 4 is stored in `.ksm-enhanced-install.json`.
Original, undo and staged bytes live below `.ksm-enhanced-backup/<transaction>/`.
The durable journal is written before target mutations; interrupted transactions
are rolled back before a subsequent operation. Invalid metadata/backups stop safely.
All score/config/song/skin paths are denied independently of installation metadata.
Edited/deleted images remain untouched during removal. Edited language/other owned
files are recovered, then originals restored. Identical pre-existing files are not owned.
Backup and recovery files are deliberately retained rather than recursively deleted.
Do not hand-edit installation state. The same EXE performs removal; no manager is installed.

## Test evidence

`tests/TestEngine.py` invokes the real native test executable with isolated synthetic
payloads. It checks state compatibility, data preservation, malformed metadata,
file locks, permissions, low-space injection, cancellation and process termination.
Hardlink rejection runs on an NTFS temporary volume because the development drive
cannot create hardlinks. `CancelEngine.cpp` requests cancellation through the real
atomic cancellation interface after the first applied operation.
`tests/RealRuntime.ps1` copies only original runtime assets and then exercises the
production package, real normal game startup/exit in both orientations, running-game
rejection and reinstall preservation. No original user runtime is installed into.

Release VERIFICATION.json lists actual evidence and remaining environment/UI limits.
Fault-injection hooks are compiled out of the production stub and checked absent.
Dependency inspection confirmed only built-in Windows DLLs. Third-party provenance
and licenses are recorded in third_party/ and installed with the payload.

## 2026-10-26 UI revision

The setup now embeds an original package/download icon in seven sizes. `progressValue`
is separate from status text; prepare/apply phases use actual file/operation counts,
remain below 100 until success, and the Win32 UI removes marquee mode before setting
a full 100-percent completion bar. Failures retain incomplete progress and use the
error state. A new target resets progress. Actual GUI install/remove/failure states
were inspected at 100/100/0 respectively. Translation templates now preserve the
user-edited Korean guide and its English/Japanese counterparts, including log paths.
Use --setup and --output-directory to build a candidate without replacing an existing
release. Only publish after ZIP verification and a hash-verified backup.

## 2026-10-26 wording revision

Missing kshootmania.exe is classified as missing_executable with the raw path detail.
The UI explains that the selected folder lacks the original EXE, separately from
rollback/error messages. All five locales explain original-game availability and
preservation of EX records and skin settings. The footer was expanded to 82 pixels;
measured word-wrapped text height is 69 pixels in each supported locale. Final Korean
wording and the full footer were visually inspected in the production GUI.

## Empty-directory cleanup revision (20261026-cleanup1)

Ownership schema 3 has optional createdDirectories. Absence uses conservative legacy
cleanup of registered mods/enhanced, mods/vertical and skin_preview parent paths;
an explicit empty array means no cleanup. Existing/common/protected directories are
preserved. New installs can remove a newly recorded empty mods root; legacy installs
keep that shared parent. New directory results are removedDirectories,
preservedDirectories (path/reason) and cleanupWarnings (path/reason/systemCode).

All directory metadata is validated before file mutation against valid source-file
parents and an independent protected-path denylist. Cleanup is post-commit. Its
candidate/source inventory is durable in the journal, so a committed removal can
resume without restoring removed files. Empty-only handle disposition is used with
ancestor/leaf handles that deny delete sharing and do not follow reparse points.
Concurrent new files prevent deletion. Folder cleanup failures do not undo a
completed file removal; the GUI and JSON report warn about the remaining paths.

Verification: 255 native assertions; real runtime install/play/remove/reinstall;
real prior-production installation removal; NTFS junction, sharing lock, hidden
files, user directories, metadata tampering, concurrent file addition/rename and
crash/restart cases. Real production GUI warning at 100 percent was inspected.
The latest local package is under releases/ksm-enhanced-vertical-0.5.1-beta1-installer-cleanup1/.
The previous release folder was restored and verified after its open ZIP blocked replacement.

## 0.5.2-beta2 compatibility revision

User images, scene UI, language files and user data are never compared against original hashes for installation eligibility. The original EXE identity remains checked. Required bass.dll and bass_fx.dll files are parsed as x64 PE DLLs and their direct exports are checked against imports extracted from the pinned normal game build, without loading either DLL. Package, backup and installed-file hashes still protect integrity and removal ownership. Missing or modified user scene UI is accepted; this is not a guarantee that an arbitrary custom resource is valid at runtime.

Inspect failures show the specific dependency/file and are saved in the GUI result JSON. Older installations must be removed before installing the new version; existing ownership schemas remain supported. The current game title includes 0.5.2-beta2. Native fault tests and production runtime evidence must be regenerated for each setup package; old evidence is not promoted as a new test run.

The managed enhanced UI now includes the original baseline title template, alongside the existing select/result/HUD overrides. This allows original scene files to be missing or customized without requiring replacement of user scene files. Both unmodified and customized/missing-resource production runtime suites are required for packaging.

## Direct updates (0.5.4-beta4)

`inspect` reports `updateAvailable` and `updateBlockedReason`. `update` is one transaction, not remove followed by install. Schema 2/3 records are read and schema 4 is written. First-install originals are copied into the new backup inventory; undo files represent the immediately previous mod. Version downgrades, same-version reinstallation and unsupported/untracked installs are refused.

Run `tests/UpdateEngine.py` for cancellation, operation-boundary faults and interrupted updates. `tests/UpdateProduction.py` checks the actual archived old installers and exact new normal runtime on a private desktop that is never switched to. Interactive visual regression uses the diagnostic build on the left secondary display. See `docs/UPDATE_0.5.4-beta4.md` for configuration compatibility.

## Installer refresh (KSM 2.2.0, 2026-11-20)

The setup and ZIP names contain only the mod version. Supported KSM is displayed inside the GUI and recorded in the package metadata. Mod version 0.5.4-beta4 and the game executable are unchanged; `installerRevisionNumber` advances independently. Missing legacy values read as zero. Same-mod/same-game builds update only to a higher installer revision.

Install/update prepares a missing `skins/` directory. It is a user directory, never a payload entry or removal candidate. Existing directories and directory reparse points are left untouched. A conflicting regular file is rejected before managed changes. The journal records creation intent and the new directory's Windows identity. Rollback removes only that identified, empty directory; unknown ownership, replaced directories, links and user additions are retained. Interrupted creation before identity recording is conservatively retained.

The GUI checks public releases at startup and on request, without authentication or uploading local data. WinHTTP uses bounded requests and an eight-second total budget, checked between blocking operations (each configured for a one-second timeout). Closing joins the cancelled worker; no background service remains. CLI install/update/remove do not contact GitHub. Queries include beta releases, exclude drafts, and require matching KSM/runtime metadata. They never install or download a ZIP automatically.

### Publishing compatible update information

PackageRelease.py creates `update-info-ksm-2.2.0.json` beside the ZIP. Attach this JSON **and the exact generated ZIP** to the same public release in `yhc308/ksm-enhanced-vertical-mod`. Do not edit the archive hash manually. This change does not publish a release.

Metadata schema 1 contains `supportedGame`, `runtimeContract`, `package` (`version`, `buildId`, `installerRevision`, `installerRevisionNumber`), `zipName` and `zipSha256`. Only matching contracts are candidates. Comparison orders mod version (including beta versus stable), timestamped game build, then numeric installer revision for an identical build. Do not reuse a revision number for different installer contents. The listing is paginated, bounded to five pages and the total timeout; incomplete listings report unavailable. Legacy releases without metadata report unknown rather than up to date.

Only this repository's validated HTTPS release pages can be opened, on a button click. Metadata download URLs must be the matching repository/tag asset. Redirects are bounded and restricted to GitHub/CDN hosts. Invalid metadata, network failures, API limits and timeouts are isolated from local file operations. Future KSM versions use their own metadata asset and contract.

### Additional tests

- `python installer/tests/InstallerRefresh.py`: protected skins directories, NTFS junctions, rollback/crash recovery and installer-only updates; also runs the baseline engine suite.
- `python installer/tests/OnlineUpdates.py`: actual WinHTTP requests to an owned loopback mock server, including version selection, invalid input, redirects, timeout and cancellation.
- `./installer/Build.ps1 -TestEngine` also builds OnlineUpdateTest.exe and PrivateGuiTest.exe. Test-only HTTP loopback support is absent from production.
- `python installer/tests/GuiRefresh.py --setup <EXE> --original22 <official-runtime>`: actual setup on a never-switched private desktop, five languages, installation/removal progress, user-data preservation and close during online checking. Captures render child controls separately to avoid private-desktop clipping.
- `python installer/tests/Upstream220.py --setup <EXE> --original22 <runtime22> --original21 <runtime21> --previous-setup <previous220EXE>`: actual official files and previous 2.2 installer migration.

Runtime game diagnostics and physical-output/performance limitations remain in the migration validation report. This installer-only change does not establish new audio or hardware performance claims.

Validated local package: `releases/ksm-2.2.0/0.5.4-beta4/KsmEnhancedVertical_0.5.4-beta4.zip`. Game build remains `20261117-025923-43ae7184` (SHA256 `460faf2aaef2ded159aee155fbc67d76399d6fce5e900b01f11b7ee068de707b`). Existing 2.1.0 files and the previous 2.2.0 installer ZIP were preserved.

## 0.5.5-Beta5 publication

This release targets KSM 2.2.0 and keeps 2.1.0 branches/releases intact. The game title and package labels use `0.5.5-Beta5`. Version comparison accepts both `beta` and `Beta`. Update metadata uses lowercase `package.version` for compatibility with the already distributed 2.2.0 installer, and optional `package.displayVersion` for the exact user-facing spelling; both must represent the same numeric version. The game code changes from the prior 2.2.0 build are limited to the title version string. Existing gameplay diagnostic evidence is retained with this scope recorded; the normal Release is rebuilt and mock-audio, setup, preservation, GUI and update checks are run for the new package.

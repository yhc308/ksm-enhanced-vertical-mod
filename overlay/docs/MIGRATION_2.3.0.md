# KSM 2.3.0 migration and native compatibility

This document describes the 2.3.0 integration and its verification boundaries. Source integration is not, by itself, evidence that every rendering, audio, or performance condition has passed. Measured results belong in the verification section below.

## Baselines and isolation

- Previous upstream: KSM 2.2.0, `63d6546808fe3afad4469f3e4d12ca85145650d8`.
- New upstream: KSM 2.3.0, `5f654dd8f087adc3acdf326ce9b2158a073a3f7d`.
- Previous mod source: `74251c100bf7f8b98d6d9285107469e065c5ef76`.
- Local integration branch: `feature/ksm-2.3.0`, in the separate `ksm-enhanced-vertical-230` worktree.
- Published source lines for 0.5.6-Beta6: full source `enhanced-vertical`; independent patch/overlay `main`. Previous 2.2.0 default tips remain under `legacy/ksm-2.2.0` and `archive/ksm-2.2.0-before-2.3.0` in both repositories.
- Existing 2.1.0 and 2.2.0 development folders, installed games, user records, and published packages are separate baselines. They are not migration test targets.

The project policy remains [UPSTREAM_UPDATE_POLICY.md](UPSTREAM_UPDATE_POLICY.md). Source integration, remote publication, and release publication are separate operations.

## Compatibility principle

**Authored upstream 2.3.0 behavior takes priority.** Native horizontal KSM 2.3.0 is the reference for chart semantics. The vertical layout preserves those semantics within its existing geometry and HUD arrangement; it does not replace authored effects with a stationary or simplified scene merely to retain the old appearance.

Independent highway and judgment-line rotation may intentionally separate the line and highway on screen. Explicit `rotation_deg_jdgline` events must work. The timing projection must not introduce an extra judgment-line rotation just to force visual alignment. Judgment clocks, user offsets, and score meaning are not adjusted to compensate for authored camera effects.

## Upstream features and mod integration

| Upstream behavior | Integration requirement and implementation |
|---|---|
| Independent highway, judgment-line, and background-layer rotations | Keep separate camera fields through parsing, camera evaluation, and drawing. Vertical arrival fitting uses its shared reference transform; actual lane and judgment-line drawing retain their independent authored transforms. |
| `highway_wipe` | Keep the native sign convention, texture partition, and masked note/beam behavior. Apply mod note thickness and beam length before intersecting the displayed span with the wipe interval. A shorter beam must not move the wipe boundary. |
| Custom camera definitions, timed events, and slam events | Use the upstream parser and `CamPatternCustom` evaluator. Preserve event duration, scale, overlapping timed events, direction flipping, and `slam_shake` semantics. Propagate the laser-inversion arrangement to judgment handling. |
| Spin count and half-spin angle | Preserve the new authored count/angle parameters. They affect the highway according to the native pattern; they do not automatically multiply the independent judgment-line oscillation or background spin. |
| Legacy zoom compatibility | Keep pre-167 zoom relaxation in the camera system, add custom pattern values in authored units, and apply the native legacy conversion at the highway geometry boundary. Avoid scaling camera values before custom patterns are added. |
| Full-screen and panel movies | Preserve panel/behind-layer/in-front-of-layer placement, loop, offset, opacity, blend mode, scale, and screen-height-based X/Y placement. Retain the native asynchronous frame reader and buffered texture updates. |
| Movie/background composition | Draw background, behind-layer movie, layer, front-of-layer movie, then master background dimming before the lane/HUD. The existing mod BG1/BG2 controls remain separate from the upstream master background brightness. |
| Native folder-search and parser changes | Retain upstream selection and parser behavior alongside the mod's Unicode/path handling and additional score metadata. The 2.3.0 selection cache uses its own versioned location, so an older cache is not silently reused. |
| IR chart identity | Preserve native 2.3.0 filtering. Direct movie/layer cosmetic parameters are excluded; highway/judgment-line effects, wipe, custom camera invocations, and `#define_cam` definitions remain relevant to identity. No blanket removal of all `#define` lines is reintroduced. |

## Intentional details

### Layer rotation and mod background effects

`rotationDegLayer` is an explicitly authored rotation. `spinDegForLayer` is the native spin/half-spin animation contribution. They are separate values.

The existing layer spin switch applies to the native spin contribution, and the layer tilt switch applies to tilt. Neither suppresses explicit `rotationDegLayer`. The mod's depth-animation switch controls its added warp; disabling that warp does not disable authored camera events.

Movie tilt/spin follows the movie's own rotation flags. An explicit background-layer rotation does not automatically rotate the movie. Full-screen movies use their authored screen-height coordinates and aspect ratio in both layouts; the mod background depth warp is not applied to video frames.

### Vertical movie layout

The vertical **Lane reference** layout maps the two endpoints of the neutral highway's far/top edge from the fixed default horizontal camera to the fixed default portrait camera. Their projected width determines one uniform scale; their midpoint determines translation. The reference uses the modern neutral highway mesh, including its visible-width UV correction. It does not use the judgment line as an alignment target, and it does not follow live chart zoom, tilt, spin, or user camera-layout changes.

For a screen point `p`, the mapping is `portraitFarCenter + scale * (p - horizontalFarCenter)`. Applying this after the chart's X/Y/scale preserves the video's aspect and its composition relative to the far edge. At 720×1280, the neutral scale is approximately `0.47568833`: an unscaled video is about `608.88` pixels high, centered at approximately `(360, 592.66)`. Both far-edge endpoints align at Y=`448`; these are geometry-derived values, not a chart-specific timing correction.

For authored movie tilt/spin, the native billboard is rotated around the original world-Z pivot first, then its projected image receives the same similarity. The camera-coordinate conversion preserves depth while applying `x'=a*x+b*z`, `y'=a*y+c*z`, `z'=z`; the constant conversion is prepared once. Merely moving a portrait rotation pivot would not preserve the native perspective and orbit. At 720×1280 the correctly mapped native movie pivot is near Y=`569.86`, rather than the portrait layer's Y=`448` pivot. Only the movie uses this conversion; lane, judgment-line, and background-layer pivots are unchanged.

**Fill screen** uses the identity layout, retaining the native screen-height-based video size and offsets. Neither mode stretches aspect ratio or changes playback time. The extra mapping applies to the full-screen video image only; panel movies and horizontal mode retain their existing layout. Authored movie rotation flags and independent chart camera effects remain separate from this fixed reference placement.

### Movie enablement and pre-start time

Panel and full-screen movies retain the native enablement conditions. Full-screen background placement also follows the native background-visibility setting. Movie availability participates in the native pre-start choice: 4.4 seconds when a movie is present, otherwise 3.4 seconds. This choice is used by the mod's progress presentation as well as the game lifecycle; it is not an input-offset correction.

### Skin masks

The new key-beam masks are functional stencil data. A valid user mask can be used, but missing, unreadable, or undersized masks fall back to a valid base mask. The Yellow missing-image diagnostic must not become mask data and change which pixels are visible. Mask resolution is cached at resource refresh rather than rescanning the filesystem every frame.

Existing skins can omit the new masks. Ordinary image selection and missing-image behavior remain separate from this functional-mask rule.

### Repeating judgment-setting charts

The mod's repeating judgment-setting mode rewinds the chart without reconstructing every game object. It therefore explicitly resets mutable camera-pattern invocation state at loop restart.

`CamPatternMain::reset()` forwards to spin, half-spin, swing, and custom patterns. It clears previous slam invocations and per-loop duplicate-invocation tracking. Chart definitions, timed event schedules, cached definition lengths, and inversion settings remain intact. This allows the same slam to trigger on the next loop without replaying a stale invocation merely because the old timestamp is reached again. Ordinary forward playback keeps the native behavior.

### Record compatibility

The migration keeps the mod's EX/APS behavior and original/additional score-file compatibility. IR identity and local score storage are different concerns: the native IR hash exclusions do not authorize rewriting existing score files or discarding the EX theoretical maximum. Actual record preservation must be verified with isolated file fixtures and installer tests.

### Preview movie timeline

The viewport replaces its graphics object when playback restarts or skin resources reload. That replacement must call `prepareMovie()` before its first update, just as ordinary gameplay does. Without preparation, a nonzero authored movie offset and effective user offset are lost in the replacement renderer. The migration restores this preparation step; it does not change the audio clock or user offset.

Diagnostic-only read access records the real stored movie start time through start, graphics reload, and preview reset. The authored regression uses `vo=-1250` and an effective global offset of `+125ms`, so the independently expected start is `1.125s`. Both full-screen and panel movies use this check. Diagnostic overrides require the isolated fixture marker and never alter a user's saved configuration.

## Verification coverage added

These are test targets and their intended evidence, not a claim that every target has already passed:

- `tests/TestMigration230Camera.cpp`: parse real KSH text, evaluate independent camera axes and custom patterns, test inversion/direction, native spin parameters, loop reset/retrigger, and raw legacy zoom before geometry conversion.
- `tests/TestMigration230Graphics.cpp`: project the movie transform at five horizontal/vertical resolutions, three video aspect ratios, and three scales; compare against independently specified screen-space placement.
- `tests/TestMigration230Highway.cpp`: native wipe partitions, scaled key-beam and note intersections, and functional skin-mask fallback/cache behavior.
- `tests/TestMigration230Records.cpp`: invoke public `IRHash::Calculate` on actual Unicode-path files; check cosmetic exclusions, gameplay/camera inclusion, BOM handling, and KSON/canonical-KSH agreement.
- `tests/TestMigration230Select.cpp`: exercise real folder search, Unicode favorites, query narrowing/broadening, and EX maximum retention through the menu API. Actual Ctrl+F/dialog input and five-language scrolling remain separate UI coverage.
- `tests/PrepareMigration230Fixtures.py`, `tests/Migration230RenderFixture.hpp`, and `tests/RunSilent230.py`: authored chart/movie fixtures for isolated rendered-scene checks, including actual `GameMain` and viewport-preview paths.
- Existing EX, APS, settings, skin, Unicode/path, audio-mock, and installation preservation tests remain required where applicable.

The unit tests do not seed final camera values to simulate a successful parser or pattern evaluation. Geometry calculations and rendered screenshots cover different layers of the implementation. A matching formula alone does not demonstrate matching final pixels.

## Installer boundary

The 0.5.6-Beta6 installer has a dedicated KSM 2.3.0 profile and `ksm-2.3.0-enhanced-skin-v1` contract. The profile identifies the official EXE; user-modifiable images, UI, languages, songs, skins, settings and records are not hash-gated. Cross-KSM installation records and interrupted journals are rejected before recovery or other file changes. Use the installer originally used for an older mod, then apply the official game update before installing this version. Release packaging requires the separate `installer/ValidateMigration230.py` gate and fresh game/installer reports. The release verification section below records runtime and preservation evidence; physical device timing and GPU performance remain separate.

## Automated source checks

`scripts/VerifyMigration230.py` checks the pinned upstream/libkson revisions, dependency patch integrity and application, game version/title, native new-image bytes, native source paths, and native test-case names. `.github/workflows/migration230.yml` runs those SDK-free checks on `enhanced-vertical` and `feature/ksm-2.3.0`. The previous 2.2.0 workflow remains separate. Passing these checks does not mean the C++ tests, renderer, installer, or audio hardware have passed.

## Silent validation and remaining limits

Validation must remain silent and must not steal focus or overlay the user's active display. Diagnostic execution uses isolated resources and the established silent-host/mock-audio procedure. A failed mock initialization must not fall back to real WASAPI/ASIO output.

- Mock audio does not measure physical WASAPI/TOPPING ASIO output latency, audible synchronization, device resets, or sound quality. The prior device-specific ASIO adjustment is retained behavior, not a newly measured universal latency value.
- WARP or off-screen rendering can validate rendering paths and image content; it cannot establish hardware-GPU frame-time or OBS-load performance parity.
- Movie decoder availability, WMV/MP4 fallback, frame readiness, looping, end-of-stream, and shutdown require actual integration results. A transform test alone does not validate decoding.
- Synthetic authored fixtures do not establish compatibility with every community chart, font, skin, or movie codec.
- No physical input-to-photon or input-to-audio latency result is implied by deterministic software tests.
- Non-Windows builds and real-device playback require their own evidence.

## Verification results

Local Windows verification on 2026-12-02:

- Ordinary Release build: `20261202-204007-311b5618`; diagnostics disabled. The normal EXE was built but was not launched against physical audio devices.
- Silent render build: `20261202-203502-84a137ef`; private desktop, WARP, discard-only ASIO. The executable retained under `build/qa/` has the same verified SHA256 as its original build output.
- Catch2: 91 cases, 92,787 assertions, zero failures/errors. Existing original tests and new migration tests ran together.
- Standalone rolling-window/timer tests: 40,013 / 16 assertions passed. Python regression tests: 24 passed. Audio-mock scenarios: 11 passed (earlier integration build; audio sources were unchanged by the subsequent preview movie fix).
- Four rendered suites passed: 14 authored cases in each layout, real gameplay and viewport captures, plus baseline brightness50 in each layout. Total: 60 PNGs, with hashes and actual camera/movie state recorded.
- Both panel and full-screen movie start times remained 1.125 seconds through ordinary start and actual preview start/reload/reset for the nonzero-offset regression.
- Master-brightness pixel comparison confirms background dimming and unchanged opaque score glyphs; see `reference/migration230-20261202/brightness-comparison.json`.
- Static source checks retain 306 upstream game source paths, all 50 native test case names, and the four new native image bytes. Style checks pass for 83 added mod C++ files.

Run `scripts/Build.ps1 -Configuration Release -Diagnostics`, `scripts/BuildUnitTests.ps1`, `scripts/RunAudioTests.ps1`, `scripts/RunHeadlessTests.cmd`, `scripts/VerifyMigration230.py`, and `tests/RunSilent230.py` with the verified official updater, discard-only mock and private host. The render runner accepts `--width`, `--height`, `--brightness`, and `--case` and records build hashes and actual runtime state.

Machine-readable evidence and the Korean sample gallery are under `reference/migration230-20261202/` (local generated artifacts, excluded from source commits). The silent tests do not establish pristine-upstream pixel parity, hardware performance, physical audio latency, or installer compatibility. No remote push or release was performed.

## Viewport movie preferences (2.3 trial)

Viewport Custom provides these controls in all five supported UI languages:

- **BGA opacity: 0–100%, in steps of 10%**. Default 100%. The factor multiplies the chart-authored full-screen opacity, or the native panel composition alpha. Zero is linked to native MOVIE OFF; a positive value is linked to native MOVIE ON. Changing a positive value preserves the decoder and gameplay clocks.
- **Portrait video: Lane aligned / Fill screen**. Visible and selectable only in portrait mode. Lane aligned is the default for missing or invalid saved values. Landscape and panel movies retain their native geometry.
- **Preview BGA checkbox** in the upper blank area above the skin preset panel, outside the preview image. Missing preferences default to checked. Explicit saved OFF is preserved. Manually checking it keeps preview display enabled until unchecked; it does not turn native MOVIE on by itself.

Interacting with BGA opacity or portrait video placement checks the preview temporarily. The checkbox container is gently highlighted for 1.5 seconds; video content does not flash. The temporary preview expires five seconds after the last relevant interaction. It is not written to the stored checkbox preference and does not create a settings change by itself. An explicit manual choice cancels the temporary timer. Modal settings/help dialogs continue to block underlying inputs.

The native MOVIE ON/OFF remains in the song-select BT-C panel. Optional `movieLayout`, `movieOpacityPercent`, and `previewMovieEnabled` fields in `skin_preset.json` preserve existing explicit preferences; absent values mean Lane aligned, 100%, and preview ON. The normal save/cancel/error-recovery policy is retained.

A changed video visibility or layout replaces preview graphics at the current chart time with the authored movie offset prepared again. Audio/chart time, background animation epoch, and progress timing are preserved. Positive-to-positive opacity changes affect only alpha. Reaching zero disables the preview MOVIE draft; raising it above zero enables the draft again without changing the confirmed native setting until Save. The preview remains a uniformly scaled full game view at fixed OMod450. The checkbox has its own upper control rectangle; setting rows share their label/value/button layout.

The ordinary internal `Preview_Piano.kson` now references `Preview_BGA.mp4` (6 seconds, 640×360, 30fps, no audio, looping). Its chart notes and piano audio remain unchanged. This geometric sample is authored by `scripts/GeneratePreviewBga.py` without external media; the checked-in video uses the project license. Python/Pillow/ffmpeg are only needed to regenerate it, never to play the game. Source export allows only this exact path and verified SHA256, not user videos. No ordinary song is changed.

`tests/TestViewportMovieSettings.cpp` covers defaults, malformed/legacy fields and persisted combinations with the native switches. `tests/MovieOptionsFixture.hpp` invokes the real viewport handlers and decoder lifecycle in an owned silent runtime. `tests/RunSilent230.py --movie-options` exercises the behavior and captures; `--movie-options-ui-only` captures all five menu languages without repeating the lifecycle suite. `tests/PublishMovieOptionsSamples.py` publishes only hash-verified, same-build outputs. These are integration checks, not physical-button E2E or hardware performance measurements.

### Viewport option verification build

The ordinary Release build is `20261202-213617-2a2e652e` (diagnostics disabled); the silent diagnostic counterpart is `20261202-213253-026bf1cc`. Catch2 passed 100 cases / 93,393 assertions with zero failures or errors, and all 24 Python source regressions passed. The geometry comparison distinguishes float camera precision (less than 0.01 pixel from the independent double oracle) from actual far-edge correspondence (less than 0.00001 pixel).

The two complete option integration runs at 720×1280 and 1280×720 passed. They exercise decoder shutdown/re-enable, native OFF priority, ordinary-play independence, save/cancel/reload, authored offsets, and chart/background/progress continuity. In this authored horizontal case, Lane aligned and Fill screen captures are byte-identical; this is a case-specific result, not universal pristine-upstream pixel parity. The full five-resolution/five-language sample matrix and machine-readable reports are published by the sample tool under `reference/movie-options-20261202/`. Audio is discarded and the private desktop is never shown. No physical GPU/audio/input claim or installer compatibility is implied.

### Local interactive test entry point

After preparing the owned 2.3 runtime, `플레이테스트.bat` starts `play-test/App/ksm-enhanced-vertical.exe` directly. It does not build, synchronize files, or touch another game installation. A missing prepared EXE is reported instead of launching another version. The local runtime uses a hash-verified normal Release, real BASS runtime libraries, fresh default settings and copies of the standard K-Shoot MANIA song collection. Scores and personal settings from older installations are not copied. Automated screen validation continues to use the separate silent mock runtime; the interactive launcher is left for the user to open.

The Preview BGA label is translated in all five locales. In landscape, the portrait layout row is absent from rendering, mouse targets and navigation, while its stored choice is retained. The following rows move up so the hidden row does not leave an empty gap. These presentation changes do not alter movie geometry or decoding behavior.


### Opt-in BGA preview controls verification

The ordinary Release is `20261202-233437-1cccf3f5` (diagnostics disabled). The final silent capture build is `20261202-234022-12b3b462`. Its later changes affect only the capture fixture: one warm-up render followed by a normal system frame lets the font atlas upload after synthetic language switches. No game/decoder update occurs between opacity comparison draws. The 389 production game source files match the normal-build snapshot.

Catch2 passed 102 cases / 93,830 assertions with zero failures/errors. Localization checks passed 4,722 checks, Python source regressions passed 24 tests, and patch/overlay verification passed 387 manifest entries plus 21 package tests. The unit link reported existing NocoUI debug-symbol PDB warnings; this does not constitute a clean debug-symbol verification. The normal Release rebuilt successfully.

Full actual-handler integration at 1280×720 and 720×1280 verifies default hidden, checkbox state/highlight, expiry at 5 seconds, renewed expiry after later input (including clamped endpoints), manual override, save/cancel, native MOVIE OFF, and preserved clock/layer/movie-offset state. The ordinary internal piano chart is tested without a synthetic chart override, including a separate fresh-process check. Strict 0/50/100% pixel comparisons use unobstructed BGA regions, not active lane effects whose additive/clipped highlights are not a linear opacity oracle; opaque score glyphs remain unchanged.

Generated evidence belongs under `reference/viewport-bga-controls-20261202/`. Test execution uses WARP and discard-only mock audio on a private desktop. It does not measure hardware performance, physical audio latency, or injected-key E2E. The normal build is synchronized to this trial's `play-test`; its configuration, songs, skins and records are checked byte-for-byte against the pre-sync snapshot. No 2.1/2.2 runtime or installer is changed.


## Native MOVIE and viewport BGA synchronization (2026-12-03)

The linked original control is BT-C **MOVIE** (`config.ini` key `backgroundmovie`), not the separate background/layer animation selector. Original background visibility and master background brightness, plus the mod background1/background2 values, remain independent.

- Original MOVIE OFF makes the effective BGA opacity 0 and remembers the last nonzero value. MOVIE ON restores that value (100% if no valid previous value exists).
- Viewport opacity 0 requests native MOVIE OFF; a positive value requests ON. Preview rendering responds immediately to this draft, while confirmed native settings change only after Save. Cancel and failed saving leave the confirmed settings intact.
- `lastMovieOpacityPercent` in the skin preset preserves the nonzero value across restart. On loading old or inconsistent files, the native ON/OFF flag is authoritative. Existing positive opacity seeds the remembered value; an ON flag with zero opacity restores the remembered value or 100%. Loading does not rewrite the files.
- The preview checkbox is a separate visibility preference. Its default is ON, and its rectangle is in the upper blank area rather than over the preview. An explicit user OFF is preserved. Temporary five-second visibility and checkbox highlighting remain available when adjusting BGA options while preview display is OFF.
- A native MOVIE-only change writes the checked native configuration and updates the effective in-memory opacity; it does not need to rewrite the skin JSON. Ordinary BT option changes do not reset BGA opacity.
- Viewport Save checks its INI write and rolls back the previous JSON bytes if that second write fails. The depth-setting keys are included in that same checked INI save. Recovery material is retained if rollback itself fails. This is not a claim of an atomic two-file commit across sudden process/power loss; native flag precedence provides deterministic load reconciliation.

The preview renderer keeps its unsaved native-MOVIE choice separately from the immutable ordinary-play options. Only an effective enabled/disabled transition rebuilds video graphics. Movie offset, background epoch, progress origin and chart/audio state remain unchanged. Native background-hide restrictions continue to apply to full-screen movies.

### Native MOVIE synchronization verification

The normal Release is `20261203-010427-c18a93f9` (diagnostics disabled), SHA256 `f66d199f357d6c53bf05eb4831178bf07b2e59bff2fd502d1a0def7363f1db36`. The final silent diagnostic build is `20261203-010644-bafe6c78`; all 389 production C++ source files remained byte-identical across the builds. The diagnostic-only fixture correction records that successive opacity inputs 50/40/30/20/10/0 must remember 10, while native OFF at 50 followed by ON restores 50. Its failed expectation and the correction rationale are retained separately.

Catch2 passed 105 cases / 93,978 assertions, with zero failures or errors. Localization passed 4,901 checks; Python source regressions passed 24 tests. The Windows persistence tests deny replacement of the real owned INI and verify exact previous JSON restoration, including the case where JSON did not previously exist. Native toggles preserve JSON bytes, restart reconciles native OFF, and later ON restores the remembered positive value.

Both full integration runs (1280x720 and 720x1280), the fresh-process ordinary piano preview, and localized UI runs at 640x480, 1920x1080 and 1080x1920 passed. The gallery contains 62 original PNGs and all five UI languages, with file hashes under `reference/viewport-bga-sync-20261203/samples/`. Actual viewport handlers verify draft versus confirmed MOVIE state, save/cancel, default ON, explicit OFF preservation, temporary preview timing, decoder transitions, and authored-offset/chart/background/progress continuity. The checkbox is outside the preview and option-row hitboxes.

The normal EXE was synchronized to this trial's `play-test` without launching it. Only the EXE changed; all 70 protected configuration/song/skin/record files matched the pre-sync SHA256 snapshot. Real interactive audio libraries remain installed. The existing 2.1/2.2 installations, installers and releases were not changed.

Screen checks used a private desktop, WARP and discard-only mock audio. They do not establish physical-input E2E, real GPU performance or hardware audio latency. Normal compilation retains existing NocoUI C4459 warnings; the unit/final diagnostic links also reported NocoUI debug-symbol PDB LNK4020 warnings. Source files for that dependency were unchanged by this work. No remote push or release was performed.


## 0.5.6-Beta6 release verification (2026-12-03)

The release uses normal Release build `20261203-013630-30775501`, with diagnostics disabled. Its SHA256 is `045bfb999be9f769f769e62e7039bae13c9f4d53bd49e1f0a0571e720062baaa`. The diagnostic counterpart is `20261203-013009-a4d50357`; all 389 production C++ sources match the retained build fingerprint. The version/title changed to 0.5.6-Beta6 without changing the previously verified MOVIE synchronization behavior.

| Verification | Result |
|---|---|
| Catch2 | 105 cases / 93,978 assertions; zero failures or errors |
| Game integration | 19 same-build runtime reports; 5,502 EX/APS/skin/options/judgment/menu checks, native 2.3 effects and movies, five-resolution/five-language viewport matrix, ordinary piano preview and Unicode/emoji path selection |
| Localization / Python source regressions | 4,901 checks / 24 tests passed |
| Native installer update engine | 400 checks passed |
| Interrupted operation contract and original-EXE boundaries | 77 checks passed |
| Installer revision refresh and user skins folder | 333 checks passed |
| Actual production setup and official game copies | 805 checks passed |
| Online update checker | 77 checks passed, including actual loopback WinHTTP and the published 2.2 checker's compatibility limits |
| Installer GUI | Five installation/removal languages, completed 100% progress bars, 15 update-notice states and bounded close during a request; independent private processes |
| Source package | 393 manifest entries and 21 package tests passed; all 1,120 restored Git entries match the full source |

Actual setup tests include clean 2.3 installation/removal/reinstallation, modified or missing image/UI acceptance, modified images and new EX record preservation, linked songs preservation, and rejection of older KSM or foreign installation records before mutation. The published 2.2 setup rejects the new schema-2 transaction journal. Removing a genuine 2.2 mod with its own setup, applying the official 2.3 updater, then installing/removing this mod restores the 2.3 baseline and preserves user data. These tests use owned copies, not existing user installations.

The installer revision is `20261203-beta6-release2` (number 2). The setup SHA256 is `2eb60a8effef3772e941bf1a5fb4bf08660f60f54cbcca8376431b8ef8e10c35`. The ZIP is `KsmEnhancedVertical_0.5.6-Beta6.zip`, 77,559,145 bytes, SHA256 `aec9776fd219fa92a3849f0484836ecf3c2cd9adf6d7352921226ad0b3de9ba9`. It contains the normal setup, three language READMEs and English build information. `update-info-ksm-2.3.0.json` is the separate public updater metadata; file hashes and detailed verification remain beside the local ZIP.

The release gate (`installer/ValidateMigration230.py`) binds the exact setup/game hashes to fresh game, installer, GUI and source reports. `installer/PackageRelease.py` checks those evidence hashes, excludes test hooks from the production stub, and verifies every ZIP member. Generated evidence is under `reference/release-0.5.6-Beta6/` and `build/`; these runtime outputs are not committed as source. The local package's `VERIFICATION.json` records the exact evidence and limitations. Incomplete private-desktop PrintWindow frames and test-fixture failures were retained rather than treated as successful captures; the GUI host uses independent processes and actual native painted-frame checks.

Game runtime tests were silent: private desktop, WARP, discard-only mock audio. Installed normal-EXE bytes were verified; runtime scenarios use the diagnostic counterpart with matching production sources. This does not establish physical audio/input latency, real GPU/OBS performance, pristine-upstream pixel equivalence, every movie codec, or non-Windows compatibility. Emoji paths load, but the current font can display an emoji as a missing-glyph box. Existing NocoUI compiler/debug-symbol warnings remain documented above.

The new installer distinguishes compatible updates from a newer mod requiring a newer KSM or installation contract. Both notices link to the release; neither relaxes local install/remove compatibility or downloads automatically. See [Update channels](MOD_INSTALLER_UPDATE_CHANNELS.md). Existing older release posts and metadata are unchanged. Publication uses the existing default branches and preserves the previous 2.2 tips and all older releases.

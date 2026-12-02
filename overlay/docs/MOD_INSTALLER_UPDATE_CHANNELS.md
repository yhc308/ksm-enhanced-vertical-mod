# Installer release notifications

The setup program checks public releases when opened and when the user selects **Check for updates**. It does not automatically download or install files, update the original game, or run as a background service. The game itself does not perform this check.

## Compatible updates and migration notices

The 0.5.6-Beta6 installer supports KSM 2.3.0 with installation contract `ksm-2.3.0-enhanced-skin-v1`. Its online checker also recognizes future KSM releases without changing this local installation boundary.

- A newer mod package for the same KSM version and installation contract is a **compatible update**.
- A newer mod package for a newer KSM version is a **migration notice**. The UI states the required KSM version and links to that release's instructions. The current setup still cannot install, update or remove that different KSM installation.
- A newer package for the same KSM version but a higher installation contract is also a **migration notice**, labelled as a change of installation method rather than a required game upgrade.
- Older KSM versions and older contracts are never suggested, even if their mod version number is higher.

`OnlineUpdate.status` is `available` for either kind of notice. `supportedGame` identifies the target game; `requiresGameMigration` is true whenever the announced package cannot be applied by this setup's current contract. Compare `supportedGame` with the embedded supported game to distinguish a game-version migration from a same-game contract change. This result controls explanatory text and the release-page link only. It does not alter any install or update engine decision.

## Metadata required for future releases

Each release publishes its usual installer ZIP and one metadata asset per supported KSM version, named `update-info-ksm-X.Y.Z.json`. No global metadata file is required. The checker requires all of:

- A strict, bounded numeric KSM version in the asset filename.
- Metadata `schemaVersion: 1`, with `supportedGame` exactly matching that filename.
- A contract of the form `ksm-X.Y.Z-enhanced-skin-vN`, matching that same game version; `N` is a positive bounded integer.
- A valid package version, build ID, installer revision, ZIP name and SHA256, and a matching ZIP asset in the release.
- A release page and metadata download URL in `yhc308/ksm-enhanced-vertical-mod`. Release text, tags and ZIP filenames alone do not establish compatibility.

Drafts are ignored and beta releases are eligible. A candidate must be newer than the embedded mod package: semantic mod version, then game-build timestamp, then installer revision for an identical game build. The checker does not order unrelated build hashes with the same timestamp. Among equally ordered newer candidates, numeric KSM version and contract number break ties. A future KSM asset containing an older or identical mod package is not announced as an update.

Older KSM channels are excluded immediately after validating the asset filename, without fetching their metadata. An obsolete channel's broken JSON or schema therefore cannot block a newer release notice.

Requests retain the existing size, redirect, timeout, cancellation and bounded-pagination limits. Recognized current or future metadata that is malformed produces an unavailable result rather than a false claim that the installer is current. Missing compatible metadata produces an unknown result. Online failure never blocks local installation.

## Existing downloaded installers

The already distributed 0.5.5-Beta5 setup recognizes only `update-info-ksm-2.2.0.json` and its 2.2.0 contract. It cannot gain the new cross-KSM notice behavior through a release-body edit or extra JSON fields. This change applies to the new installer and its future release checks. Old release descriptions, metadata and assets are not changed, and no 2.3.0 package is relabelled as 2.2.0-compatible.

## Validation

`installer/tests/OnlineUpdates.py` drives the production WinHTTP checker against an owned loopback server. Coverage includes same-channel version/build/revision ordering; future KSM and contract notices; prevention of older-game or older-mod recommendations; mixed releases and multiple metadata assets; numeric KSM/contract ordering; malformed or mismatched metadata; ZIP and URL validation; pagination; offline, timeout and cancellation behavior.

With `--legacy-binary` pointing to the retained 2.2.0 `OnlineUpdateTest.exe`, the suite also executes the actual old checker to prove that its original channel still works and newer KSM assets remain excluded. This deliberately documents the old binary's limitation rather than simulating the new behavior in it.

Build the test executable with `installer/Build.ps1 -TestEngine`, then run the Python suite. The result includes the exact checker binary SHA256. The tests do not contact public services or download or launch game payloads.

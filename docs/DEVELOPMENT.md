# Development guide

[Upstream update and version maintenance policy](../overlay/docs/UPSTREAM_UPDATE_POLICY.md)

This repository stores KSM Enhanced Vertical Mod as a patch plus overlay against **K-Shoot Mania 2.3.0**. See the [integration and verification report](../overlay/docs/MIGRATION_2.3.0.md). It does not contain a complete copy of the original game source or its history. Original copyright notices and licenses are retained.

For playing the KSM 2.3.0 mod, use the [0.5.6-Beta6 installer release](https://github.com/yhc308/ksm-enhanced-vertical-mod/releases/tag/v0.5.6-Beta6). The tools below are for development only.

## Choose the source version

The default `main` branch now targets KSM 2.3.0. The 2.2.0 line remains in `legacy/ksm-2.2.0`, with its previous default-branch checkpoint tagged `archive/ksm-2.2.0-before-2.3.0`; the 0.5.5 release remains pinned by `v0.5.5-Beta5`.

The 2.1.0 line through Mod 0.5.4-beta4 is preserved in `legacy/ksm-2.1.0`; its previous default-branch checkpoint is also tagged `archive/ksm-2.1.0-before-2.2.0`. Existing release tags remain unchanged. For the exact source packaged for **0.5.1-beta1**, use the immutable [`v0.5.1-beta1` tag](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/v0.5.1-beta1). Previous development and review checkpoints are retained as `archive/*` tags; their complete commit histories remain available.

The equivalent upstream-based source with original Git history is published in the [full-source enhanced-vertical branch](https://github.com/yhc308/ksm-enhanced-vertical/tree/enhanced-vertical).

## Reconstruct the source

Install Git and Python 3, then run these commands from this checkout:

```sh
python scripts/VerifySource.py
python scripts/PrepareSource.py
```

The preparation script verifies the supplied hashes, obtains the pinned official upstream commit `5f654dd8f087adc3acdf326ce9b2158a073a3f7d`, applies the main patch, copies the overlay, initializes original submodules and applies dependency patches. The installer uses a separate KSM 2.3.0 compatibility contract. Cross-KSM updates and removal are blocked before file changes; use the original installer to remove an older mod before applying the official game update.

The generated `upstream-worktree/` is ignored by Git. An existing destination is never overwritten.

## Repository layout

| Path | Purpose |
| --- | --- |
| `SOURCE_MANIFEST.json` | Pinned upstream revision and source integrity hashes |
| `patches/ksm-v2.patch` | Changes to existing upstream files |
| `overlay/` | Added mod source, UI resources, dependency patches and build helpers |
| `scripts/VerifySource.py` | Release source package integrity checks |
| `scripts/PrepareSource.py` | Reproducible source reconstruction |
| `upstream-worktree/` | Generated complete source tree, excluded from Git |

## Build and implementation details

Game development requires Windows x64, Visual Studio 2022 C++ build tools, OpenSiv3D 0.6.16, Python 3 and PowerShell 7. Set `SIV3D_0_6_16` before using the build script. Obtain runtime dependencies and an original KSM installation separately.

- [Game build and implementation guide](https://github.com/yhc308/ksm-enhanced-vertical-mod/blob/main/overlay/REVIEW.md)
- [Source and release overview](https://github.com/yhc308/ksm-enhanced-vertical-mod/blob/main/overlay/README_ENHANCED.md)
- [Installer architecture and build instructions](https://github.com/yhc308/ksm-enhanced-vertical-mod/blob/main/overlay/installer/README.md)
- [KSM 2.3.0 integration, validation and limitations](../overlay/docs/MIGRATION_2.3.0.md)

These documents are also available in the reconstructed tree. The native installer needs Windows C++ tools to build, but does not require Siv3D.

**End users do not need to install Python, PowerShell or .NET to use the installer.**

## Source contents and compatibility

SDKs, compiled executables and DLLs, build outputs, ordinary/TEST song collections, user settings, records, execution logs and credentials are excluded from Git. The included Preview_Piano charts and audio credit Hyung in their chart metadata.

The mod loads base images from `imgs/` and user skins from `skins/<skin name>/`. Additional EX records include the chart's theoretical maximum EX score and retain compatibility with older ten-field records. The original `.ksc` record format remains unchanged.

Source reconstruction and development work are kept separate from existing user game data. Binary releases are published in this repository; the public fork provides the upstream-based source view.

## Archived checkpoints

- [archive/refactor-upstream-style-parity](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/archive/refactor-upstream-style-parity)
- [archive/review-upstream-2.1.0](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/archive/review-upstream-2.1.0)
- [archive/review-current-features](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/archive/review-current-features)
- [archive/review-current-features-tests](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/archive/review-current-features-tests)
- [archive/release-0.5.1-beta1](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/archive/release-0.5.1-beta1)

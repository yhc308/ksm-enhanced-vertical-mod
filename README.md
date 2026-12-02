> **KSM 2.3.0 / Mod 0.5.6-Beta6.** Previous versions remain available: [KSM 2.2.0](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/legacy/ksm-2.2.0) and [KSM 2.1.0](https://github.com/yhc308/ksm-enhanced-vertical-mod/tree/legacy/ksm-2.1.0).

# KSM Enhanced Vertical Mod (Windows x64 only)

**An unofficial mod that brings vertical play to K-Shoot Mania 2.3.0.**
Features include vertical play, skin presets, viewport customization, EX scoring, HARD+APS, judgment timing settings and partial ASIO support.

[Download](https://github.com/yhc308/ksm-enhanced-vertical-mod/releases/tag/v0.5.6-Beta6) · [Source structure and build guide](docs/DEVELOPMENT.md) · [Full source](https://github.com/yhc308/ksm-enhanced-vertical/tree/enhanced-vertical) · [Report an issue](https://github.com/yhc308/ksm-enhanced-vertical-mod/issues)

▶ English : **[Open](docs/manual/README_EN.md)** **(Currently viewing)**<br>
▶ 日本語 : **[開く](docs/manual/README_JA.md)**<br>
▶ 한국어 : **[바로가기](docs/manual/README_KO.md)**

**Moving from KSM 2.2.0 or earlier?** Back up your game folder, remove the old mod with its own installer, apply the official KSM 2.3.0 update, then install this version. The new installer does not update or remove mods for another KSM version.

## Features

### ◆ Vertical play

Play with lane and HUD layouts adapted for portrait displays. Landscape play is also supported, and display settings can be adjusted in Vertical Option.
The UI assets and additional features designed for vertical play also support landscape mode.

### ◆ Judgment counters

Judgment indicators are available in both landscape and portrait modes, with layouts suited to each orientation.

### ◆ P-CRITICAL and EX scoring

Adds the P-CRITICAL judgment, along with EX scoring, result displays and additional record saving. EX records are stored separately from the original game records, and include the chart's theoretical maximum EX score.

### ◆ Viewport customization / user skins

Adjust background brightness, lane and note width, judgment indicators, skins and more while viewing an in-game preview.

Default images are loaded from `imgs/`, and user skins from `skins/<skin name>/`. Select a skin in Viewport Custom and check it in the preview.
Missing skin images can fall back to the default images in `imgs/`, so you do not need to replace every image.

### ◆ BGA display

Supports the original KSM 2.3.0 background movies. Portrait movies can use lane-aligned placement or fill the screen. Adjust BGA opacity in Viewport Custom; 0% turns the original MOVIE option off, and turning MOVIE on restores the previous positive opacity. The separate Preview BGA checkbox controls only the preview.

### ◆ HARD+APS gauge

APS switches to NORMAL when the HARD gauge fails. The gauge and percentage display transition together, with a transition effect on the APS banner.

### ◆ Judgment timing settings

Adjust judgment and display settings while playing a dedicated test chart on repeat.

## Reporting issues

Please [open an issue](https://github.com/yhc308/ksm-enhanced-vertical-mod/issues) with your Windows version, game and mod versions, and steps to reproduce the problem. Screenshots or error logs are also helpful.

- Game logs: `<game folder>/log/session-<number>-pid<PID>/events-0.log`
- Installer report: `%TEMP%/KsmEnhancedVerticalSetup-last-result.json`

## Credits and license

Developed in collaboration with Codex. All images and audio used in the project were created by hand.

Original game: [K-Shoot Mania](https://www.kshootmania.com/) / [Official source](https://github.com/kshootmania/ksm-v2)

- Special thanks: [KSM's developer](https://x.com/masaka_k)
- UI skin design and mod contributions: [chesia_game](https://x.com/chesia_game)
- Music for the preview and judgment timing settings: [Hyung](https://open.spotify.com/artist/2soZF7u1mCALXnpwCbyGvh?si=7gvRzWqdTeqV2lEYtfmo5w)

This is an unofficial mod. Original copyright notices and licenses are retained.

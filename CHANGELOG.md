# Changelog

## [1.0.0](https://github.com/legluondunet/Rayman2Fix/releases/tag/v1.0.0) — 2027-01-01

### Added

- First-install progress shows all eight steps, space requirements, filenames and file counts. If the extractor cannot read a BIN file, the console identifies the required part (#104).
- Configurable VSync (enabled by default), independent of the FPS cap.
- Configurable loading-screen pacing (1500 ms by default), with a fresh keyboard or gamepad press to skip extra pacing.
- Bounded frame-timing and loading-art diagnostics in normal logged sessions.
- The game log now includes the launcher's Windows/Wine and hardware summary for the same session.
- Support for GOG offline installers using embedded, pinned innoextract 1.9, with independent executable approval, edition-specific SHA-256 receipts and shared runtime deployment.
- SDL3 3.4.20 x86, automatic controller handover, native input integration and keyboard coexistence.
- Integrated Controls pages in startup and pause Options, with localized enchanted controller diagrams and live physical-input highlights.
- Read-only Video information in both the main and in-game Pause Options menus, included in the standard single-EXE installer.
- Six-row rounded, antialiased panel: output resolution and aspect, GPU, driver, GameFrame/Glide2, internal mode, and Rayman2Fix version-commit.
- Windows GPU detection using the actual GameFrame renderer and matched PCI/SetupAPI information; compact Radeon 760M/780M names where the revision is known.
- Host Vulkan driver information under Wine when the adapter match is verified.
- Rayman2Fix menu caption and official repository link, with early caption replacement during initial loading.

### Changed

- Existing GOG installations receive one complete file check per unchanged launch. Rewriting `ubi.ini` triggers another check. Controller polling and loading screen filtering do less repeated work (#104).
- The standard 1.0.0 launcher supports verified GOG offline installations only. Original CD installation is deferred; the experimental code remains available for local maintainer research builds.
- Native installation error dialogs, private-console handling for graphical launches, and GOG-focused diagnostics (#98).
- Automatic verified SDL3 deployment and separate zlib notice; strict archive, DLL, notice and runtime-export audits.
- GPL-3.0-only project licensing and Wine-first validation; Windows x86 automated CI remains required.
- The obsolete native resolution and brightness options are replaced in authenticated Video menus; Escape and other menus retain their native behavior.
- The legacy passive resolution diagnostic runs only in explicit research builds. Normal Video functionality is independent of logging.

### Fixed

- Silent launches (`Log=0`) no longer append optional intro logo diagnostics to a previous session's game log.
- Loading artwork: guarded RGB24 restoration from the installed original archive and direct output-size Lanczos3 filtering (default), with Original and Bicubic alternatives. Native progress overlays and unsupported-frame fallback are preserved. The first recognized Ubisoft startup image is held for the configured duration (1500 ms by default). Owner visually validated loading artwork, progress bars and startup hold on 8 December 2026 (workflow 2211); keyboard/gamepad interruption was not separately confirmed in that session. PR #74 merged; standard build 2212 passed CI.
- Repeated Jail_20 intro skips after restarting from the Pause menu, with a guarded single-bit reset and native level transition; preserve Learn_10 F248 restoration and the original no-movies flag.
- Move verbose intro research diagnostics behind the existing research-build switch without making normal director identification depend on logging.
- Late website caption replacement, obsolete Pause Video widgets and residual brightness gauge in the tested menu paths.
- Oversized generic Windows GPU descriptions shrinking all panel text.

Swimming, diving and surfacing confirmed on Xbox 360 and PlayStation under Wine (cf39c061). Both knowledge/Murfy controls reach native F1; exact screen semantics remain unverified. Targeted native Windows GOG/VSync and Wine VSync readback checks passed. No exhaustive edition/platform matrix is claimed.

See [VIDEO technical documentation](docs/standalone-video-page.md) for safeguards, historical research, and validation scope.

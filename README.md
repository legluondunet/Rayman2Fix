# Rayman2Fix

**An independent, free and open-source compatibility project for the GOG PC edition of Rayman 2: The Great Escape.**

Rayman2Fix is developed from scratch, not a fork of Ray2Fix. It combines
a verified GOG offline installer, launcher and runtime compatibility fixes in one
Windows x86 executable.

**[Download Rayman2Fix.exe 1.0.0](https://github.com/legluondunet/Rayman2Fix/releases/download/v1.0.0/Rayman2Fix.exe)** · [Release notes and source](https://github.com/legluondunet/Rayman2Fix/releases/tag/v1.0.0) · [Guide en français](docs/README.md)

Released on 1 January 2027 for Windows and Linux with Wine. You need your
own GOG offline installer for Rayman 2, including all matching BIN files.

[![Windows x86 and Linux tests](https://github.com/legluondunet/Rayman2Fix/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/legluondunet/Rayman2Fix/actions/workflows/build.yml)
[![Linux Wine compatible](https://img.shields.io/badge/Linux%20Wine-compatible-428b40?logo=linux&logoColor=white)](#installation)

## Screenshots

Screenshots from development and validation of version 1.0.0 (French game interface). Click an image to view it at full resolution.

<table>
  <tr>
    <td width="50%" align="center">
      <a href="assets/screenshots/widescreen-hud.webp">
        <img src="assets/screenshots/widescreen-hud.webp" alt="Rayman 2 gameplay in 16:9 with a centered 4:3 HUD and transparent dialogue" width="100%">
      </a>
      <br>
      <sub><b>Widescreen gameplay</b> — 16:9 world rendering and centered 4:3 HUD</sub>
    </td>
    <td width="50%" align="center">
      <a href="assets/screenshots/transparent-dialogue.webp">
        <img src="assets/screenshots/transparent-dialogue.webp" alt="Rayman 2 forest scene in widescreen with dialogue and no opaque background" width="100%">
      </a>
      <br>
      <sub><b>Dialogue presentation</b> — Original text without opaque dialogue backgrounds</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <a href="assets/screenshots/xbox-controls.webp">
        <img src="assets/screenshots/xbox-controls.webp" alt="Illustrated Xbox controller mapping in the Rayman2Fix Controls menu" width="100%">
      </a>
      <br>
      <sub><b>Xbox controls</b> — SDL3 controller mapping</sub>
    </td>
    <td width="50%" align="center">
      <a href="assets/screenshots/playstation-controls.webp">
        <img src="assets/screenshots/playstation-controls.webp" alt="Illustrated PlayStation controller mapping in the Rayman2Fix Controls menu" width="100%">
      </a>
      <br>
      <sub><b>PlayStation controls</b> — Automatic controller-specific artwork and labels</sub>
    </td>
  </tr>
</table>

## Features

### Display and graphics

- **Modern renderer and fullscreen:** bundled GameFrame Glide 2, DPI-aware
  borderless fullscreen at the desktop resolution, with Alt+Tab support.
- **Widescreen:** Hor+ field of view (including 16:9 and 16:10), centered
  4:3 HUD and menus, and an optional classic centered 4:3 mode.
- **Frame rate and synchronization:** configurable FPS cap (15–240,
  60 by default, or 0 to disable the cap) and independent VSync
  (enabled by default).
- **Loading screens:** recognizable original 24-bit artwork restored from
  the local game archives, centered 4:3 presentation, configurable filtering
  (Lanczos3 by default), preserved native progress indicators and configurable,
  skippable loading-screen pacing.
- **Dialogue and cinematics:** optional removal of dialogue backgrounds and
  cinematic bars, preserved text proportions and full-width world transitions.
  Cinematic viewport handling is scene-dependent.
- **Optional HD opening logo:** support for a compatible, user-provided local
  title-logo atlas. No replacement artwork is bundled.

### Controls and gameplay enhancements

- **Modern controller support:** SDL3, proportional analog movement, automatic
  controller selection and handover, hotplug and focus handling, with keyboard
  input preserved. No separate controller setup is required.
- **Controller vibration:** optional, enabled by default, with feedback for
  damage, deaths, impacts, helicopter movement, riding and flying shells,
  rocket barrels, the Russian seat, trampolines, breakable planks, climbing
  surfaces and other authenticated gameplay events.
- **Dynamic Murfy tutorials:** recognized instructions adapt to keyboard,
  Xbox or PlayStation controls, including prompts already visible when
  switching input devices. Supported localized text is preserved; unknown
  prompts retain the original text.
- **Skippable opening cinematics:** keyboard or gamepad skips for the second
  and third intro sequences (`jail_20` and `learn_10`).
- **Music during pause:** optional continuation of the native level music
  while the Escape pause menu is open.

### Installation, menus and compatibility

- **Single-EXE GOG installer and launcher:** automatic extraction, SHA-256
  verification and deployment of the bundled runtime dependencies; detailed
  first-install progress and actionable error messages.
- **Integrated Controls menu:** illustrated Xbox, PlayStation and generic
  mappings with live button and stick indicators, available from the main
  and pause Options menus.
- **Integrated Video menu:** read-only information about the GPU, driver,
  output and internal resolution, aspect ratio, renderer and fix version,
  replacing the obsolete native video settings in the recognized menus.
- **Windows and Linux/Wine integration:** native game window icon and Wine
  audio-latency mitigation for the validated crackling issue.
- **Simple configuration and diagnostics:** one user-maintained INI,
  non-cumulative session logs and system/hardware information for troubleshooting.

## Bugs resolved

### Original PC game engine

The following correction addresses a defect already present in the original
engine, rather than a regression introduced during development of Rayman2Fix.

| Original defect | Correction in Rayman2Fix 1.0.0 |
|---|---|
| Unsafe input-options loading: unknown or truncated input names can crash the native reader; missing terminators or truncated values can make it hang. Out-of-range keyboard indices can also be accepted. | Validate reads, names, lookups and keyboard indices before committing values. Stop on malformed entries, preserve successfully read settings and keep the original caller contract. |

See the reproduction results and validation in [issue #65](https://github.com/legluondunet/Rayman2Fix/issues/65).
The failures were reproduced in the isolated original CD engine routine;
the correction passed portable and live runtime parser tests. Installation
and execution of the guarded reader were also confirmed in the supported
GOG executable on Windows. End-to-end testing with a malformed original
options file and real nonempty custom bindings remains unverified.

### Modern-system compatibility issues addressed

These are separate from defects proven in the original PC game engine.

- Audio crackling on the tested Wine/PipeWire setup: automatic host audio
  latency mitigation ([#39](https://github.com/legluondunet/Rayman2Fix/issues/39)).
- Screen tearing on the tested native Windows setup: explicit configurable
  VSync ([#68](https://github.com/legluondunet/Rayman2Fix/issues/68)).
- Loading-art quality loss and overly brief presentation with the modern
  renderer: guarded original RGB24 recovery, direct filtering and adjustable
  pacing ([#66](https://github.com/legluondunet/Rayman2Fix/issues/66)).

Historical gameplay reports, including the Umber jump, ledge-climbing
failures, Clark's switch and the missing-CD interruption in Top of the World,
remain tracked in [#65](https://github.com/legluondunet/Rayman2Fix/issues/65)
and the [gameplay regression notes](docs/gameplay-regression.md). They are
not claimed as fixed in 1.0.0. Experimental CD support and Dreamcast content
are also outside this release's scope.

## Installation

1. Download [Rayman2Fix.exe](https://github.com/legluondunet/Rayman2Fix/releases/download/v1.0.0/Rayman2Fix.exe)
   and save it in a new, empty folder. You can verify the download against
   [SHA256SUMS.txt](https://github.com/legluondunet/Rayman2Fix/releases/download/v1.0.0/SHA256SUMS.txt).
2. Place **one original GOG offline setup EXE and all its matching BIN files**
   next to the launcher. No separate game executable, Galaxy, or system
   extractor is required. Rayman2Fix uses bundled innoextract and never
   executes the original setup.
3. Run `Rayman2Fix.exe` without arguments (under your normal Wine runner on
   Linux). The launcher installs, verifies and launches automatically.
   If necessary, it displays an installation error dialog.

Keep previous installations and saves separate. The launcher leaves the
original GOG installer files unchanged.

On first installation the console shows the selected GOG setup, the space
needed, extraction, copying and verification. It reports file counts, sizes
and sample filenames even with `Log=0`. Use `--verbose` for every reported
file. If a BIN cannot be opened, the console identifies the part requested
by the extractor.

The launcher hides its own private console before starting the game.
Existing terminals stay open. Subsequent launches verify the local receipt
and executable without repeating installation progress.

## Compatibility

Version 1.0.0 supports the **GOG offline edition only**. Support for the
original PC CD edition is deferred. Normal verified game launch requires
the approved GOG executable profile below and its local installation receipt.
Testing covered a fresh installation and repeat launch with the French GOG
package under Wine and a fresh installation, gameplay and clean exit with
the German GOG package on Windows 11. Both used GOG build 86383. Other
languages may work. The launcher checks the GOG product, archive integrity,
required files and game executable independently of the setup filename.

| Executable | Bytes | SHA-256 |
|---|---:|---|
| GOG original game executable | 1469440 | `82e56041bde6b135a29af70ec213d716ef9d3253d46fa2c893bd25a6cff7f891` |

The GOG receipt verifies local installation integrity, not retail provenance.
Unknown executable hashes fail closed in the normal verified launch path.
See [release readiness](docs/release-readiness.md) and
[GOG installation notes](docs/gog-offline-install.md).

## Controller support (SDL3)

Connect a compatible gamepad and play: SDL3 is installed automatically
and no separate configuration or Start-to-activate step is required.
One controller owns input at a time; a fresh input on a second controller
can take over when the previous one is idle. Keyboard input is preserved.

Open Options → Controls in the main or Escape pause menu to see the
fixed mapping, with Xbox, PlayStation or generic artwork and live
physical button/stick indicators. Press B / Circle or Escape to return.
The page is informational, not a remapping or calibration tool.

| Action | Xbox | PlayStation |
|---|---|---|
| Move | Left stick | Left stick |
| Jump / surface | A | Cross |
| Shoot | B | Circle |
| Camera left / right | X or LB / Y or RB | Square or L1 / Triangle or R1 |
| Camera rotation | Right stick | Right stick |
| Target / dive | LT | L2 |
| Statistics | RT | R2 |
| World knowledge* / call Murfy | D-pad up / down | D-pad up / down |
| Pause | Start | Options |

Swimming, diving and surfacing were confirmed with Xbox 360 and PlayStation
controllers under Wine on 4 December 2026 (build cf39c061). Both D-pad
knowledge/Murfy actions reach the original PC F1 route; the exact screen
content remains unverified. Physical indicators alone are not proof of a
gameplay effect. Native Windows coverage is targeted (including GOG and VSync),
not exhaustive. Automated Windows x86 CI remains required.

SDL3 3.4.20 (x86) is bundled with its separate zlib license. No new INI
setting is required. See [technical notes](docs/sdl3-gamepad-policy.md).

## Configuration

`Rayman2Fix.ini` is the only user-maintained configuration file.

```ini
[Debug]
Log=1

[Graphics]
FPSLimit=60
VSync=1
AspectRatio=Auto
LoadingImageFilter=Lanczos3

[Features]
SkipCinematics=1
RemoveDialogueBackgrounds=1
RemoveCinematicBars=1
MusicInPauseMenu=1
GamepadVibration=1
LoadingTransitionDuration=1500
```

| Setting | Behavior |
|---|---|
| FPSLimit | 15–240 FPS, or 0 to disable the producer-side cap |
| VSync | 1 (default) requests monitor-synchronized presentation; 0 requests unsynchronized presentation. Driver overrides or unavailable swap-control support may affect the result. Independent of FPSLimit. |
| AspectRatio | Auto for desktop aspect ratio; 4:3 for the classic centered image |
| SkipCinematics | Space/Enter/Escape or South (A/Cross) requests supported intro skips |
| RemoveDialogueBackgrounds | Hide native dialogue rectangles |
| RemoveCinematicBars | Expand recognized cinematic viewports, not 4:3 sidebars |
| MusicInPauseMenu | Keep native level music during ESC pause |
| GamepadVibration | 1 (default) enables gamepad vibration; 0 disables all motor feedback without affecting controller buttons or sticks. Restart the game to apply changes. |
| LoadingImageFilter | Original = previous bilinear behavior; Bicubic or Lanczos3 (default) = direct output-size interpolation of authenticated original loading art, with native progress/unknown pixels preserved via the previous linear sampling path. Unsupported frames fall back automatically. |
| LoadingTransitionDuration | Nominal loading-screen duration in milliseconds (0–10000; 0 disables extra pacing). Default 1500 targets 1.5 seconds across native progress updates; actual loading time may differ. The authenticated first Ubisoft startup image is held for this duration after its first successful presentation, once per launch. A fresh press of Cross / A, Enter, Space or Esc skips the extra pacing for the current loading screen only. |
| Log | 1 for diagnostics; 0 leaves existing logs untouched |

Set a feature to 0 to disable it. On the first successful verified game
session the one-shot default Log=1 is automatically changed to Log=0;
manual re-enabling persists. The runtime log is reset only for a new
actual logged game launch. There is no manual Resolution option; the
internal Glide resolution is 1024×768, independently of desktop output.

## Installed layout

```text
Rayman2Fix.exe
Rayman2Fix.ini
Rayman2Fix_installer.log
Rayman2Fix.log
game/
    rayman2.exe
    rayman2.exe.manifest
    fix.dll
    glide2x.dll
    SDL3.dll
    ubi.ini
    data/
    dll/
mods/
    textures/
        logo.rgba (optional local asset)
docs/
    README.md
    LICENSE
    GameFrame-LICENSE-APACHE.txt
    SDL3-LICENSE.txt
    innoextract-notices.txt
    build-info.txt
state/
    .rayman2fix-gog-files.tsv
```

Logs are created when enabled. Optional user textures are not distributed
or modified by the installer. An optional local HD
title-logo atlas can be prepared with
[tools/prepare_intro_logo_hd.py](tools/prepare_intro_logo_hd.py);
the [historical technical README](https://github.com/legluondunet/Rayman2Fix/blob/ea077278a7a974396dcf1fdc7297415b9ce702ad/README.md#optional-real-hd-rayman-2-opening-logo-experimental-issue-16)
documents the format, source and browser-download fallback.

## Command line

| Command | Purpose |
|---|---|
| No arguments | Install / verify / launch |
| --install-only | Install / verify / update without launching |
| --verify | Verify installed GOG assets against the local receipt |
| --launch-no-verify | Troubleshooting only; bypass checks and provisioning |
| --version | Show version |
| --help | Show help |
| --verbose | Keep the console visible and enable verbose diagnostics |

For unattended automatic runs, set the environment variable
`RAYMAN2FIX_NO_DIALOG=1` to suppress modal dialogs.

For gameplay issues, set `[Debug] Log=1` and attach `Rayman2Fix.log` with
the level and steps to reproduce. Its header identifies native Windows or
Wine and includes the host, CPU, memory, displays and graphics drivers
reported at startup. For installation, launch or exit problems, also attach
`Rayman2Fix_installer.log` if available.
Do not upload commercial game binaries or images.

## Development and license

The project uses C++17 and CMake. The game runtime targets Windows x86. See the
[pinned dependency build workflow](.github/workflows/build.yml) for the
complete build, audit and tests. Standard CI artifacts expire after seven days.
The [stable release](https://github.com/legluondunet/Rayman2Fix/releases/tag/v1.0.0) includes the launcher, checksums, licenses
and a [source archive](https://github.com/legluondunet/Rayman2Fix/releases/download/v1.0.0/Rayman2Fix-1.0.0-source.zip).

See [CHANGELOG](CHANGELOG.md), [roadmap](docs/roadmap.md), [user guide](docs/README.md),
[architecture](docs/architecture.md), [testing](docs/testing.md),
[controller policy](docs/sdl3-gamepad-policy.md) and
[Video technical notes](docs/standalone-video-page.md).

The extensive earlier research and installation evidence remain accessible
in the [previous README at an immutable commit](https://github.com/legluondunet/Rayman2Fix/blob/ea077278a7a974396dcf1fdc7297415b9ce702ad/README.md).
It is historical documentation, not the current support policy. For local
maintainer CD research only, CMake option `RAYMAN2FIX_EXPERIMENTAL_CD_INSTALL=ON`
explicitly enables the historical installation code; it is OFF in the standard
build. The read-only `--inspect` diagnostic does not install or launch from media.

Rayman2Fix is licensed under **GNU GPL version 3 only**
([GPL-3.0-only](LICENSE)). GameFrame retains its separate Apache 2.0
license and SDL3 its zlib license. The bundled innoextract 1.9 and its
upstream dependency notices are documented in `docs/innoextract-notices.txt`.
The launcher deploys the separate notices alongside the project license.

Corresponding source and build inputs: the tagged project source and its
build workflow (including local GameFrame modifications in `tools/gameframe/`),
[pinned GameFrame source](https://github.com/tanepiper/game-frame/tree/f195a074a63cc150673c38becdec696163b0b3d1),
[SDL 3.4.20 source release](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.20),
and [innoextract 1.9 source release](https://github.com/dscharrer/innoextract/releases/tag/1.9).
The [v1.0.0 tag](https://github.com/legluondunet/Rayman2Fix/tree/v1.0.0) identifies the exact source of the published launcher.
No copyrighted game assets, commercial executables or private patch
payloads are distributed in the public build.

Maintained by legluondunet, assisted by ChatGPT (OpenAI).

### Experimental direct-map testing

For development and reproducing a gameplay issue, use the normal verified
launcher with `--level bast_22` (case-insensitive map ID). On Wine:
`wine Rayman2Fix.exe --level bast_22`. Run `--list-levels` for the
supported PC map IDs. The first playable map (`learn_10`, special story
handover) and the balloon cinematic (`ball`) are excluded. This starts
a fresh test session and requests the map once from the authenticated
native main menu after its initialization. It uses the existing deferred
native level-change API, never edits original game assets or save files,
and refuses unknown executable fingerprints. Do not save an experimental
session over a normal game: skipped earlier story events may leave game
progress incomplete. This does not load an existing save or teleport to
arbitrary coordinates inside a map. Arrival is logged in the runtime log.
Map entry and the required story powers have been validated on selected
maps ([#94](https://github.com/legluondunet/Rayman2Fix/pull/94)); this is
not a complete playability test for every map or platform.

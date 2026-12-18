# Rayman2Fix

**An independent, free and open-source compatibility project for Rayman 2: The Great Escape (PC CD and GOG).**

Rayman2Fix is developed from scratch, not a fork of Ray2Fix. It combines
a verified CD/GOG offline installer, launcher and runtime compatibility fixes in one
Windows x86 executable.

> **Development status:** version 1.0.0 is being prepared; tested in gameplay under Wine. Automated Linux
> and Windows x86 CI tests pass on the audited SDL3 integration. Native
> Windows gameplay is not fully validated. No public release has been
> authorized yet; the Actions artifacts are development builds.

## Features

- Automatic installation from original ISO/CUE media or a supported GOG
  offline installer, verification and launch.
- Pinned GameFrame Glide 2 renderer, DPI-aware borderless fullscreen at
  desktop resolution, widescreen Hor+ world rendering and centered 4:3 HUD.
- Optional centered 4:3 output, configurable FPS limit (60 by default),
  and vertical synchronization (enabled by default).
- Original loading artwork restored to RGB24 when positively identified,
  centered 4:3 presentation, linear filtering and configurable, skippable pacing.
- SDL3 controller support, automatic controller selection and an integrated
  illustrated Controls page with live button indicators.
- Read-only Video information in the main and pause Options menus, showing
  GPU, driver, output and internal resolution, aspect ratio and build.
- Optional removal of native dialogue backgrounds and cinematic bars;
  native viewport-based cinematic handling (scene coverage may vary).
- Deliberate skips of the second and third opening cinematics
  (`jail_20` and `learn_10`) and continued native music in the pause menu.
- One user-maintained INI and non-cumulative diagnostic logs.

## Installation

1. Obtain the standard `Rayman2Fix-Windows-x86-bootstrap` artifact from a
   successful [GitHub Actions build](https://github.com/legluondunet/Rayman2Fix/actions).
   Extract `Rayman2Fix.exe` to a new empty directory.
2. Choose **one** original source, next to the launcher:
   - CD: one `.iso` or `.cue` with its referenced data track. Supply the
     approved local unprotected `Rayman2.exe` unless a local build contains
     an approved binary delta.
   - GOG: one offline setup EXE and all its matching BIN files. No separate
     game executable, Galaxy, or system extractor is required. The launcher
     uses bundled innoextract; it never runs the original setup.
3. Run `Rayman2Fix.exe` without arguments (under your normal Wine runner on
   Linux). The launcher installs, verifies and launches automatically.
   Keep CD and GOG sources in separate installation directories.

Use a clean directory: no automatic migration of older installation layouts.
For CD, the approved replacement preserves the protected executable as
`game/rayman2.exe.bak`. For GOG, the original approved game executable is
retained. Subsequent normal launches use the existing installation and
verify its edition-specific receipt and executable.

## Compatibility

Normal game launch is restricted to the approved executable profiles below.
GOG offline extraction and gameplay have been tested under Wine, including
repeated intro skips. GOG installer names, language, and package hashes are
not an allowlist: product identification, extraction integrity, required
resources and the approved executable profile are checked independently.
Not every regional CD or GOG package has been tested. Other executable
builds are not claimed as supported.

| Executable | Bytes | SHA-256 |
|---|---:|---|
| Protected CD original | 676352 | `7927a106ac4f2244e304e57c196170f6cfb311af87ddf59eb6e6c48b9bb0d5e3` |
| Approved unprotected CD target | 1468928 | `9bae484bd84a4afad8d4e7b1bb30a85ce1ce2367f8451463696eabab28a72713` |
| GOG original game executable | 1469440 | `82e56041bde6b135a29af70ec213d716ef9d3253d46fa2c893bd25a6cff7f891` |

The CD and GOG receipts verify local installation integrity, not retail
provenance. Unknown executable hashes fail closed in the normal verified
launch path. See [disc evidence](docs/disc-evidence.md) and
[release readiness](docs/release-readiness.md) and [GOG installation notes](docs/gog-offline-install.md).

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
    rayman2.exe.bak (CD replacement only)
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
    .rayman2fix-cd-files.tsv
    .rayman2fix-exe-patch.tsv (CD replacement only)
    .rayman2fix-gog-files.tsv (GOG instead of CD receipts)
```

Logs are created when enabled; the patch receipt and original backup are
created when the approved replacement is applied. Optional user textures
are not distributed or modified by the installer. An optional local HD
title-logo atlas can be prepared with
[tools/prepare_intro_logo_hd.py](tools/prepare_intro_logo_hd.py);
the [historical technical README](https://github.com/legluondunet/Rayman2Fix/blob/ea077278a7a974396dcf1fdc7297415b9ce702ad/README.md#optional-real-hd-rayman-2-opening-logo-experimental-issue-16)
documents the format, source and browser-download fallback.

## Command line

| Command | Purpose |
|---|---|
| No arguments | Install / verify / launch |
| --install-only | Install / verify / update without launching |
| --verify | Verify installed CD or GOG assets against local receipts |
| --inspect image.iso | Read-only disc inspection, produces Rayman2Fix_inspect.log |
| --inspect image.cue [track.bin or track.img] | Read-only CUE inspection |
| --launch-no-verify | Troubleshooting only; bypass checks and provisioning |
| --version | Show version |
| --help | Show help |
| --verbose | Optional console diagnostics modifier |

For troubleshooting set `[Debug] Log=1` and attach both launcher/runtime
logs with the version-commit, Wine version, level and steps to reproduce.
Do not upload commercial game binaries or images.

## Development and license

C++17 and CMake; the game runtime requires Windows x86. See the
[pinned dependency build workflow](.github/workflows/build.yml) for the
complete build, audit and tests. The standard artifact is retained for
seven days. See [CHANGELOG](CHANGELOG.md), [roadmap](docs/roadmap.md), [user guide](docs/README.md),
[architecture](docs/architecture.md), [testing](docs/testing.md),
[controller policy](docs/sdl3-gamepad-policy.md) and
[Video technical notes](docs/standalone-video-page.md).

The extensive earlier research and installation evidence remain accessible
in the [previous README at an immutable commit](https://github.com/legluondunet/Rayman2Fix/blob/ea077278a7a974396dcf1fdc7297415b9ce702ad/README.md).
It is historical documentation, not the current support policy.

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
The release tag must identify the exact published launcher source.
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
Only the native request function has been statically verified; actual
map entry and playability still require Windows/Wine tests.

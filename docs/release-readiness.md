# Rayman2Fix — release readiness

## 1.0.0 published on 1 January 2027

[Rayman2Fix 1.0.0](https://github.com/legluondunet/Rayman2Fix/releases/tag/v1.0.0) supports the GOG offline edition. The
[release tag](https://github.com/legluondunet/Rayman2Fix/tree/v1.0.0) points to `26678d66`. The shipped executable
comes from [build #2356](https://github.com/legluondunet/Rayman2Fix/actions/runs/53178264072).
All 62 Windows x86 and 61 Linux CTest cases passed.

- The maintainer verified a fresh installation of the German GOG package on
  Windows 11 with build #2355. The console showed all eight steps. The
  launcher verified the installation and the game exited with code 0.
  Builds #2355 and #2356 used identical source trees.
- The French package was previously tested under Wine, including repeat launch.
- The release includes the matching source, project license, third-party notices
  and checksums. The published executable matches the tested main build.
- SHA-256 of `Rayman2Fix.exe` is `a519582a1bb3c81a8963cf6e10eb8db734a1c46ce749d289d0c50eb86688ed09`.

The following sections record the development milestones that led to this release.

## Completed engineering work

- GPL-3.0-only licensing, retaining GameFrame Apache 2.0 and SDL3 zlib notices.
- Audio crackling mitigation and ESC music: #39, #43, #47.
- Native Learn_10 F248 skip: #35, #3.
- Read-only VIDEO pages: #53, #49; merged as 9a2f7ab9.
- Single EXE, verified dependency deployment and initial log retention.
- SDL3 dependency audit and ABI contract tests: #58, merged as ea077278; CI #2006 passed.
- SDL3 integration and enchanted controls menu: #56, merged as 5ba2a4c4.
  CI #2001 passed Linux and Windows x86; owner approved build 4467b514
  under Wine with automatic controller handovers and physical indicators.

- GOG offline installation and verified launch under Wine: #61 / #62.
  Real installer manifest/extraction, edition-specific receipt and shared runtime
  preflight passed. No original setup is executed.
- Repeated Jail_20 skips and standard-build diagnostic cleanup: owner validated
  248332c4 (workflow 2102), four native transitions of 388 ms, three scoped
  replay resets, original F248 slot restored after the first Learn_10 visit.

## Pre-release priorities

1. #45 — owner validated both replay cinematic fixes in build d88a8501
   (workflow 2116): six successful Jail_20 exits, five replay resets,
   six F248 handover passes with restored slot and bit1188=0, plus
   explicit visual/gameplay approval. Retain the validated runtime.
   Reopen only on concrete regression evidence.
2. Controller validation: swimming, diving and surfacing confirmed on both
   Xbox 360 and PlayStation under Wine (cf39c061, owner confirmation 4 Dec).
   Knowledge/Murfy F1 delivery confirmed; exact screen semantics remain
   an optional observation during normal gameplay, not a release blocker.
3. Cross-edition fresh-install regression passed (PR #62 merged as 51ec1665).
   CD log 20261127-010554: 2095 files verified, approved EXE and backup,
   successful game exit; GOG installation and repeat verification passed earlier.
   A separate CD process relaunch is not captured in the first-session logs.
   Release sources and dependency notices were checked on 1 January 2027.
   No commercial assets are distributed.

## Platform validation policy

Native Windows testing is now available. The maintainer validated the
VSync correction on AMD Radeon graphics and the GOG edition on 3 December
2026 (#68). The driver reported requested=1, accepted=1, actual=1.
A pre-VSync GOG session also exited normally. This is targeted Windows
coverage, not a complete platform/edition validation. Wine VSync=0 and VSync=1 readback and stable gameplay cadence were recorded
on 4 December. The RGB24 loading restoration and progress bar were visually
approved on Wine, with native Windows coverage of this path still limited.
Windows and Linux CI passed workflow 2187 (main cf39c061); CI is not gameplay validation.

Use [the functional regression protocol](gameplay-regression.md) for
reported progression and timing issues (#65). Advanced research requiring
Daybreak is deferred; preserve evidence and do not bypass restrictions.

## Targeted controller validation candidate

The existing mapping remains unchanged. South (A/Cross) supplies native IPT10/15/21, left trigger supplies IPT13/14, and D-pad Up/Down share the PC DIK_F1 route. A new bounded `RUNTIME-SDL3-TARGET` trace with Log=1 distinguishes physical edges, accepted actions and the first verified native route per accepted activation. The four actions have independent budgets; focus/device/scene boundaries clear route evidence. A native predicate result or keyboard-buffer merge is not proof of swimming movement, opening a screen, or hearing music. Validate those effects visually/audibly. No new setting or game memory write is introduced.

## Owner validation checkpoint 20261127-082021

The owner confirmed visual/gameplay integrity after six cinematic tests. The same runtime log records three D-pad Up and one D-pad Down activations reaching the verified DIK_F1 merge in Learn_10 (lines 1064–1091); original IPT22/23 positive states are observed on the first three activations. No generic menu opening or paired audio continuation attributable to those four presses is recorded. This establishes delivery, not the native screen effect. Jump reaches IPT10/15/21, but no swimming-specific movement is established and no target/dive press appears. Test F1 in an eligible gameplay situation (including sustained hold) and compare physical keyboard F1 to the two pad directions. Test LT/L2 and South in actual water. The validated d88a8501 artifact already contains the required input and audio traces; reuse it rather than rebuilding solely for documentation changes. Leave pending labels unchanged until the owner confirms the actual effects.

## Release preparation — 4 December 2026

- Shared CD/GOG runtime validation is sufficient for common functionality;
  use edition-specific checks for actual installation or edition-specific defects.
- Historical community reports and deferred research are not mandatory tests
  unless reproduced in normal play (#65).
- Loading artwork and controller confirmations: #66, #67 and #40. No new
  defect reported in owner session 20261204-095429.
- At this checkpoint, final distribution checks and the Windows smoke test
  were still pending. The 1 January release record above covers both.

## 1.0.0 release candidate — distribution review

The project version is set in CMake and consumed by the launcher help,
version command, installer log and build metadata. The public workflow
stages exactly one Rayman2Fix.exe, with the project license, separate
GameFrame/SDL3 notices and audited innoextract dependency notices embedded.
Upstream GameFrame commit f195a074a63cc150673c38becdec696163b0b3d1 and
SDL 3.4.20 / innoextract 1.9 release source pages were confirmed available.
The README links the exact dependency versions and local GameFrame patch
scripts. The release tag preserves the corresponding project source. No game
assets or private patch payload were included in the published files.

## Maintainer scope decision — approved enhancements

See [the roadmap](roadmap.md). The earlier CD release gate is superseded
by the 29 December maintainer scope decision: issue #69 and draft PR #97
remain independent post-1.0.0 CD research, not a release blocker. Issues
#70 (dynamic Murfy prompts) and #71 (optional rumble) are closed; #72
(3D texture filtering) is suspended. Preserve the original PC save system.

## 29 December 2026 — GOG-only release scope and installation validation

The maintainer validated build #2341 under Wine 11.23 on Linux. An empty
folder launch displayed the approved installation error dialog, the private
console handling was approved, and GOG-only/no-source messages were cleaned
up. Linux and Windows x86 CI passed PR #98, merged as 0b199dee.

Fresh installation of the French GOG offline package build 86383 then passed:
2,105 manifest files (513,159,399 bytes), archive test and extraction exit 0,
verified original executable and local SHA-256 receipt, guarded shared runtime
preflight, borderless 1920x1080 launch, SDL3 initialized, VSync confirmed,
intro skip transitions, child exit 0 after 85,616 ms. The one-shot default log
policy changed Log=1 to Log=0 while retaining both logs. The maintainer
confirmed the second launch succeeded without additional logs.

Public 1.0.0 verified installation and launch are scoped to GOG; historical CD
installation code and synthetic tests are preserved for explicit local
research builds. The native Windows smoke test and distribution checks
were completed on 1 January 2027.

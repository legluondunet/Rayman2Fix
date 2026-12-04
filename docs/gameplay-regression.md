# Functional gameplay regression protocol

Updated 4 December 2026. Historical cases below are reference only; test them if an actual symptom is reproduced, not as a mandatory release matrix. Tracking: [#65](https://github.com/legluondunet/Rayman2Fix/issues/65), [#68](https://github.com/legluondunet/Rayman2Fix/issues/68).

Use the existing standard executable. The validated main CI artifact is [workflow 2187](https://github.com/legluondunet/Rayman2Fix/actions/runs/47302292634/artifacts/15825620474), commit cf39c061. No additional research build, memory inspection, or experimental probe is needed.

## Baseline

- Keep the existing verified CD or GOG installation and backup saves before changing checkpoints.
- Use Log=1, FPSLimit=60, VSync=1 and AspectRatio=Auto. Do not set research environment variables. Keep other settings constant.
- Record edition, build, operating system, monitor refresh, input device, level/checkpoint, observed outcome and the runtime/installer logs. A video or screenshot is optional.
- Change one variable at a time; fully restart between INI changes. Restore defaults and the original checkpoint at the end.
- A configured cap is not a measurement of actual frame rate. A confirmed WGL interval is not a measurement of display latency.

## Cases in priority order

| Case | Action | Expected result | Status |
|---|---|---|---|
| Umber / Sanctuary of Stone and Fire | Ride Umber to the intended exit; attempt the normal jump before the guardian sinks. | Rayman can leave the guardian and continue. | Community report, not reproduced on current build |
| Ledge climb | Repeat the same normal ledge grab and climb at the same spot. | Rayman stands on the ledge without falling back due to climb animation. | Community report |
| Plum/lava stream | Traverse the same section at normal gameplay speed; watch camera and animation. | Stable movement and camera pacing. | Community report |
| Clark / Tomb of the Ancients | Reach the laser encounter and follow the normal progression. | Required switch is present and usable. | Community report |
| Top of the World | Complete the level with verified local files. | No false missing-CD interruption. | Historical report |
| VSync on Wine | Move and rotate the camera; pause/resume, Alt+Tab, change level; repeat with VSync=0. | No new stutter, freeze or input regression; log requested/actual interval if available. | Native Windows validated; Wine 0/1 readback and cadence confirmed |

## Timing comparison

Start with the normal 60 FPS cap. If a timing-related progression problem is reproduced, repeat at 30 and 20 FPS, preserving the same refresh, checkpoint and input sequence. If needed, compare VSync=0 with VSync=1 at the same cap, then compare supported monitor refresh settings separately. Do not apply a global lower FPS default or assume an nGlide-specific workaround applies to GameFrame. Restore FPSLimit=60 and VSync=1.

## Frame timing diagnostics

The next standard build records bounded `RUNTIME-GLIDE: FRAME-TIMING:` summaries when Log=1. No extra INI option or environment variable is required. Each stream has at most 60 reports, nominally every ten seconds. `game-queue-flush` measures the cadence of submitted swap commands and CPU time spent flushing the queue; `wgl-swap-call` measures actual SwapBuffers entry cadence, call duration and failed calls. These streams are not matched frame-by-frame: front-buffer updates may also swap, and game submissions can be asynchronous. Long idle gaps, menus and loading can contribute to the same windows; compare a known gameplay segment, not a session-wide FPS claim. The WGL timings are CPU-side, not GPU completion or screen presentation timestamps. FPS limit and VSync behavior are unchanged. Compare the same camera movement or level section with the same settings on Windows and Wine.

## Evidence template

```text
Case:
Edition/build:
OS/refresh:
FPSLimit/VSync:
Checkpoint:
Reproduction steps:
Expected:
Observed:
Attempts / successes:
Installer and runtime logs:
```

Record a negative result as "not reproduced under tested conditions", not "fixed". Keep the original save and report only actual observations. Apply fixes only after reproduction and diagnosis. Investigations that require Daybreak remain deferred, with prior findings preserved in #65.

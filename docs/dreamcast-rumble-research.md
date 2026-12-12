# Dreamcast vibration restoration — helicopter research

Status: read-only native rule probe validated by owner, conversion policy only.
No script changes or motor dispatch are enabled by this step.

## Original data evidence

Owner-provided NTSC-U Dreamcast FIX.DAT and retail PC Fix.sna:
the PC helicopter rule has 254 8-byte nodes including EndTree;
the DC rule has 270 12-byte nodes. Removing exactly four 4-node procedure
527 subtrees from the DC rule leaves the same 254 depth/type pairs in order.
The PC rule starts at decoded file offset 0x6B43C5; the DC rule starts at
0x7F5C8. The PC shape and scalar hashes were independently confirmed in
build 2241 at runtime, including after a controller change.

| PC insertion (before node) | DC call index | Depth | Raw frequency | Power | Stop |
|---:|---:|---:|---:|---:|---:|
| 35 | 35 | 2 | 45 | 2 | 1 |
| 73 | 77 | 5 | 40 | 2 | 1 |
| 104 | 112 | 4 | 50 | 3 | 0 |
| 121 | 133 | 2 | 50 | 1 | 0 |

An insertion index is not evidence that the branch has executed. In
particular, the two start sites must remain under their original branch
conditions, not be triggered solely by the behaviour number. The PC/DC
non-vibration scalar operands are not all identical. Do not copy entire
Dreamcast rules over PC ones.

## Translation

The independently implemented pure policy maps console frequency and
power to a linear SDL low/high motor split, with the console's upper
clamps and 750 ms auto-stop interval. This is an approximation: modern
two-motor controllers do not accept a commanded physical motor frequency.
A stop flag or zero power gives zero motors. Invalid signed arguments are
rejected. Tests cover both helicopter intensities and stops, endpoints,
clamping and all 560 legal positive-power frequency combinations.

Frequency scaling and watchdog semantics cross-reference the published
inventory (not copied implementation):
https://github.com/Torisutan/rayman2-pc-sdl/blob/889950e35dd0d968e76615415a8aaaec2b8778ee/docs/PLAN.md

## Remaining runtime work

Authenticate the native PC procedure dispatcher and ABI before selecting
a safe way to issue an additional command in a private script copy.
The existing F248 function hook and superimposed procedures 409-413
are separate, limited paths; neither is evidence of a general spare
procedure slot. The original executable and data on disk must not change.
Preserve context, owner-thread and disconnect guards. Keep an explicit
stop and a bounded renewal policy without restarting an identical pulse
on every frame. The old health-edge test remains opt-in and separate.
No game assets or third-party implementation are distributed.

# Dreamcast vibration restoration — helicopter research

Status: read-only native rule probe validated by owner, conversion and private-copy construction policies implemented. No live script changes or motor dispatch are enabled.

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

## Private-copy construction and command decoding

The 8-byte node representation preserves every original value, depth and
type; the private 270-node result resets cached skips and inserts four
literal command subtrees only after both source fingerprints match.
The command decoder accepts exactly the four inserted indices, with
all opcode, type, depth and literal checks, and returns the next index
without changing the original. No source data is embedded in the code.
Synthetic tests exercise insertion positions, preservation, rejection of
changed literals/types/depths and invalid indices. This is not a native
hook: runtime must additionally authenticate the live allocation, actor,
scene, thread, and script slot before using these helpers.

## Native dispatch finding

The owner executable (SHA-256
82e56041bde6b135a29af70ec213d716ef9d3253d46fa2c893bd25a6cff7f891)
has a type-4 wrapper at 0x480900. Its direct call at 0x480909 to
0x482690 resolves a procedure ID to a cdecl function of two arguments
(actor, first child). The wrapper itself resets native status, calls
the returned function, reads status, writes the native output type/value
and returns the next node. The resolver is an unchecked indexed lookup
at 0x4A43E0, and 527 is outside the native table. Prefer intercepting
that specific lookup for our private command instead of reimplementing
the wrapper or extending the table in place. All original IDs must
forward to the unmodified resolver. No interception has been installed.
Before publishing the copy, prove the return-node and cache behavior
and safe lifetime across scene reloads. Unknown private calls must not
reach the unchecked native lookup. Keep motor output disabled until a
trace-only branch test succeeds.

## Mode 8: native trace pilot

Opt-in `RAYMAN2FIX_RUMBLE_PROBE=8` with logging enabled. After validating
the retail wrapper bytes and status setter, writable dispatch and rule
slots, actor identity and both rule fingerprints, publish one private
rule per process using compare/exchange. The type-4 table entry is
intercepted instead of modifying the resolver call instruction:
the original wrapper is forwarded unchanged for all non-private nodes.
Only exact private command indices are consumed; the wrapper's verified
status-reset and output layout are reproduced for these trace-only
commands. No motor requests. The static copy is retained until process
exit and never reused with stale relocation operands; no write to a stale
rule slot on scene reload. Test first in one playable level and restart
the process to repeat with another controller. This pilot is not yet a
general restoration across scene reloads. Log entries report executed
site indices and arguments, not just behaviour edges.

## Mode 9: first physical helicopter test

Use RAYMAN2FIX_RUMBLE_PROBE=9 with Log=1. Mode 8 is unchanged.
The validated private command decoder queues a one-poll batch on the
game/SDL owner thread. A stop clears prior starts; a later start can
follow the stop. After polling, the motor path requires live gameplay,
foreground, same scene, actor/model/private rule and same controller.
Changes of these boundaries drop pending requests and cancel output.
New requests renew identical pulses only at 600 ms; each SDL command
has a 750 ms watchdog, and no new request means no renewal. Intensity
changes are immediate at the next poll. Stale requests older than 100
ms are discarded; failures are retried no faster than 100 ms. Existing
250/500 ms damage/death pilots are unchanged. This first mode is limited
to the one private rule per process, as in mode 8. Test within one
playable level; physical behavior and the high-power site remain
unverified. No default setting, merge, or original asset change.

## Mode 9: coalesced motor requests

Owner confirmed the DualShock 4 physical helicopter vibration in build
2245 was perceptible and continuous. Xbox 360 physical feedback remains
unconfirmed (SDL accepted one command). Do not alter the strength mapping.
The same-cycle stop/start pairs in the log formerly reset the renewal
gate and issued unnecessary motor cancellations. Now a fresh final start
supersedes earlier stops in that poll interval and goes through the
unchanged 600 ms renewal gate. A terminal stop still cancels, including
when a later start has become stale. Context/scene/device loss still
cancels independently. Tests cover repeated stop/start pairs across
a full renewal interval, terminal stop, stale restart and empty batches.
One private rule per process remains the current scope.

## Mode 9: persistent rule across level boundaries

Owner build 2246 log Rayman2Fix(20261214-200930).log: installed in
scene 1 (line 462); gameplay scene 2 (line 739); native start/stop
commands still executed in scene 2 (835-865, 1024), but zero motor
output records on either controller. The installation-scene equality
guard prevented delivery. The revised route authenticates the current
Rayman actor, original model identity, 46-behavior IDs and exact
private rule pointer on each eligible poll. The scene and controller
are delivery boundaries, not immutable installation properties.
On any boundary cancel output, drop pending commands, clear renewal,
and require new commands after rearming. Route logs report authentication
and rearming. Tests cover persistent rule across loading and direct
scene changes, controller changes, invalid IDs and lost authentication.
This does not reinstall a script whose actor/model/rule was replaced.
The single private allocation remains process-lifetime; no stale slot
is written. Motor strengths and coalescing unchanged.

## Intermittent physical output investigation

Owner reports build 2247 helicopter vibration is intermittent, felt
roughly once every three or four attempts or not at all. Do not mark
physical behavior validated. The corresponding log 20261214-204353
contains 17 accepted starts, 51 delivered stop commands (including
idle stops), no refused starts, and no observed high-power site 112.
The log contains jump inputs followed only by stop commands, but does
not establish which jumps actually entered native helicopter behavior.
Add bounded sampled behavior-4 entry/exit records with cumulative
counts of all four original call sites, output attempts and terminal
stops, plus tick/scene/device on output records. A sampled transition
may follow execution of the first/last script command; do not treat
it as exact per-flight attribution. This change is diagnostic only;
no new motor effects, amplitude, timing or gating changes. Compare
repeated long helicopter flights in one level on one controller first.

## Independent helicopter reference (modes 10 and 11)

The owner reports that the held/released-button comparison still works
poorly. Keep mode 9 unchanged and unvalidated. Modes 10 and 11 are
explicit diagnostic alternatives, with no private rule or dispatch hook
installed. Authenticate the live original 254-node helicopter rule and
Rayman model, then sustain the same SDL output whenever sampled native
behavior is 4. Mode 10 uses the existing Dreamcast power-1 translation;
mode 11 uses power 3. These bypass the original conditional branches
for comparison, and do not claim exact Dreamcast semantics. Renew every
600 ms with a 750 ms watchdog; stop on behavior exit or invalid route.
Mode changes require a process restart. Record starts, stops, matched
fingerprints and timestamps. Automated policy tests cover entry, exit,
renewal, failure, reentry, scene/device and authentication boundaries.
No default settings or main merge.

## Combined pilot (mode 12)

Owner build 2249 log 20261214-221736 confirms mode 11 on DS4:
14 completed helicopter intervals, 37 accepted start/renew commands,
14 accepted motor stops, no failed requests. Owner reports every jump
in this test vibrated. Damage/death silence is expected: mode 11
does not run the earlier HP-edge pilot. Mode 12 combines the same
strong reference helicopter (power 3) with the mode 6 impact policy
(damage 250 ms, death 500 ms). Defer impact delivery until the
continuous helicopter effect is stopped, then suppress helicopter
renewals for the finite accepted impact pulse. Scene/device/context
boundaries discard priority. Existing separate modes are preserved.
This is a combined experimental reference, not a reconstruction of
all Dreamcast command semantics. No default changes or main merge.

## Build 2250 fatal edge regression

Owner log 20261214-230107: mode 12 runs the combined pilot (helicopter
records still label the power-3 reference mode 11). 94 accepted
helicopter start/renew requests (DS4 id1:23; Xbox id2:42; Xbox id3:29),
36 helicopter stop requests and 9 accepted damage pulses; no death
requests. At lines 1055-1056 HP 1 -> 0 occurs in native behaviour 14
at tick 1230711602, followed by behaviour 21 at tick 1230711618.
The previous gate required both events in the same poll. Latch only
the verified positive-to-zero HP edge in behaviour 14, confirm on
transition to 21 without a repeated HP loss, clear on other states,
healing or identity/context/device changes. Retry and zero-HP
baselines remain silent. Do not treat other behaviour-21 transitions
with positive HP as death. Tests reproduce the exact sequence and
negative cases. Physical perception still needs owner confirmation.

## Electric reference (mode 13)

Mode 12 physical validation: helicopter and damage on DS4 and Xbox 360
(build 2250); death on PS3 (build 2251). Preserve mode 12.
Independently re-read owner's FIX.DAT, Learn_10 INFO.LOG and decoded
retail Fix.sna. Rayman behaviour 39 BNT_PafElectrique: PC rule at
decoded offset 0x6C055D (112 nodes, shape FNV-1a 0x5F36C85A, scalar
0x5C342255), DC FIX.DAT offset 0x91CD4 (120 nodes). Removing procedure
527 calls at DC nodes 3 and 102 produces all 112 matching depth/type
pairs. Stop (79,7,1) at PC insertion 3, depth 2; start (79,7,0) at
PC insertion 98, depth 1. Scalar procedure/function IDs differ
between platforms; do not copy the full rule. The reference mode
independently authenticates the loaded electric rule and selects
the original start intensity when native behaviour 39 is active.
Existing 600 ms renewal, 750 ms watchdog and impact priority apply.
In the SDL linear split this is low=0/high=65535; not physical
Dreamcast frequency reproduction. This is a behaviour-based pilot,
not exact execution of the two script sites. Mode 13 leaves mode
12's helicopter, damage and death intensities unchanged. Tests cover
selection, separate authentication, unknown states, renewal,
switching effects and impact preemption. No crush effect yet:
behaviour 17 has a different conditional tree. No default/merge.

## Crush reference (mode 14)

Owner validated electric feedback and intensity on DS4 and Xbox 360
under Windows, with direct bast_22 launch. Preserve mode 13. Reopened
owner's FIX.DAT, Learn_10 INFO.LOG and decoded retail Fix.sna. Behaviour
17 CHG_RayPafEcrase: PC rule at 0x6B9D61 (30 nodes, shape FNV-1a
0xE288F94F, scalar 0xFDFAD167), DC FIX.DAT at 0x87E4C (39 nodes).
DC node 19 calls (50,7,1), node 25 calls (50,7,0). After removing
the two 4-node calls and the extra Else keyword at DC node 24, all
30 depth/type pairs match the PC rule. The DC start is inside Else,
so the behaviour-based reference is an approximation, not the exact
conditional script execution. Mode 14 requires separate authentication
of the PC crush rule and uses the existing 750ms watchdog, 600ms
renewal and finite impact priority. Motor split low=35577 high=29958.
Existing modes and amplitudes unchanged. No default changes or merge.

## Rocket barrel reference (mode 15)

Owner's PC Fix.sna independently decoded and the DC FIX.DAT and
Learn_10 INFO.LOG reread. YLT_TonneauFuseeComport is behavior 19
(DC behavior descriptor 0x8cd61574, index 19 relative to 0x8cd61444).
PC rule at decoded offset 0x6BA021: 87 nodes, shape FNV-1a 0x45707651,
scalar 0xB73AC253. DC rule at 0x882BC: 92 nodes. Removing extra Else
keyword (node 15) and literal procedure 527 subtree (nodes 16–19,
request 45,2,0) yields 87 matching depth/type pairs in order.
The preceding conditional tests and their exact native evaluation are
not restored; mode 15 is a behavior-based approximation, not an exact
script-site replay. It authenticates the loaded PC rule separately,
then sustains the translated output low=11770 high=6954 for behavior 19,
with the existing 750ms watchdog, 600ms renewal and impact priority.
Modes 12–14 and their amplitudes unchanged. Crush remains unvalidated.
Direct map access remains independent of diagnostic rumble mode.
Tests cover rocket selection, invalid authentication, renewal and stop.
No default/merge. Physical test pending.

## Rideable shell: PC evidence and read-only mode 16

Owner supplied retail rodeo_10.sna (792987 bytes), plus .dsb, .gpt,
.ptx and .snd. Decoded with the existing SNA mask algorithm. The
following exact depth/type matches in the PC level data were measured
against DC RODEO_10.DAT after removing one literal procedure 527 call:

| Rule | PC decoded offset | PC nodes | Shape FNV-1a | Scalar FNV-1a | DC start | DC call | Args |
|---|---:|---:|---|---|---:|---:|---|
| LeRodeo | 0x948FF | 179 | 186381A7 | 7D015BEC | 0x2B2558 | 0 | 30,2,0 |
| Destruction | 0x95B1B | 108 | C0317072 | E819FB56 | 0x2B4014 | 59 | 40,5,0 |
| Rodeo macro | 0x97B4B | 32 | 23A54DC4 | F3A253D6 | 0x2B7334 | 12 | 40,3,0 |
| Shared macro | 0x97C5F | 11 | A62291B4 | E56531FF | 0x2B74EC | 2 | 30,4,0 |
| Conditional stop macro | 0x98713 | 190 | D70E3F04 | 7B8C9C15 | 0x2B8438 | 101 | 60,1,1 |

DC Plane rule has further differences and has no exact match from
simple removal of the rumble subtree. Do not invent its fingerprint.
DC model MIC_Obus_Complexe has 21 normal behaviors, with LeRodeo index 5
and Destruction index 11. PC live indices and actor ownership are not
yet validated. Mode 16 retains all mode 15 motor outputs; the new shell
path is read-only, scoped initially to rodeo_10. Discover top-level
actors using the already verified world traversal and authenticate BOTH
retail shell fingerprints, logging the actual behavior indices. Observe
candidate behavior changes and Rayman behavior, standard flags and
scalar Perso reference indices in both directions. References alone
are NOT proof of mounting. No shell motor command until the live rider
relationship is established. Discovery and output budgets are bounded.
No merge or default change. User should approach shell, mount, ride,
jump off and remount, and if possible crash; provide Log=1 output.

## Mode 17: softer helicopter comparison

Owner requested a slightly softer helicopter after mode 16 test under
Wine (Rayman2Fix(20261216-203101).log). Six accepted starts/renewals,
two stops; existing amplitude low15247/high12839. Mode 17 uses an
intermediate raw power 2 (not an original helicopter start-site value),
frequency 50, low10165/high8559, about one third less nominal strength.
Modes 10–16 unchanged; same watchdog, renewal, authentication and impact
priority. All other effects and mode 16 read-only shell trace retained.
Shell trace: one authenticated actor family13/model18/personal18, ride5,
destroy11, 300 state records (cap reached). One ride state at line1121
with Rayman behavior9 and shell flags 0x08000120; no positive scalar
Perso references in either direction and no destruction state sampled.
Insufficient evidence yet for reliable shell ownership; no shell output.
Screenshot also shows the French SPACE/Q tutorial still unconverted;
track separately, not altered by this comparison. Physical retest pending.


## Prioritized shell trace after mode 17 validation

Owner confirmed the reduced helicopter amplitude and the French DS4 shell tutorial visually on 16 Dec 2026 (runtime 062ef482). Keep mode 17 motor behavior unchanged. The last three owner logs contain respectively 300, 133 and 300 shell state records. Only the earliest log captured ride behaviour 5 with Rayman behaviour 9 and shell flags 0x08000120. No destruction behaviour 11 or positive scalar Perso reference was observed in those records. The latest 300-record cap can suppress all later observations. Sample the already authenticated shell every 20 ms rather than 50 ms, keep a separate 120-record SHELL-EDGE budget for entering/leaving ride, destruction or candidate Rayman state 9, and continue tracking state after the ordinary 300-record budget is exhausted. Include current physical South/East states and matched actor count. This is still read-only; state 9 is a correlation, not an authenticated mounting condition. No new shell output and no changes to any existing motor amplitude. Focused test: direct rodeo_10, mount, ride, accelerate, dismount/remount, optionally collide. Capture one Log=1 session in mode 17.


## Global actor slot and later rodeo maps (17 Dec 2026)

Owner log 20261217-051704, runtime 6ee95141: 87 ordinary shell samples and four priority edges, not a budget exhaustion. In rodeo_10 the authenticated actor enters behaviour 5 at t=835216 with Rayman behaviour 10 and flags 0x08000120, then changes to behaviour 19 at t=835283 (67 ms observed interval). At t=835233 the global actor slot used by the damage observer briefly resolves to family13/model18/personal18, 21 behaviours, behaviour5. The same slot also resolves to that model in behaviour17 at t=823749 and 855549. In rodeo_40, four samples resolve to family16/model22/personal33, 21 behaviours, behaviour17. This is stronger evidence of a transient actor identity switch but not yet proof that the slot is a persistent rider/controller reference. Do not equate state9 with mounting (it occurred while the shell was in state2). No destroy11 captured. Extend mode17 read-only shell observation to rodeo_40 and rodeo_60, authenticate shell rules in each scene, and record changes of global actor identity and behaviour before the old Rayman-only guard. No shell motor output; existing rumble unchanged. Owner can use direct rodeo_40 for a focused test rather than replaying the first map.


## Mode 18: authenticated shell ride comparison

Owner log 20261217-053204 (build d2ae41f5), rodeo_40: global actor slot points to the authenticated shell family16/model22/personal33 at t=2040652, behaviour17; at 2042485 same actor enters LeRodeo (5), at 2052319 enters 19, at 2052352 returns to Rayman. Observed ride interval 9834 ms. This supports an opt-in behaviour-based comparison, not exact restoration of the DC interpreter. Mode 18 extends mode 17 only: when the current active actor is a 21-behaviour shell in a rodeo map and both PC rule fingerprints authenticate at 5/11, select DC (30,2,0) only while behaviour5 is active. SDL low17120/high1604, 750ms watchdog, 600ms renewal. Same shared reference route and impact priority; stop when leaving behaviour, focus, scene or device. No vibration for states17/19 or destruction yet, no default change. Mode17 unchanged. Verify start/renewal/stop and physical sensation, particularly while walking off the shell. Unit cases cover selection and renewal.


## Mode 19: damage on shell ejection pilot

Owner log 20261217-054323 (build 58236255) contains 105 accepted mode18 starts/renewals and three stops on behaviour19. All three exits returned to verified Rayman behaviour10 17–33ms later with reduced HP compared with the last verified riding HP (12->9, 12->10, 30->27). The normal Rayman damage gate treats these as a new baseline, so no impact was emitted. No destruction11 was observed; do not identify behaviour19 alone as a collision or claim exact DC script execution. Mode19 preserves mode18 ride and mode17 helicopter. Only an authenticated shell behaviour5 followed by immediate verified Rayman behaviour10 in the same scene/device within 150ms, with equal maximum HP and a positive HP decrease, requests one 250ms pulse. The intervening shell behaviour19 is allowed but cannot renew the time window. Borrow DC destruction amplitude (40,5,0) as a comparison (low33436/high13374); duration is a PC pilot choice. Normal dismount without HP loss, scene/device/focus changes, stale transitions and other behaviours fail closed. Existing impact wins, no duplicate pulse. No acceleration-specific effect or exact destruction replay yet. Mode18 unchanged; no default change. Unit cases cover trigger, no repeat, no damage, device switch, stale, focus loss and incorrect return behaviour.


## Mode 19 owner validation and mode 20 acceleration comparison

Owner approved the collision pulse strength and duration on 17 Dec 2026 after build 067f4b4e (log 20261217-060609). Two accepted pulses at t=3931217 (12->10 HP) and 3995200 (30->27 HP), both device3 scene18, low33436/high13374, duration250. Preserve these values. Mode20 extends mode19: verified active shell behaviour5 and physical East (the SDL gameplay fire/Space mapping used for shell acceleration) selects the measured DC Rodeo macro request (40,3,0), low20062/high8024; release restores (30,2,0), low17120/high1604. This is a button-based comparison, NOT proof the DC macro is executed only during acceleration. Same shared reference and damage priority; no boost outside authenticated ride; mode19 unchanged. Tests check exact amplitude, suppression and transition renewal. Owner test: while riding hold and release Circle/B a few times, compare sensation, check collision remains unchanged. No default change.


## Mode 20 owner validation and mode 21 fatal shell exit

Owner approved acceleration comparison (3/7, frequency40) after runtime f8dcb2f6 on 17 Dec 2026. Log 20261217-062005: accepted normal and boost motor requests, nonfatal exit 12->9 at 4914613 accepted. Later shell ride with HP2 ends in behaviour19 at 4948463; Rayman returns at 4948479 with HP0, behaviour21, baseline1, death_requested=0. Existing general damage gate correctly refuses replay across actor identities; shell exit gate previously required HP>0 and behaviour10. Mode21 permits the same authenticated recent shell ride / immediate Rayman return, within the existing 150ms same scene/device/maxHP guard, with HP0 and confirmed death behaviour21. A fatal exit reuses the existing RumbleImpactRequest death pulse and priority, not the nonfatal shell collision pulse; it supersedes a nonfatal pending impact and avoids a second death request. Mode20 unchanged. Tests cover fatal transition, duplicate prevention, old mode, wrong owner, timeout, non-death state, positive HP, focus boundary. No default change. Verify by riding with low HP and colliding lethally; log must contain SHELL-DEATH and RUMBLE-DEATH accepted once, no replay after respawn.


## Mode 22: explicit shell motor refresh comparison

Owner log 20261217-111246 (runtime 3e1fcab2, mode21, Xbox 360 device3): 26 accepted shell starts/renewals at low17120/high1604 and two stops. First ride 22460763..22466746 (5983ms); second 22506313..22515813 (9500ms). Renewal interval about 600ms, watchdog750ms, no intervening stop within either ride. Owner reports physical vibration only at onset, not during ride. SDL acceptance is not evidence that the motors continue turning. The finite-pulse path already explicitly resets the prior request to avoid SDL's identical-request deadline-extension optimization; the continuous path does not. Mode22 compares explicit zero/stop then start at every due shell request, only for the authenticated shell effect. The reset occurs immediately before the new request on the same thread, with no delay. Existing stop logging makes the comparison observable. Keep normal/boost amplitudes, 600ms renewal, 750ms watchdog, impact/death priority, focus/scene/device guards and all other continuous effects unchanged. Mode21 remains a control. This is a delivery experiment, not yet a verified fix; low motor strength or device behavior could also explain the symptom. Two nonfatal shell impacts accepted in the log (5->3,15->12); ordinary death accepted, but no lethal shell exit observed, so mode21 fatal-shell path still needs gameplay validation. Test normal ride for several seconds, then acceleration, and whether the refresh causes perceptible pulses or gaps. No default change.


## Default gameplay candidate after mode 22 hardware validation

Owner log 20261218-001004 records 114 accepted shell start/refresh
requests (device1 DS4:80, device2 PS3/XInput:16, device3 Xbox360:18),
with explicit accepted stops between due renewals; 7 accepted shell
impact requests, 4 boost requests and one ordinary death pulse.
The owner confirmed sustained physical shell feedback on all three
controllers and subsequently confirmed the fatal-shell and no-respawn
feedback test. Fatal-shell validation is owner-reported; the supplied
log does not independently record a fatal shell exit.

With no RAYMAN2FIX_RUMBLE_PROBE override, select the combined mode-22
delivery policy for normal gameplay: verified damage/death, softer
helicopter, electric and authenticated shell ride/acceleration/impact
with explicit shell refresh. Keep all amplitudes, timing, authentication,
focus, scene, device, and impact priority guards unchanged. The expensive
read-only shell discovery scan and currently unvalidated crush/rocket
references remain explicit-probe-only, preserving all historical modes
1–22; explicit 0 or invalid values disable motor output. Report the
effective rumble mode and source independently of the general
research_probes and launcher build fields. This is a candidate for
owner testing without an environment override, not a main merge.


## Persistent vibration preference

`[Features] GamepadVibration=1` is generated and migrated for older INIs.
An explicit 0 disables all gameplay and diagnostic rumble, even with an
explicit RAYMAN2FIX_RUMBLE_PROBE value, without affecting input. With
1, existing normal and explicit modes remain unchanged. The launcher
passes the boolean through the shared runtime ABI; old 44-byte launcher
payloads default to 1. Restart the game after editing the INI.


## Rocket barrel: owner validation and default activation (23 December 2026)

Owner test on build #2279, runtime 710496ee, log 20261223-140033
(cask_30, explicit mode 15, DualShock 4 054c:09cc): the authenticated
87-node rule matched, and seven behaviour-19 flight intervals emitted
41 accepted start/renewal requests (low=11770, high=6954, duration 750ms).
Each interval ended with an accepted stop; longest interval 12.300s,
renewal every 600ms, no unavailable requests. The owner confirmed
sustained physical feedback and sufficient intensity. This validates
the existing behaviour-based approximation, not exact Dreamcast
interpreter parity or physical output on every controller.

Enable the same authenticated rocket effect in normal mode 22 with no
environment override, while retaining all existing amplitudes,
watchdog/renewal, impact priority, focus, scene, device, and INI gates.
Explicit modes 1–22 keep their prior behavior. The crush effect and
shell discovery scan remain explicit-probe-only. Verify normal launch
on the same map with GamepadVibration=1, Log=1, no override; the log
should report mode=22 source=default crush=0 rocket=1 shell_scan=0.

## Checkpoint death reference (mode 23)

Owner log 20261224-120101 (main 4b70d5ef, learn_60, explicit mode 14):
two reported deaths in polluted water, with authenticated Rayman health
edges 12->7 (behaviour 1->21 at tick 4346242) and 7->2 (2->21 at
4391642). No impact was requested: mode 14 requires zero current HP
for the death pulse. Each was followed by a new behaviour-0 baseline
at the reduced HP. No crush motor request was observed; the crush
script signature was recognized, but this log does not trace every
behaviour transition. Do not equate an ordinary fall with crush.

Mode 23 explicitly compares standard mode 22 (without crush or shell
research scan) plus one existing 500ms death pulse when the same
verified actor, scene, device and health capacity enters behaviour 21
with a new positive HP loss. No pulse merely for entering behaviour 21,
for repeated positive-HP samples, or from a new baseline. A subsequent
zero-HP sample in the same death episode is suppressed to avoid double
feedback. Normal damage and zero-HP death policies are otherwise
unchanged. This is a checkpoint-death approximation, not an exact
reconstruction of an original Dreamcast motor command. The default,
INI opt-out, amplitudes and historical modes 1–22 are unchanged.
Unit tests reproduce both recorded edges and guard against repeats,
context/controller/scene transitions and false death on an ordinary
hit. Physical confirmation still required; launch explicitly with
RAYMAN2FIX_RUMBLE_PROBE=23 and --level learn_60, then enter the polluted
water. Expect one accepted DEATH request with positive HP per death,
no pulse on respawn. Crush remains unvalidated and outside this trial.

### Checkpoint death physical validation and default promotion

Owner log 20261224-130055 (CI 2283, PR merge revision 59452741, mode
23, learn_60): HP 12->7 entering behaviour 21 at tick 7969326,
one accepted DEATH pulse, 500ms (65535/32768). No pulse at the
behaviour-0 respawn with HP7. Ordinary damage 7->4 in behaviour 2
at 7980626 produced one accepted DAMAGE pulse (250ms). HP 4->0
entering behaviour 21 at 7986859 produced a second accepted DEATH
pulse (500ms). Owner confirmed physically feeling both death pulses.
Enable the identical checkpoint-death policy for standard mode 22
(no override), keeping the INI opt-out, explicit modes 1–22 and mode
23 behavior unchanged. No crush or research scan in default mode;
rocket and all existing effects preserved. The next standard launch
should report mode=22 source=default checkpoint_death=1 crush=0
rocket=1 shell_scan=0. Physical validation was with explicit mode 23.


## Crush: owner validation and default activation (24 December 2026)

Owner log 20261224-145932 (main 502e7ad1, build #2285, explicit
mode 14, seat_10, Xbox 360 controller 045e:028e): the authenticated
30-node crush rule matched.
Three behaviour-17 episodes followed the gorilla pirate attacks with
HP edges 12->9, 9->6 and 6->3. Twelve accepted start/renewal requests
(low=35577, high=29958, duration 750ms) and three accepted stops
were recorded; the first two intervals lasted about 2.6s each,
and the third was interrupted by pause after about 1.2s. The owner
confirmed sustained physical vibration throughout the crush and
appropriate intensity. Ordinary falling alone was not a reliable
trigger for this native behaviour.

Enable the same authenticated behaviour-17 effect in default mode 22,
without changing amplitude, 600ms renewal, 750ms watchdog, impact
priority, scene/device/focus guards or the INI opt-out. Explicit modes
1–23 are unchanged; mode 23 remains the checkpoint-death control
without crush. The research shell scan stays off by default. Verify
a normal launch of seat_10 with GamepadVibration=1 and Log=1, no
RAYMAN2FIX_RUMBLE_PROBE override; expect mode=22 source=default
shell_scan=0 crush=1 rocket=1 checkpoint_death=1. Physical validation
was performed in mode 14, not yet in the combined default mode.

## Third cinematic landing: passive first-visit investigation

Owner requested a motor pulse on the actual landing from the pirate ship
in the Learn_10 introduction (issue #71, 11 December). The previous
default crush promotion was physically confirmed in mode 22, log
20261224-165656, and merged in PR #85. No change to its motor policy.

Read-only inventory of owner-supplied NTSC-U Dreamcast FIX.DAT and
LEARN_10.DAT and PC learn_10.sna: the level-local DC file has no apparent
procedure-527 nodes in the same 12-byte layout as the authenticated
FIX.DAT calls. This does not exclude calls in shared FIX or another
scene. The PC scene includes a cinematic stand-in; the previously
validated intro director links it through its own variable 4 while
the gameplay Rayman actor is suspended. Do not equate its landing with
the gameplay crush state or replay an arbitrary pulse after a timer.

Opt-in `RAYMAN2FIX_INTRO_IMPACT_PROBE=1` with `[Features] SkipCinematics=0`
and `[Debug] Log=1`. Observe a natural first visit only (uncompleted
story bit 1091, NOMOVIES bit clear, verified director and stand-in, native
Playing and foreground, camera-proven game thread). Sample scalar
director phases 16/95/96/110, director and stand-in behaviour, verified
stand-in IDs and root position at most every 50 ms, up to 800 records
per process, with at most 24 scene searches spaced at least 500 ms apart.
Reuse the existing authenticated frame-flip hook for gaps in camera
polling. This is diagnostic only: no cinematic motor output, no script
or save changes, and no new default behavior. Normal gameplay rumble
is unchanged. An observed phase/position change is only a candidate
for an impact; root position need not move during an animation. Request
the owner log after the landing and the start of playable movement.

### Autonomous landing diagnostic

Owner logs 20261224-171840 and 20261224-172533 (PR #86 build 2288,
merge revision 52a739b6) show the launcher still enabled SkipCinematics,
the Jail_20 skip dispatched, and the Learn_10 F248 skip armed. The latter
log includes an accepted South skip at native IPT index 20. Both contain
zero landing-trace records because the original pilot required
SkipCinematics=0.

Remove that diagnostic-only INI dependency: exact environment opt-in
plus Log=1 activates the same read-only trace regardless of the skip INI.
For that process only, refuse F248 skip activation so Learn_10 plays
naturally. The earlier Jail_20 skip retains the INI setting. Do not write
the INI, game story or save files, or change ordinary rumble. Without the
explicit probe the exact original F248 configuration path remains.
The next log must contain the probe-enabled line and F248 disabled with
source=RAYMAN2FIX_INTRO_IMPACT_PROBE at initialization. The owner may pass
the earlier cinematic and then watch Learn_10 until control returns.

### Landing motor trial (explicit mode 2)

Owner log 20261224-180820, CI 2289 (runtime 4f7689e4, Xbox 360
045e:028e): validated first-visit director behaviour 3, stand-in
family/model/personal 22/31/51, 2 behaviours, active behaviour 1.
386 samples, native handover complete. Initial stationary root Z
32.682 with V95=2000; V95=1200 at 4047ms, vertical descent with
fixed X/Y; at 5297ms V95 returns to 2000, Z=12.363; at 5360ms
Z=12.128 and remains settled for about two seconds. V16=1, V96=0
and V110=0 throughout the fall. This is a strong landing candidate,
not a native collision callback. Offline script review indicates V95
is a duration operand of the native cinematic text procedure, so
the phase edge alone does not establish a physical impact.

Mode 2 (RAYMAN2FIX_INTRO_IMPACT_PROBE=2) plays the natural third
cinematic as mode 1 does and allows one provisional 250ms pulse
(49152/49152, same strength as ordinary damage) on the observed
2000->1200->2000 phase sequence only after at least 10 units of
continuous vertical descent with the authenticated actor identities.
No trigger based on absolute elapsed time or world coordinates.
Reject baseline-midfall, stale samples, interrupted route, upward or
lateral movement, scene changes and duplicate edges. Scope the SDL
backend to a separate dedicated finite landing call; generic rumble
permissions remain gameplay-only. Require GamepadVibration=1,
standard gameplay mode (no RAYMAN2FIX_RUMBLE_PROBE override), current
foreground owner, native Playing, no pause, scene 1 and a fresh verified
intro sample. Stop on focus/context/owner loss or expiration; consume
a request without replay if delivery is refused. No default change.
Mode 1 still logs the candidate but does not request motors. This
trial must be checked visually for synchronization and physical
strength; it is not asserted to be an authentic Dreamcast amplitude.


### Confirmed landing feedback: normal mode

Owner test of CI 2290 (runtime b24c6aff, Xbox 360 045e:028e; log
20261225-010353): one landing candidate at 5156ms, Z=12.502.
SDL accepted the single 49152/49152, 250ms request; at 5219ms
Z=12.128 and settled, then the motor stop was accepted. The owner
confirmed both synchronization with the visible ground impact and
suitable intensity/duration on 25 December.

Promote that unchanged effect to the standard vibration policy,
including with Log=0. No new INI key: Features.GamepadVibration=0
or an explicit RAYMAN2FIX_RUMBLE_PROBE override suppresses this
effect. Ordinary launches respect SkipCinematics and
DisableLearn10Skip unchanged; the dedicated motor scope supports both
inactive (skip disabled) and learn_cinematic (skip available) input
contexts only with the same authenticated first-visit landing route. If
the landing is skipped, the full observed fall cannot arm the gate. Retain the old explicit landing
diagnostics (1 read-only, 2 verbose with motors under standard
rumble policy; natural scene forced only for an explicitly logged
probe). Ordinary Log=1 records the candidate and the SDL result,
not the continuous phase trace. No other cinematic rumble access,
changes to script/story state, or Dreamcast motor authenticity claim.


## Russian seat ride — original DC rule and explicit mode 24

Re-inventoried the owner's NTSC-U FIX.DAT and LEARN_10.INFO.LOG.
23 literal procedure-527 commands with the 12-byte node layout
authenticate in the shared FIX.DAT; no matching literal calls in
the supplied LEARN_10 or WATER_10 local DATs. The Rayman normal
behaviour descriptor table has 46 descriptors; the Russian seat
(BNT_DansLeSiegeRusse) is index 25, descriptor 0x8CD615D4. Its rule
begins at FIX.DAT offset 0x8971C: 54 nodes including the initial
root-level command (40,1,0) at node 0, depth 1. Removing that one
four-node literal call yields a unique 50-node depth/type match in
the independently decoded retail PC Fix.sna at 0x6BACA5
(shape FNV-1a 0x98268CD7, scalar 0x17B75E5F).
The remaining normal-model non-stop commands occur in previously
covered helicopter, damage, crush, barrel, death and electric rules.
This is not a full inventory of every level-local script or dynamic
procedure argument.

Explicit RAYMAN2FIX_RUMBLE_PROBE=24 includes the standard gameplay
effects and the new chair comparison, no shell discovery scan.
Authenticate the 50-node PC rule and current main Rayman model;
select the original start parameters only while native behaviour
25 is active in foreground gameplay. Translated SDL motor values
are 6688/2674, 750ms watchdog, renew at 600ms with the previously
validated explicit stop/restart method for vehicle continuity.
Suppress during finite impact/death priority, stop on leaving the
seat, context/scene/device loss, or failed authentication. Bounded
SEAT-EDGE records for seat_10/seat_11 distinguish actual actor/
behaviour transitions from motor acceptance; the game files are
untouched. No default change. The original effect's strength is
mild; physical perception and synchronization need owner testing.
This is a behaviour-based reference, not exact Dreamcast frequency
synthesis or proof of the native script call's runtime cadence.

Test in the first part of Le Toit du Monde (direct seat_10), Log=1,
GamepadVibration=1, mode 24. Ride the moving chair, check feedback
throughout, check cessation on pause/end/death and send the log.


### Russian seat: physical validation and standard mode

Owner test build #2294 (runtime 2cb9a27e, Xbox 360 045e:028e,
seat_10, log 20261225-065704): authenticated 50-node native rule
and four behaviour-25 episodes (5390, 57484, 17656, 47046 ms);
113 logged accepted start/renewals at low=6688/high=2674,
no logged unavailable commands. The first two exits recorded
motor cancellation explicitly; the separate behaviour-edge trace
shows all four rides ended in behaviour21. The shared action log
budget was exhausted before the latter two stops; do not treat
missing lines as evidence of physical termination. Owner confirmed
the chair vibration on 25 December.

Enable identical seat motor parameters, finite priority, stop/restart
renewal and live-rule checks by default in mode22, independently of
Log=1. Preserve every explicit historical mode including mode24;
the master GamepadVibration=0 disables the chair. Keep detailed
SEAT-EDGE inventory explicit-mode-only and separate the seat's stop
log budget from start/renewal records. Standard launch with no
environment override remains to be physically retested.
Separately, owner reported the 4:3 transition rectangle after the
pirate's cinematic seat landing; this is a rendering issue, not a
rumble change.

## Trampoline webs — Ly_10 read-only event discovery (25 December 2026)

Owner-supplied PC ly_10.sna (SHA256
2d0030476ea57e25245f7966185d143fc9c0d22195c48845c80522e7e97fe4a1):
seven live-model candidates named GRP_Toile_Trampoline_I1/I2/I4/I5/I7/I8/I9
with family/model 14/20 and personal IDs 24,25,26,27,28,44,54.
Their single normal behaviour has a single 70-node rule including EndTree;
shape FNV-1a 0x0DABD8D1, scalar 0xBF7826FB. They share a direct world
parent in the supplied scene. The declared DSG vector (kind 11, offset 8
in 20-byte buffer, three variables) is a candidate for passive observation,
not proof of a bounce. Independent public inventory identifies a 70-node
PC GRP_Toile_Trampoline rule as having a Dreamcast-local vibration site;
owner Dreamcast Ly_10 data are not currently available, so no claimed
independent DC command or amplitude verification.

Opt-in RAYMAN2FIX_TRAMPOLINE_TRACE=1 plus Log=1 on ly_10 only:
authenticated scene, main Rayman, foreground, active SDL controller
and known trampoline actor identities/rule fingerprints. Bounded complete
direct-child world walks (16 reports) and cached live candidates while
the scene/device remain valid. Sample positions and nearest candidate
within a broad 40-unit horizontal/45-unit vertical window, at most
every 40ms and 700 lines per process, with vector when valid, Rayman
behaviour and jump input. No motor output beyond existing standard effects,
no interpreter hook, game-data write, or new INI key. Nearness and root
movement alone do not authenticate contact. Owner test: normal gameplay
mode, slide down the first incline and bounce repeatedly, then supply log
with observed jump/bounce sequence. No requirement to finish the race.

### Global native death state and opt-in web bounce trial

Owner log 20261225-075547: three deaths in Ly_10 enter native Rayman
behaviour 21 for about 1.7 seconds (951708656, 951725921, 951739828 ms)
while health remains at 12/30. The old HP-loss gate excluded all three.
The owner DC behaviour inventory independently names this common state
BNT_RayPafAttendLaMort, with 43/44 representing death fades.
Standard mode now requests the existing 500ms death effect on entry
into 21 for the authenticated normal Rayman model, regardless of HP loss,
with no per-level condition beyond the existing playable-scene guard.
Do not replay on baselines, death/fade re-entry, context or ownership
changes; preserve historical explicit probe modes and the master INI.
The diagnostic now also logs native death-state entry/exit without HP
changes.

Five recorded nearby web-vector changes coincide with rebound ascent
(behaviour 26 or 3 then 26); three initial normal jumps show no vector
change. The correlation is promising, not exact Dreamcast parity.
RAYMAN2FIX_TRAMPOLINE_PILOT=1 (standard mode, GamepadVibration=1) enables
a separate finite 160ms contact pilot with provisional SDL strengths
16000/20000. Sample each authenticated web within the existing broad
window, require recent descent, a changed nonzero vector, and upward
jump-state confirmation within 160ms. No replay on retained values,
ordinary jumps, death, invalid samples or stale context. Death and
damage retain priority. The Ly_10 scope remains a verification limit
for the web models only, not for the global death effect. Trace remains
read-only and optional, and its report budget does not disable the pilot.
A contact producing an identical vector could be missed; physical
feedback and broader authentic model discovery are still unverified.

### Owner validation and release promotion

Owner validated physical feedback on build 2300. Log
20261225-081025 records two accepted 160ms web effects (personal 27,
952645500 and 952659484 ms) and two accepted 500ms deaths at 12/30 HP
in behaviour 21. All three live scans matched the seven known webs.
Promote the identical effect to standard mode 22 without requiring
RAYMAN2FIX_TRAMPOLINE_PILOT; preserve the master INI and explicit
historical modes. The 160ms and 16000/20000 strengths are unchanged.
The authenticated Ly_10 discovery scope remains unchanged until
generic model discovery across scenes is tested independently;
the native death-state policy is global. Trace remains optional,
bounded and independent of motor delivery.

### Generic trampoline discovery

Remove the scene-specific Ly_10 clause, the family/model/personal list and
the requirement for precisely seven objects. In standard mode every
recognized gameplay scene can now discover instances of the *same*
authenticated 70-node native rule (one normal behaviour and one rule,
matching shape/scalar fingerprints, the original three-variable 20-byte
DSG declaration with vector at offset 8). Actor identity/pointers are
rechecked live, never used as cross-level identifiers. There is no
proximity-only authorization for motor feedback. Personal ID zero is
allowed; motor-request presence is separate from the ID.

Read only the dynamic/inactive world direct-child lists, with consistent
parent/back links, a cap of 4096 siblings per root, unique actor addresses
and a 64-candidate cap. Reject incomplete scans. Cache the complete scan
(including zero matches) for the scene/root/player/model/controller
epoch, invalidate on context loss or changed roots/identity, and allow at
most three throttled attempts for incomplete/stale scans; empty roots are
not a completed inventory. Zero-candidate scenes check the epoch at
250ms rather than sample contacts at 40ms. No scanning every second in
normal levels after a successful zero result. The existing per-web
descent/vector/upward-confirmation gate and 160ms 16000/20000 effect,
impact priorities, default-mode and master-INI rules are unchanged.

`tools/find_trampoline_scenes.py` is a read-only offline inventory of the
owner's local PC .sna files: no decoded game content is written or
reported. Local test on owner files: Ly_10 = 7, Learn_10 = 0, Bonux = 0.
It uses the same rule and layout fingerprints, resolves only pointers
inside each supplied file, and reports candidate counts, not proof of
live contact. A matching other scene still needs physical validation;
different native rules or dynamically spawned/nested actors are outside
the authenticated discovery scope. No Dreamcast resource is required.

### Native boundary/checkpoint death (physical validation pending)

Owner log 20261225-083252 showed a death with HP still 12/30, from
YLT_SautReception (2) to YLT_Desactive (10), followed roughly 2 seconds
later by YLT_Init (0) and BNT_InitSuiteEtFin (45). No state 21 or HP
edge occurred; the second reported death was beyond the detailed trace
budget. The log still contains five accepted web motor requests.

The owner-supplied PC Ly_10 contains six instances of one HorsLimite
model. Its 79-node rule 3 deactivates the common player, sets boolean
DSG variable 6 and enters behaviour 4. Its 75-node rule 4 clears the
flag after 2000 ms, restores the checkpoint and initializes the common
player. The shared bounded world inventory authenticates both rules,
their common-player behaviour targets and the nine-variable 57-byte
DSG layout (boolean at byte 56). No scene or local actor ID identifies
the effect. A disabled player alone never authorizes a vibration:
require the authenticated actor's live behaviour 4 and pending flag.
Reuse the existing 500ms death effect and latch the native death episode
through the death/respawn states. No replay on context/owner changes.
Keep historical explicit probe modes and the master INI switch intact.
Log the new event and native death/respawn transitions even after the
web trace sample budget. Other boundary models remain unverified.

Owner physical validation of the boundary trial (build #2304, log
20261225-085039): complete scan with 7 webs and 6 boundary actors,
11 accepted bounce pulses and 5 accepted death pulses with HP unchanged,
one per native disabled/respawn episode. PR #90 merged.

### Breakable planks — opt-in, read-only contact trace

Owner PC Nave_15.sna (SHA256
361f3153bd11d6ac26184a72bf028e8f147abcb5df759c60417d9c5dca4cfa57)
contains 37 STN_planches instances sharing one 9-normal-behaviour
model and 4 STN_filetGI instances (the latter are not part of the trial).
Authenticate the three exact normal rules 1, 3 and 6 (9, 19, 15
nodes inclusive, with native transitions resolving to the same table),
and the original nine-variable, 30-byte DSG layout. No local scene or
actor ID authorizes discovery. Independent Dreamcast inventory
(PLAN.md pinned earlier) reports stronger contact-conditional break
feedback and a sustained standing-on-plank reflex; the owner's DC
Nave data are not supplied.

The retail PC common Fix.sna player's dynamics pointer chain and
collision report pointer at dynamics+0x150, end flags at +12, were
checked offline against the supplied retail data. The PC collision
report field layout is cross-referenced against the public DNMRepor.h,
DNMObsta.h and dnmdynam.h reference at the same pinned revision.
Only the bounded report header/obstacle/ground/wall/character prefix
is read (0xa8 bytes). A ground pointer without the current ground
bit is not contact. Resolve a matching actor or its bounded native
parent chain; reauthenticate identity before reporting. This is
diagnostic only: it is not yet a live validation of ground ownership.

With Log=1 and RAYMAN2FIX_PLANK_TRACE=1, share the existing discovery
walk and its context/epoch guards; collect up to 128 authenticated
plank candidates, fail closed for the trace on overflow/incomplete
walk, and sample the native states and contact edges at the pad-poll
cadence (at most once per 16ms). Separate 900 state and 350 contact
record budgets. No new motor request, no INI option, no game writes.
At this initial diagnostic stage, there were no additional plank reads
when the opt-in trace was not active.
User test: direct nave_15, step onto a board, wait if possible on it
until it breaks, then repeat; include jumping away before a board
breaks. Verify live support pointers and state timing before enabling
the original-style effects.

### Plank contact feedback — physically validated, standard mode

Owner log 20261225-094304 (build #2306) records six complete inventories
of 37 candidates, 54 reported grounded-plank contact changes. The PC
ground field resolves to a physical child (type 8) of the authenticated
plank; ground bit clears when jumping or contacting its side, while
the obstacle and character pointers may retain the prior plank.
Ten 1->5 activation edges with current support, eight 0->3 cracking
edges with support, six 3->4 rupture edges with support and three
3->4 edges without support were independently observed. Ground
contact can change at an adjacent board edge without leaving the
ground. No position-only trigger is authorized.

The first physical trial used an explicit RAYMAN2FIX_PLANK_RUMBLE=1
override in standard mode 22. The validated standard policy requests ongoing weak
(DC reference 20,2 -> SDL 18724/0) only for the current authenticated
support in behaviours 2..7, not idle/waiting states. A fresh same-board
3->4 edge with support on both samples (at most 100ms apart) requests
a single stronger 250ms pulse (DC reference 50,4, translated; PC
duration chosen for the trial). If contact was already lost, the
rupture is silent even if a stale obstacle pointer refers to that
board. No replay on rescan/focus/owner change or death/respawn.
Reuse the existing single continuous route, explicit stop/restart
600ms refresh and 750ms watchdog; death/damage take precedence, stop
the weak feedback before the rupture and resume only if still
supported after the finite priority window. Sample only current
support for the motor path, not all distant actors every poll.
Owner log 20261225-101750 (build #2307) and gameplay validation
confirm three accepted rupture pulses with current support, two silent
ruptures without current support, 18 accepted continuous start/refresh
requests and 13 stops. The ordinary death pulse also remained functional.
The owner requested integration; standard mode 22 now enables plank
feedback via Features.GamepadVibration (on by default), with no separate
INI key or motor trial environment variable. Explicit historical probe
modes remain unchanged; the master opt-out disables plank feedback.
RAYMAN2FIX_PLANK_TRACE=1 remains an independent read-only diagnostic.

### Horizontal nets — explicit read-only contact trace

The same owner PC Nave_15 level contains four STN_filetGI actors (two
families of instance names, one shared four-normal-behaviour model).
Five native rules authenticate (34/19/7/89/16 nodes, rule counts
1/1/1/2), three native transitions resolve to the original table
(0->1, 1->3, 3->2), and the DSG declaration is 32 bytes / four
variables (offset/type pairs 0/5, 4/5, 8/11, 20/11).
No scene or personal number is used to identify the model.

The pinned independent Dreamcast inventory reports a call when the
net activates and a contact-gated continuous reflex while active.
The original Dreamcast level bytes are not supplied. Do not assign
motor timing or strength until the PC activation and contact are
observed. The nets' PC positions are above the initial planks in
Nave_15 (around Z=35); the user may prefer a different short route.
The read-only tools/find_net_scenes.py scan identifies exact matching
net models from owner-held PC .sna files, without storing game data.

With Log=1 and RAYMAN2FIX_NET_TRACE=1, share the bounded discovery walk
and the existing current ground/physical-child contact report.
Sample the net actor behaviours and grounded-contact edges at >=16ms
intervals. Recheck actor identity on every printed edge and resolve
only the bounded native physical-child parent chain. Separate
inventory and trace budgets from the validated planks; no new motor
requests, no gameplay writes, no new options. At this initial diagnostic stage, there were no extra net actor reads
in a standard launch. Owner gameplay requested: land on a
horizontal net, stay on it during movement, jump away, and send log.

### Horizontal-net attachment feedback — physically validated

Owner inventory of all 71 PC SNA files: Nave_10 = 6, Nave_15 = 4,
Nave_20 = 7, total 17, no scan errors. Owner log 20261225-105714
confirms complete Nave_15 inventories but no net contact. The nearer
Nave_10 nets are reachable: owner log 20261225-110103 (build #2310)
records three complete inventories of six nets and two repeated
activation sequences for personal 47 and 48. Four 1->3 transitions,
two observed 3->2 transitions. Rayman is below the net at activation
(relative Z about -2.35). Contact episodes are about 4.7 and 3.3 s;
the reports show Rayman behaviour 31, surface 0x00010010, ground
absent, obstacle and character both resolving to the same net.
The identifiers alternate when crossing adjacent nets. On departure
the surface clears and Rayman enters behaviour 2 even though the
old obstacle pointer survives. No ground contact with a net was
observed. These are native PC observations, not proof of the name of
the original DC contact condition.

The first trial used explicit RAYMAN2FIX_NET_RUMBLE=1 in standard
mode 22 with the master INI enabled. Require each fresh sample to have
the observed contact bit with neither ground nor error bit, player
behaviour 31, both collision references resolving to the same
authenticated net, and net behaviour 3. Recheck all five native rule
pointers and actor identity. No waiting/approach-only, proximity,
or stale-obstacle trigger. No trigger for an unobserved grounded
net contact in this trial. Use the independent DC ongoing-contact
reference (20,2 -> SDL 18724/0); no separate activation pulse yet
because its strength and branch behavior have not been independently
verified on the owner's source. The motor shares the existing
continuous route (600ms reset/restart renewal and 750ms watchdog),
lower priority than player/vehicle effects and finite impacts;
stop on loss of attachment, focus, scene, pause or controller.
The same amplitude can remain uninterrupted while crossing adjacent
active nets. Owner log 20261225-112151 (build #2311) and physical
validation: eleven accepted start/renewal requests, six stop
requests, both adjacent nets (47/48), no unavailable requests.
Several short stops/restarts occur at their seam; no smoothing or
additional policy change is inferred from this log. The owner
validated the effect and requested integration.
Promote the unchanged selection and motor parameters to standard
mode 22, via Features.GamepadVibration (on by default); remove the
trial-only motor environment variable. Keep the optional read-only
RAYMAN2FIX_NET_TRACE diagnostic and historical explicit modes.
No separate activation pulse; grounded net support is not part
of the validated attachment effect.

### Moving pontoon — contact/behaviour diagnostic

The independent Dreamcast inventory (Torisutan/rayman2-pc-sdl,
docs/PLAN.md at 889950e35dd0d968e76615415a8aaaec2b8778ee) describes a
pontoon reflex with (30,3) on and a stop in the animation/condition
path. The original DC level bytes are not supplied; do not infer
a trigger from these names or translate the strength before verifying
the PC behaviour. The owner's retail PC ly_10 contains four
OLD_ponton actors (personal 37–40). They share three normal behaviours
with rule counts 2/1/1, four entire rule shape/scalar fingerprints,
three live transition targets, and a one-byte boolean declaration.
Authenticate by the model structure, never the scene or actor ID.
The four positions are in a line close to one another around
(-4870,-8550,-8305), below the nearby trampoline elevations.
The read-only tools/find_pontoon_scenes.py inventories this exact
model in other owner-held PC SNA files as well.

With Log=1 and RAYMAN2FIX_PONTOON_TRACE=1, use the same bounded
discovery walk and current native collision report as the planks
and nets, with separate inventory and reporting budgets.
Log behaviour and contact edges (including actor identity,
relative Z, ground and obstacle references, Rayman behaviour).
No new motor, no gameplay writes, no scene-specific triggers.
Only this explicit diagnostic activates pontoon discovery/sampling.
Requested owner test: step onto a moving pontoon, stay through its
movement/stop, jump away, repeat and send the log. This is a first
measurement of behaviour/contact; animation-level refinements may
be necessary if behaviour transitions alone do not identify the
original DC timing.

### Moving pontoon — opt-in support motor trial

Owner log 20261225-130857, build #2314: complete two inventories of
four actors; initial 0->1 transitions occur remotely, at horizontal
distances 57–96 units, so behaviour 1 or proximity alone must not trigger.
Four exact support episodes: personal 37 (1625 ms), 39 (1953 ms),
38 (1703 ms), 40 (2281 ms). On report 0x00010001, all three current
ground, obstacle and character references resolve to the same pontoon.
Three observed 1->2 transitions follow first touch by 31–47 ms; first
37 contact is already in 2. State 2 persists on departure; stale
obstacle/character may persist after the grounded bit clears.
All four contact episodes are during Rayman behaviours 2/36;
ordinary static ground and airborne samples occur separately.
Two death requests with behaviour 10 and one with 21 were accepted.

Trial RAYMAN2FIX_PONTOON_RUMBLE=1, standard mode 22 only with
Features.GamepadVibration enabled. Current matching ground/obstacle/
character, observed dynamic grounded bit pattern, authenticated model
and all four current rules and live Rayman, pontoon behaviour 1 or 2.
No proximity/idle/stale-pointer/death trigger. Approximate the
independently reported Dreamcast (30,3) request (SDL low=25679,
high=2407) via the existing shared continuous route and watchdog;
stop on loss of this support or gameplay scope. Exact animation-end
timing is not yet demonstrated: this trial is support-gated, not
a reproduction of the original reflex condition. RAYMAN2FIX_PONTOON_TRACE=1
also records custom bits at the observed contact/behaviour edges
for a future refinement. Other validated motor paths unchanged.

Owner log 20261225-132132 (build #2315) and physical confirmation:
all four pontoons produced accepted feedback, 16 start/renewal requests
(37:4, 39:5, 38:3, 40:4), 3 explicit stops and no unavailable
requests. Adjacent supported pontoons can share continuous feedback;
the 39->38 and repeated 38 contact gaps cease feedback. The user
confirmed both the perceived vibration and its intensity.
Promote the unchanged support policy and (30,3) translation to
normal mode 22 via Features.GamepadVibration (on by default); remove
the trial-only motor environment variable. Preserve explicit
historical probe modes and the optional read-only pontoon trace.
The original Dreamcast animation-end edge remains unverified;
do not claim exact animation timing from these contact logs.

## Remaining contact models — local PC inventory

The independent Dreamcast inventory at the pinned reference identifies
three other contact-reflex families: STN_varappe (climbing wall),
STN_pitibastion (bastion), STN_pont (bridge), with a reported (20,2)
request while the original reflex is active. The owner-provided
local PC scene files Ly_10, Nave_15, Bonux, Learn_10 and Rodeo_10
contain no matching model declaration in their native module-4 names.

Run tools/find_remaining_contact_scenes.py over the owner's installation
alongside inspect_rayman2_sna.py. This first-pass read-only inventory
checks complete native name records and self-referencing name pointers,
then counts named instances of exact model labels. It does NOT prove
live actor identity, actual contact, behaviour fingerprints, or motor
timing. --include-known is a positive control: independently observed
Ly_10 four pontoons and Nave_15 four nets and 37 named planks.
No decoded blocks or original assets are emitted. Request a candidate
level SNA to authenticate the native rules before implementing any
additional runtime feedback.

### Nave_10 — authenticated remaining contact models

Owner's PC inventory across 71 files: Cask_30 (climbing-wall model,
zero named instances); Nave_10 (four named walls, two named bastions,
bridge declaration, zero label-pattern instances). The supplied
Nave_10 resolves a separate bridge actor named STH_pontdroite.
Module-4 instance/mind association, model ordering and native rule
transitions agree with the independent Dreamcast inventory. Four
wall actors (17/22, personal 26,67,83,84), two bastions (21/27,
74,77), one bridge candidate (19/25,43); IDs are evidence only, not
runtime selectors. Their rule counts respectively (1,1,1,2,1,2),
(1,1,1,1,1,2,1), (1,1,0,2,1,1,2,1,1); all original rule fingerprints,
normalized internal transition targets (external references distinguished),
and DSG declaration/layout hashes are independently extracted.
Wall start switch from 2 to 5; bastion 1 to 2; bridge 8 to 7, consistent
with the reported original reflex-switch sites. Reported off switches
are 5 to 3, 5 to 4, and 5 to 4 respectively. No live trigger inferred.
Bridge 43 and bastion 74 positions are close (x/y around -165/39 and
-158/37), while the four walls are spread across the area.

RAYMAN2FIX_REMAINING_CONTACT_TRACE=1, Log=1: bounded generic discovery
with separate inventories and budgets for the three families.
Authenticate complete original rule fingerprints, local transition
targets and declaration, independent of level and actor ID.
Record fresh current collision references, ground/wall/obstacle/character,
behaviour edges, relevant contact-bit and Rayman behaviour changes,
custom-bit values on edges; no new motor output. Existing motors
unchanged. At the original trace-only stage, no additional authentication/sampling
when the trace is off. Owner test in Nave_10: climb each reachable moving wall,
cross the small bastions and bridge if accessible, jump away,
then send the journal. Only physically reached objects are considered
validated, not merely those discovered in the inventory.

Owner log 20261225-191331 (build #2319): direct-level launch
successfully grants grapple and charge in current memory, which
allowed the owner to reach wall personal 26. The trace shows two
real climbs, with Rayman behaviour 27 and surface 0x00010004 and
all three current obstacle/wall/character references resolving to
the same authenticated actor. Wall actor progression 1 -> 2 -> 5
after approximately 0.85 s; the first active interval lasts over
five seconds until release. Detached samples retain the old obstacle
pointer, and one detached sample still has wall bits; require both
current wall report and Rayman behaviour 27. Wall 5 -> 4 was seen
after release. No supported bastion contact; bridge 43 changes state
remotely, so do not activate either model by proximity.

Initial pilot: opt-in RAYMAN2FIX_CLIMBING_WALL_RUMBLE=1 in ordinary default mode 22,
respecting Features.GamepadVibration and preserving explicit probes.
Only authenticate the climbing-wall family unless the separate full
trace is requested. Require live exact attachment, current dynamic
wall bits, all three matching actor references, authenticated native
identity and original rule pointers, and wall behaviour 5. Translate
the reported Dreamcast (20,2) continuous request to SDL low=18724,
high=0, watchdog=750 ms with refresh through the existing common
motor route. Stop on release, motion end, pause, scope loss or
higher-priority effects, including damage/death. Initial activation
behaviours 1/2, static ropes, bastion and bridge remain silent in
this trial.

Owner log 20261225-193204 (build #2320) and subsequent physical
validation: two motion episodes for wall 26, with five accepted
start/renewal requests over 2532 ms and three over 1688 ms, no
unavailable requests. Both stop requests coincide with the observed
Rayman exit from behaviour 27, even with residual collision bits.
Owner confirmed perceived effect and intensity. Promote the exact
same authenticated contact and output policy to default mode 22
under Features.GamepadVibration (on by default). Remove trial
environment switch; keep optional full read-only remaining-contact
trace and historical explicit comparison modes. When tracing is off,
only the climbing-wall family is authenticated by this route.
Bastion and bridge remain research-only pending physical contacts.

### Nave_10 — bastion and bridge support pilot

The same owner log 20261225-193204 (build #2320) also contains
three fresh ground contacts on bastion personal 74, all in behaviour
2 (219 ms, 219 ms and 125 ms), and two on bridge personal 43
(1547 ms and 1875 ms). Each actual support has surface 0x00010001,
ground/obstacle/character all resolving to the same authenticated
actor, and Rayman behaviour 2 or 36. On both objects the obstacle
and character references linger after jumping: require current ground
and dynamic surface, plus standing/walking behaviour (1, 2, 36).
Bastion 1->2 and bridge 8->7 transitions occur before ground contact;
never start by proximity or state transition alone. Bridge immediately
progresses 7->6 and later 6->5, including while Rayman remains on it.
The independent reference reports bridge off at 5->4. In the first
pilot restrict bastion to the physically observed behaviour 2;
bridge allows active 7/6/5 and stops on 4 or loss of support.
Other bastion phases remain unvalidated and may require refinement.

Opt-in RAYMAN2FIX_BASTION_BRIDGE_RUMBLE=1 in ordinary default mode 22,
respecting Features.GamepadVibration and preserving explicit probes.
Require authenticated current native actor identity, all original rule
pointers/counts, and exact support. Use reported Dreamcast (20,2),
SDL low=18724/high=0, shared continuous delivery and 750 ms watchdog;
same priority behind player/vehicle/impact and prior contact routes.
Two separate motor log labels distinguish the models. The optional
read-only full remaining-contact trace is independent of the pilot.
Validated wall behaviour is unchanged. No new physical motor validation yet.

Owner log 20261226-091209 (build #2322): bridge 43 yields two
continuous episodes, 1140 ms and 2000 ms; six accepted starts/renewals
and two stops at departure. Wall feedback still works without the
former opt-in. Bastions 74 and 77 yield 15 accepted starts but
unwanted repeated stops within three real support episodes (547,
500 and 125 ms). Current ground and character remain on the same
verified actor; the surface alternates 0x00010001 / 0x00010005,
and the generic obstacle sometimes no longer resolves to the
bastion on the mixed ground+wall report. Refine bastion only:
permit the simultaneous wall bit and, only in that case, an
unmatched obstacle; still require fresh dynamic ground and matching
character on the authenticated actor, standing/walking, and b2.
A different authenticated obstacle or lost ground/character is
rejected. No timed hold/debounce or stale support after jump.
Bridge gate, motor amplitude and previously validated routes
unchanged. Physical perception still to be confirmed after retest.

Owner log 20261227-092356 (build #2323), followed by physical
confirmation of vibration and intensity: bastion 74 one support
of 484 ms, bastion 77 five supports of 484/562/656/672/937 ms.
Nine accepted start/renewal requests, six corresponding stops,
no in-contact repeated stop/restart. Bridge 43 one continuous
1953 ms episode, four accepted start/renewal requests including
behaviour 5 at the end, one stop. Both stop at departure.
All four climbing-wall actors (26/67/83/84) also delivered
accepted feedback. One 16 ms interruption immediately before
detachment from wall 83; no sustained regression reported.
Promote the exact validated bastion/bridge policy to default mode
22 under Features.GamepadVibration (on by default). Remove trial
motor environment variable, retain optional read-only contact
trace; preserve historical explicit probes and the shared motor
priority. Other bastion phases remain unobserved, deliberately
not enabled. No changes to amplitude or contact/renewal logic.

## Flying shell and Rhop shake — remaining reference sites (27 December 2026)

The pinned independent inventory (Torisutan/rayman2-pc-sdl,
889950e35dd0d968e76615415a8aaaec2b8778ee,
docs/PLAN.md and Rayman2.exe/include/GAM/Specif/RumbleSites.h) identifies
two unimplemented reference sites: MIC_Obus_Complexe normal 12/0 (PC
176 nodes, original DC request 60,1,0) and SUN_Rhop_MK1 reflex 2/0
(PC 43 nodes, original DC request 15,7,0). The previously validated
ground-shell route remains restricted to three Ride/Rodeo maps.
Other unmeasured variants/macros are not declared complete.

Owner-supplied PC Astro_00, Astro_10 and Rhop_10 SNA files plus the
existing Rodeo_10 positive control independently yield the same
21-behaviour shell model and normal rule count table. In all four:
5/0 (179 nodes, 186381A7/7D015BEC), 11/0 (108 nodes,
C0317072/E819FB56), and 12/0 (176 nodes, 9E337CFF/933ECED4).
The earlier Plane rule did not match direct removal of the DC command;
this is the actual PC fingerprint, not a reconstruction of DC nodes.
Rhop_10 independently contains a unique candidate with a 43-node
reflex 2/0 (EF33B30D/9682B948), normal count 25, reflex count 4,
reflex rule counts 3/0/2/1. All six reflex fingerprints and an
18-node normal-model anchor agree with the PC descriptor layout.
Serialized instance labels and pointers alone are not authorization;
live actual owner or boss reflex identity must be observed.

Optional RAYMAN2FIX_FLIGHT_TRACE=1, Log=1. Read-only, normal launch
policy unchanged including existing motor priority and master setting.
Scope to Astro_00, Astro_10 and Rhop_10 in foreground gameplay with
a connected controller. Sample at most every 20 ms. Separate bounded
current-owner, shell actor, boss reflex and inventory traces; periodic
bounded world walk with exact parent/sibling consistency. Authenticate
all three shell rules and complete normal count table. For Rhop require
normal/reflex tables, normal anchor, every nonempty reflex rule.
Report normal and reflex changes, current native player-slot owner,
and candidate shell ownership; no motor delivery added. A remote
actor in behavior 12 is not evidence that the player is flying it.
A reflex 2 observation is not proof of the original vibration cadence.
No game files modified. Test direct Astro_10 first: mount/fly a shell,
hold a flight for several seconds, if possible reach a landing or
collision, then exit and send the log. Rhop_10 later with the same
diagnostic: observe the boss encounter and identify actual shakes.

### Astro_10 — live ownership verified; opt-in flight feedback

Owner log 20261227-235059 (build #2326): direct Astro_10 arrival
and acquired powers verified. The same 21-behaviour shell (family/model/
personal 11/13/13 in this map) starts at normal 20, switches to 12,
then takes the actual player slot. A 31 ms sample shows behaviour 12
before ownership, so passive discovery alone would falsely vibrate.
Observed owned-flight intervals include approximately 2.47 s, 11.81 s,
11.56 s, and 18.34 s; additional intervals straddle scope resets.
It leaves 12 for 19 on collision and returns the slot to normal Rayman
behaviour 10 or fatal 21. Four verified collision HP losses
(12->9, 9->7, 7->5, 5->2), then 2->0 fatal; no native damage/death
pulse was emitted across the ownership change. Existing ground-shell
HP handoff already covers the equivalent native riding transition.

Pilot RAYMAN2FIX_FLYING_SHELL_RUMBLE=1, normal mode 22 only, respecting
Features.GamepadVibration and preserving explicit probes. Require actual
active actor and the already authenticated three original shell rules
and rule-count table in Astro_00, Astro_10 or Rhop_10. Select the DC
reference (60,1,0) only in normal behaviour 12 (SDL low=3478/high=5884,
750 ms watchdog; existing 600 ms renewal with explicit stop/restart).
Use the same shared continuous motor route, which cancels on exit,
pause, focus, scene/device loss, or finite-impact priority. No remote
shell or pre-ownership motor. Reuse the existing ground-shell exit gate
with a separate Plane state selection: old verified owner HP, max HP,
scene, device and time window; only immediate authenticated Rayman
HP loss in behaviour 10 or fatal 21 requests feedback, no duplicate
or ordinary loss-of-ownership pulse. Ground-shell gating unchanged.
Test Astro_10 physically first, including death and retry, with the
optional read-only FLIGHT_TRACE still available. Rhop reflex remains
observation-only; no new boss motor output and no default change.

### Rhop_10 — repeated live shake; opt-in feedback (28 December 2026)

Owner validated sustained flight and its intensity on Windows (log
20261228-002153, build #2327). Linux log 20261228-122404 with the
same build: 49 accepted flight start/renewal requests, five stops,
four accepted nonfatal shell impacts and one accepted fatal pulse.
Physical death perception not separately confirmed. Keep the existing
flight pilot unchanged during this final comparison.

Owner Rhop_10 log 20261228-132543 (same build): unique authenticated
boss, family/model/personal 16/19/19, not the player-slot owner.
Three reflex 1->2->1 episodes (534/567/566 ms), starting in normal
behaviour 4 and continuing until the transition to normal 16.
Other combat behaviours keep reflex 1; the third episode overlaps a
confirmed fatal Rayman event. Two earlier separate damage pulses were
accepted. The observed reflex duration is not a measurement of the
original DC motor waveform or command cadence.

Pilot RAYMAN2FIX_RHOP_RUMBLE=1 in ordinary default mode 22 only,
under Features.GamepadVibration. Unique full model authentication
using the existing bounded world inventory; validate world roots,
live identity, parent, current reflex and the active 43-node rule.
Require living authenticated player, foreground gameplay and
connected local controller; independent of logging and trace budgets.
Apply reference (15,7,0), SDL low=65535/high=0. Use the existing
750 ms watchdog and shared continuous motor, stop on leaving reflex 2.
This short strong shake supersedes weaker continuous player/vehicle
feedback; finite damage/death still take priority. No fixed 550 ms
timer, no other Rhop behaviour, no other map or explicit probe.
Physical confirmation and default promotion still pending.

### Default promotion — flying shell and Rhop (28 December 2026)

Owner Rhop_10 log 20261228-135443 (build #2328): all seven
authenticated reflex 2 episodes requested and delivered an accepted
motor start. Six episodes ended with explicit stops after 550, 566,
550, 550, 550 and 550 ms; the seventh, after 317 ms, transitioned
directly to the existing accepted continuous crush effect (five
start/renewal requests, then stop). Damage and death requests were
accepted independently. Owner confirmed both timing and intensity.
Together with the previous physical flight validation and accepted
Windows/Linux flight/collision delivery, promote the tested routes
to standard mode 22 under Features.GamepadVibration (default on).
Remove the two temporary motor environment overrides. Preserve the
optional read-only FLIGHT_TRACE, historical probes, authenticated
state and motor priority, amplitudes, watchdogs, and shell HP handoff.
Restrict the Rhop HP observation to Rhop_10 even in the default mode.
This covers the two remaining sites in the pinned reference inventory;
it does not establish exact cross-hardware waveform equivalence or
exhaustive validation of every map and branch of the console scripts.

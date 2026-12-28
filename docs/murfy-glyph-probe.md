# Native Murfy glyph probe (#70)

Historical research notes, followed by the normal-launch release candidate
below. No new public INI option. Pages 1–7 remain explicitly selected
developer diagnostics; the current branch also enables the catalogued
tutorial candidate on normal launches.

The five original byte fingerprints for handle 514 were derived from the
owner's Fix.sna/RTB. A bounded check and atomic pointer swap use the existing
native localization infrastructure on the game flip thread. No original
file, input action, script progression, or protection mechanism is changed.
The diagnostic replaces the three lines of this tutorial for the opted-in
process only. It can be installed again if the game reloads its language
table. Exit and restart without the variable to recover original wording.
Do not use the probe for normal play or save progression during the test.

## Pages

| Value | Candidates in display order | Evidence |
| --- | --- | --- |
| 1 | p, L, A, B | Visually confirmed: up arrow, boxed L, circled A and B (owner screenshot, 4 Dec 2026; build 21a2dbac). |
| 2 | R, Z, S, j | Unverified candidates for shoulder, Z, Start or stick. |
| 3 | q, r, s, t | Unverified candidates near the confirmed directional code p. |
| 4 | u, v, w, x | Optional follow-up. |
| 5 | C, D, y, z | Optional follow-up. |

These guesses are not a character map. Ordinary labels may be rendered in
upper case even when the tested code is lower case. Match by row/column.
Each page retains the validated two-by-two layout and bounded text length.
The actual appearance and safety of previously untested glyphs are unknown.
If a glyph is missing or the game crashes, stop and report it.

Test: from the Fairy Glade, reach the original tutorial that explains jump,
fire and calling Murfy. Capture the GLYPH TEST page number and provide the
runtime log. Start with pages 2 and 3. Reuse an existing save if it can
reach the same tutorial. Pages 4 and 5 are optional, only if required.
A log installation message proves only pointer replacement, not glyph display.

This PR is deliberately experimental and should not be merged as the final
feature. No game assets are distributed.

## Artwork proof (page 6)

Owner validated all five inventory pages in build dad95380. See #70 for the exact visual map. No further arbitrary character sweeps needed.

Use `RAYMAN2FIX_MURFY_GLYPH_PROBE=6` with Log=1. The native tutorial shows PS GLYPH TEST, A/B candidates and unchanged L/stick references. GameFrame can replace only the 64x64 A/B white alpha masks recognized by exact full-plane fingerprints (original, flipped, and two 4-bit quantizations). The procedural white badges contain Cross/Circle cutouts and preserve the original texture dimensions and mip chain. Unknown uploads are untouched. The proof applies to matched A/B textures for the entire opted-in process, not just this dialogue; never use it in ordinary play. Production must scope replacement to the actual tutorial glyph draw and active input device. No claim that GF-to-Glide conversion matches the candidate hashes yet. A/B might still display unchanged; send screenshot and log including MURFY-GLYPH-ART lines. Exit/restart without variable to restore everything.

## Calibration after build d891a1b0 (workflow 2192)

Owner screenshot: PS GLYPH TEST visible; A/B unchanged, L/stick intact. The log shows 23 eligible 64x64 white alpha hashes, format 12, all unmatched; two successful text substitutions. Offline comparison against the owner GF8888 masks with eight orientations and several quantization/inversion variants found no match. The actual A/B uploads may be different dimensions, formats, or transformed masks; these possibilities are not established yet.

The follow-up retains the exact original replacement guard, and adds a read-only observer at first decoded mip for square 16/32/64/128 textures with mixed alpha and mostly white visible RGB. It records dimension, format, exact alpha fingerprint and a 16x16 coverage thumbnail (maximum 192 distinct observations per size). No source pixels are committed or written to disk by the observer outside the existing diagnostic log. No approximate texture replacement is permitted. Repeat page 6 once with Log=1 and provide the log; visual result may remain unchanged. The thumbnail can help identify actual glyphs, but cannot alone authorize a production replacement. If no candidates are observed, trace the native text draw's material-to-texture route instead.

## Runtime identities (build 42406cbf)

The 66 logged thumbnails (44 at 32x32 and 22 at 64x64, all format 12) were reconstructed and inspected. In the late group, vertically flipped masks clearly show circled A (8595f940f720e25b, line 501), B (4cff9c1ac71c3bbf, line 499), boxed L (45bce4ddaae6f475) and stick (fbf8b1652eaa5ba0). The actual runtime glyphs are 32x32 rather than the 64x64 archive images. This is visual identification of runtime masks, not a byte-for-byte reconstruction of the original downsampling algorithm.

The next page-6 build permits only the two exact 32x32 format-12 A/B alpha hashes, removes the speculative 64x64 whitelist, retains the strict white RGB guard, and logs whether the observed candidate passes that guard. No other glyph may be replaced. The test is still session-wide and opt-in, not the final device-sensitive feature. Repeat with Log=1, screenshot and log. If the exact-white guard fails, inspect the candidate RGB conversion before changing it.

## Reversible art experiment (after visual success 1a328eb8)

Page 6 now uses the last observed accepted gameplay pad activity or a limited set of foreground gameplay keyboard control keys, rather than a permanently forced PlayStation mode. Idle attachment alone does not select a pad. No input is changed. The read-only runtime bridge reports 0 keyboard, 1 Xbox, 2 PlayStation, 3 generic. GameFrame marks only previously identified A/B cache entries stale on a change between PlayStation and original art, restoring from original TMU bytes; no cache-wide invalidation. The exact runtime alpha/white/size/format guards remain unchanged. Other textures are not intentionally changed. Outside foreground gameplay the diagnostic resets to original art. The test still displays diagnostic A/B on keyboard (not real keyboard instructions). Full dialogue scoping, actual key bindings and production localization remain separate work.

Test page 6 in the same game session: approach the tutorial with PlayStation, then use Xbox (allow previous pad to become neutral) and revisit the dialogue if needed, then PlayStation again. Press a gameplay keyboard key such as a direction arrow and inspect original A/B again. Log should show RUNTIME-MURFY-DEVICE changes and MURFY-GLYPH-UPLOAD playstation=true/false for both known glyphs. No requirement to stay on the same visible dialogue if it dismisses when pressing a button; reopen it in the same session. One log and two or three screenshots suffice. Do not treat this as the final production input-device policy.

## Real tutorial pilot (page 7)

Owner validated the reversible A/B artwork visually in build 7eb8123c (5 Dec 2026). Page 7 now adapts six verified original handles (478, 512, 514, 523, 525, 527) using only A/B and down-arrow D. Each has five exact original CP1252 fingerprints and a semantic key-span sequence. All other text, including accents, explicit line breaks and trailing key whitespace, is preserved. Unknown versions and generic pads retain original instructions. Original keyboard text is restored from an immutable verified copy, never from a potentially freed original pointer. The game may cache a displayed dialog: revisit the tutorial after an input change if necessary. This is still opt-in; the renderer artwork replacement remains scoped to the two known A/B textures in foreground gameplay, not proven draw-by-draw tutorial isolation. No original text or textures in the repository. No normal-mode changes.

Test with RAYMAN2FIX_MURFY_GLYPH_PROBE=7 and Log=1. Use the same first tutorial (handle 514) with Xbox, PlayStation and keyboard in one session; use a movement arrow for keyboard detection, then reopen Murphy if necessary. Check that the real text, not GLYPH TEST, appears; correct jump/fire and down-arrow recall prompts; keyboard shows its original key labels. The other five handles can be checked during ordinary gameplay, not a mandatory level traversal. Record RUNTIME-MURFY-TUTORIAL, MURFY-DEVICE and GLYPH-UPLOAD lines. Camera, triggers, swimming, world map and ambiguous vehicle controls deliberately unchanged. This pilot does not yet include all tutorials or a production default.

## Hall of Doors and additional A/B tutorials

Owner screenshot (5 Dec 2026) shows French Q in the Hall of Doors while using DS4. The exact standalone sentence occurs at handle 467, and the same line also occurs within handle 470. Neither was included in the initial six-handle pilot. The live input-family policy also excluded the already authenticated world_map context (Mapmonde). Both gaps are now addressed: selection includes foreground gameplay and world_map, and both Hall of Doors handles are catalogued. Existing p navigation glyph is unchanged, as are actual input mappings. Ten added handles: 213, 467, 470, 475, 492, 554, 555, 565, 566, 571. Sixteen total, five languages each. Table bounds follow the maximum catalogued handle. Verified locally with actual owner-provided resources: 80/80 exact source rewrites, 80/80 altered texts rejected, 80,000 stable-pointer simulated selections. No extracted text committed. The other highlighted command spans (including Ctrl, swimming, camera, J/F1 knowledge, mixed markup in 258/259, and ambiguous vehicle prompts) are deliberately not changed yet. Test only the reported Hall of Doors sentence with probe 7, DS4 then keyboard if convenient; provide log and screenshot. No need to traverse the whole game. Still opt-in, not merged or production-enabled.

## Swimming tutorial (handle 530)

Owner screenshot and log 20261205-063148 (build 761acd7a): probe 7 was active; all 16 catalogued handles changed to controller text in world_map and gameplay. A/B texture reloads observed through PS/Xbox/PS. Swimming remained original because 530 was not catalogued. Add five exact owner-source CP1252 fingerprints for 530, replacing only the unique native direction span p with stick j, the dive W/Z/Y span with L, and surface A/Q with A. For probe 7 only, known exact white 32x32 format-12 L source hash 45bce4ddaae6f475 selects procedural LT on Xbox or L2 on PlayStation. Restore original texture on keyboard/generic. Cache selection tracks full device rather than only PS bool; original bytes remain untouched. Existing page 6 keeps original L. The L texture is shared in the experimental renderer, not proven tutorial-draw scoped. The label orientation/legibility needs gameplay validation. No changes to native input, no automatic enablement, no other unknown textures replaced. Test swim dialogue with probe 7 and Log=1; check stick, LT/L2, A/Cross, optionally keyboard restoration. Do not require repeating the other sixteen tutorials.

## Expanded movement, targeting, knowledge and camera tutorials

Owner confirmed all three swimming pictograms (including L2 orientation) visually on build 27542a41. No need to retest the swimming artwork. This revision adds eight exact handles 214,466,474,482,499,521,522,528, extends 470 to include movement, and expresses 530 with the same explicit movement opcode. 25 handles / 125 locale variants. Based on the actual owner Fix.sna/RTB and existing SDL3 semantic mapping: j=stick (map selection and movement/release), T=Ctrl targeting/strafe through already validated L texture (LT/L2), u=world knowledge via the tested green up glyph (J/F1 source), K=verified five-key camera list replaced by native stick with a localized right-stick label and LT/L2. The camera deliberately shows only the existing right-stick horizontal rotation and target binding, not invented vertical control; LB/RB alternatives remain in the controller diagram. The right-stick glyph is generic and explicitly labelled to avoid confusing it with movement. The exact camera control list alone is changed; Italian post-list sentence retained. Reused the validated art paths unchanged. No new texture identifiers, no new input bindings. Existing keyboard originals remain exact, including CP1252. Local actual-resource C++17 -Wall -Wextra -Werror: 125 rewrites, 125 altered inputs rejected, 125,000 stable-pointer selection cycles. Added synthetic CTest checks for movement-only, target versus dive, knowledge, and locale-specific camera sequence rejection. Increased diagnostic text swap cap to 400 for the larger catalog. Test focus: 528 camera and 521/522 knowledge; 466/470 map movement and 482 targeting can be verified during normal gameplay. Do not require repeating every previous tutorial. Native knowledge behavior and camera label appearance still need game confirmation; original gamepad input semantics are unchanged. Vehicle-specific prompts (178,471,488,489,561,575,594), mixed cinematic formatting (258/259), and unrelated story/menu text are deliberately unchanged pending evidence. Feature remains opt-in page 7, no main merge.

## Clarity revision after build 5c77f498

Owner screenshots show the adapted green arrow but it can be mistaken for a stick or keyboard direction, and the camera list does not distinguish rotation from recentering or mention shoulder buttons. Log 20261205-091411 shows handles 521/522/528 installed and restored; DS4/Xbox/DS4 switching selects L2/LT/L2, all 120 failed_wgl fields zero. Add short localized D-pad labels before existing up and down arrow glyphs for 512/514/521/522. In French the label is "croix dir." to fit the line; a true cross-shaped directional icon is not yet available (colored native arrow identity not established), so retain the original glyph rather than globally replacing it. The camera now has three concise localized lines with distinct rotation (right stick, LB or RB / L1 or R1) and recenter (existing LT/L2 glyph). Shoulder labels are text, not newly invented texture identities. Original keyboard texts are unchanged. Exact source cap remains 126; output capacity is 160 to fit added labels, actual longest adapted output is 131 bytes. Stable family-specific buffers; equal variants share the same pointer on switching. Real source tests on exact header: 250 adapted variants, 250 mutated source variants rejected, 125000 stable-pointer cycles checking all four device modes. Layout and native renderer length compatibility need in-game confirmation. No changes to native input, cache art or other dialogues. Still opt-in probe 7. Test only the two reported dialogues.

## Charged-shot text and D-pad preparation

Owner accepted the revised prompts (build 173eb4f8). Added handles 258/259 with exact source identities in five languages, bringing coverage to 27 handles / 135 originals. These special cases only substitute the unique highlighted fire key (Space/Spazio) for native B, preserving Ly's highlighted name and all /o0:, /o400:, /l:, /E*, /p*, /d* controls. Local C++17 -Wall -Wextra -Werror with actual source resources: 270 successful family adaptations, 270 one-byte changed originals rejected, exact outputs checked for the ten newly added strings and original keyboard restoration for all 135. Cutscene display and glyph selection in the actual context remain unvalidated; existing input scope is unchanged. No speculative vehicle bindings.

Reviewed existing calibration logs: 88 distinct white-ish masks, including three arrow-like candidates bf2e5e86c1ee0985 (format 11, up), 3a309936950912b1 and bedcf356757b0da0 (format 12, down). Their usage is not established by the alpha silhouette alone, so none is added to the replacement whitelist. Prepared procedural DpadUp/DpadDown artwork with inactive arms and selected arm, unit tests; not mapped to any original texture. Extended opt-in mode 7 read-only observer to log full RGBA hashes plus 16x16 alpha coverage for small green textures, bounded to 128 distinct entries per process. Existing replacement guards and existing D-pad labels unchanged. A green icon may be tinted by the draw call instead of the texture, so this observer may not resolve identity; draw-level scoping remains open. Test during ordinary gameplay, especially charged shot if encountered; new log from the already familiar D-pad dialogues useful for calibration, no extra mandatory level traversal. No original resources distributed, no production enablement, no merge.

## Native glyph draw correlation

Workflow 2203 owner log 12a57a27 confirmed 27/27 substitutions/restorations, 14 WGL failure fields zero; green texture observer yielded a single unrelated irregular mask. The source of the arrow tint is not established. This follow-up adds read-only draw correlation, not a new artwork whitelist. On the existing native JFFTXT glyph producer route, an opt-in scoped thread-local marker is exposed while the original call runs with Xbox/PS gameplay selection. GameFrame captures that marker at triangle submission and transports it in the triangle command, because GL replay is asynchronous. At replay, the currently used texture source is decoded from original TMU memory for bounded unique small glyph samples. Logs MURFY-NATIVE-DRAW include dimension, format, exact RGBA and alpha hashes, native color-combine state, constant/vertex color, sample screen coordinate and 16x16 coverage. No native text, raw process pointers, changes to original texture bytes or extra draw/batch-flush commands. Cap 256 samples per process; no texture replacements are authorized by this observer. It can miss relevant draws if the tag is absent, source is outside the size/format filter, or cap is reached; shapes alone do not prove exclusive use. Use probe 7, Log=1, revisit already tested recall and knowledge dialogues in one ordinary session. No need to traverse other levels. Existing labels and validated artwork retained. Still experimental, not merged or enabled by default.


## Normal-launch release candidate (11 December 2026)

Owner approved moving on from the custom directional-cross artwork. The
existing localized D-pad labels plus native arrows, approved on 5 December,
remain unchanged. The reproducible down-arrow identity is evidence only;
the up-arrow identity and exclusive draw scope are unresolved. Do not add
either arrow to the texture replacement whitelist.

The current draft enables the exact existing 27-handle / five-locale
adaptation on an ordinary launch, using the existing SDL3 selection and
three fingerprint-gated texture identities (A, B and L). Unknown original
text fingerprints, keyboard and generic controllers retain original text.
No new INI option. The previously accepted gameplay and world-map scope,
native text guards, immutable buffers, and controller bindings are unchanged.
The current texture cache replacement is not proven exclusive to Murfy draws;
check for unrelated visual changes before considering a production merge.
This candidate remains in draft PR #73, not merged into main.

Unset RAYMAN2FIX_MURFY_GLYPH_PROBE for ordinary launch. Explicit value 0
disables the feature for comparison; 1–6 retain the historical diagnostic
pages and 7 retains real tutorial text with diagnostic observation.
Other explicit values are rejected. The default internal mode is 8,
not an environment value. Expensive draw/texture calibration runs only
in explicitly requested diagnostic modes with logging enabled. Known
glyph replacement and text selection do not depend on Log=1; renderer
logging respects the launcher's RAYMAN2FIX_GLIDE_PROBE switch.

Next targeted validation: ordinary launch with a supported controller,
one previously approved tutorial, then keyboard and optionally controller
again. Verify correct art and no unrelated UI changes. Repeat with Log=0
only if needed to establish that normal feature operation is independent
of logging; preserve existing log files. No mandatory traversal of all
27 dialogues, no speculative vehicle prompts, no merge until validation.


## Preserve prompt device across transitions (16 December 2026)

Owner log 20261216-203445 (559e0672) shows repeated PlayStation-to-keyboard resets at inactive context during native reloads and tutorial restoration before the next pad activity. Keep the last selected family when outside the authenticated prompt input scope; rearm activity edges on reentry. A real foreground gameplay/world-map keyboard edge or a disconnected scoped sample still selects the original keyboard text. Initial idle attachment remains keyboard. The existing 27 exact tutorial plans and all native input mappings are unchanged. Vehicle-specific instructions, including shell acceleration/exit, remain outside the authenticated catalog pending exact source and mapping verification. The helicopter comparison remains independently opt-in via mode 17.


## Shell tutorial French pilot

Owner log 20261216-204810 (build 2258) shows a single device change 0->2 and all 27 previous plans in gamepad mode. The missing vehicle text is independent of the inactive-context fix. Add the previously inventoried shell handles 471 and 561, permitting only the exact normalized visible French sentence from the screenshot and the two native highlighted key spans in order: Space (fire, B/Circle), Q (jump, A/Cross). Preserve markup and keyboard restoration. Other locales, other vehicle sentences and mismatches remain untouched; log bounded source identity for both candidate handles. The raw original localization fingerprint still needs confirmation. Also allow accepted activity in verified menu/pause contexts to establish the family before the first tutorial; no change to gameplay input delivery. No merge to main.

## Exact vehicle and slide instructions (21 December 2026)

Reconciled the two owner-provided Fix.sna variants by their module-14
localized text tables and all 27 previous exact tutorial fingerprints.
Replace the earlier approximate French-only shell recognition with exact
EN/ES/IT/DE/FR identities, including the actual flying-shell handle 471
(direction + Ctrl), which is distinct from the ground-shell handle 561
(Space + jump). Add 178 (Ssssam tow: jump and accelerate), 575 (slide:
accelerate/brake), and 594 (slowdown). Direction-specific key spans use
the existing stick glyph with localized up/down wording; 594 ES/IT/DE
already have a native directional glyph and keep their original wording.
Reuse existing jump, fire, target/strafe and analog movement routes.
The input system and all glyph artwork are unchanged. Vehicle-specific
consumption and on-screen line layout still require hardware testing.

Keep the Baby Globox race instructions 488/489 unchanged: the rapidly
alternating left/right key events and race retry/exit Enter/Escape have
not been tied to the gameplay SDL3 routes. Do not assign arbitrary
controller controls to them.

32 handles, 160 exact source fingerprints. Local C++17
-Wall -Wextra -Werror: existing and new synthetic checks pass;
320 real-source family rewrites and 320 altered inputs rejected;
160,000 simulated stable-pointer selection cycles with unchanged
keyboard/generic originals. Longest adapted output 131 bytes, within
the existing 160-byte capacity. No original source strings or assets
added to the repository. Normal launch, same device selection.
Test flying shell with left stick and LT/L2, ground shell acceleration
and dismount with B/Circle and A/Cross, tow/jump and slide directions
when encountered; verify both actual controls and text layout.

## Baby Globox shoulder and result prompts (22 December 2026)

After owner confirmed stick alternation moves the runner, support digital shoulder aliases and add exact five-locale handles 488/489. Handle 488 validates the original ordered direction key spans and uses a concise localized alternation instruction with L1/R1 or LB/RB highlighted text (as in camera instructions; no verified shoulder-specific art). Keep stick and D-pad input as alternatives. Handle 489 validates the localized Return and Escape spans, including the unclosed final ESC highlight in ES/IT/DE/FR, and replaces only those keys with the existing A/B or Cross/Circle glyphs. Keyboard/generic selection restores the exact immutable original. No new texture identifiers.

34 handles / 170 exact originals: 340 family adaptations, 340 mutated originals rejected, 170,000 stable-pointer cycles, longest output 131 bytes. Synthetic text checks and full host SDL3 input policy suite pass. Verify shoulder alternation and both retry/exit buttons in Bonux on normal launch, with Log=1; check that keyboard restores the original prompts. Controller-specific result behavior, shoulder playability and visual layout are not yet confirmed on hardware.

### Bonux start and native pause wording

Handle 488 now also shows the South glyph to start and retains the
shoulder alternation instruction. Handle 489 describes retry via South
and the native Pause menu route for leaving the race via East, rather
than implying direct exit. Exact original validation and immutable
keyboard/generic variants are unchanged. All five localized variants
were checked against the owner source: 340 family adaptations,
340 altered originals rejected, 170,000 stable-pointer cycles,
maximum output 131 bytes. No level/texture data is included. Rendering
and the native exit option require the owner's in-game validation.

### Bonux original pause route retained (23 December 2026)

Owner explicitly prefers the native pause/options menu to the experimental
direct result exit in #2278. Restore the earlier localized wording of
handle 489: South retries, East opens the Pause menu to quit. Start also
opens Pause, and the original keyboard text remains byte-identical.
No new art or glyphs; all five locales retain exact source fingerprints.

## Live device changes in already-visible tutorial text (28 December 2026)

Owner confirmed that Xbox and PlayStation artwork changes immediately, but
switching to keyboard leaves controller prompts on the visible dialogue
until it is reopened. The localization table alone cannot refresh the
native display list: JFFTXT stores a direct string pointer in each entry.
The native initialization and add-text functions have identical fingerprints
in both supplied executable variants (CD and approved runtime). The
50-entry display array is at RVA 0xE1080, with 0x1C-byte records;
only the first pointer in each record is eligible for substitution.

On an input-family change, run the existing authenticated localization pass
at the next flip, rather than waiting for its periodic refresh. After the
table slot is verified and any required atomic update succeeds, compare and
swap the retained display pointer only if it equals that exact authenticated
native source or one of its immutable per-handle/per-locale Fix variants.
Validate the executable identity, native function fingerprints and writable
image data span before cache access. Never retain a raw native address across
passes, search arbitrary memory or restart the dialogue; positions, opacity,
animation fields and input mappings remain untouched. Unrecognized layouts
leave the cache unchanged. All original and controller text buffers retain
process lifetime, and the previous probe-disable option remains available.

Host tests cover native keyboard -> Xbox -> PlayStation -> keyboard (and
reverse), family-specific strings, generic mode, unchanged pointers and
rejection of unrelated/uninitialized pointers. In-game verification still
required: alternate all three devices while standing on one Murfy stone,
without closing/reopening its message; confirm no flicker or restart.
Log=1 emits RUNTIME-MURFY-LIVE-LAYOUT and RUNTIME-MURFY-LIVE-CACHE events.

### Owner test 2331: 2D hypothesis rejected for the visible dialogue

Log 20261228-151513 records keyboard selection and all 34 original table
substitutions, including handle 514; verified JFFTXT layout but zero
LIVE-CACHE replacements. The owner still sees controller prompts. Retain the
next-flip table update, drop the unproven JFFTXT cache writes. No change to
device selection, artwork, or input routes.

The PC engine also has a distinct TextAffiche path: it generates text
channels in a native Always object and returns early once its saved cursor
reaches the string length. To distinguish retained 3D geometry from a copied
2D string before attempting a native refresh, add explicit
RAYMAN2FIX_MURFY_LIVE_TRACE=1 tracing (Log=1): validated resolver, five
formatter callsites, and actual JFFTXT draw call. Native original functions
and 30-slot registry authenticated against both supplied executable variants.
Record handle, device, exact bounded string fingerprint, native slot,
build/lookup counts, cursor, delay/event and completion; never publish
actual game strings or raw pointers. The tracing hooks forward all original
arguments unchanged. No writes to actor, glyph channel, dialogue timer,
script state or 2D display entries. Default launch doesn't install these
hooks. This build is diagnostic, not yet a keyboard refresh fix; repeat the
same Murphy stone with Xbox -> keyboard -> DualShock -> keyboard.

### Owner test 2332: native TextAffiche retention confirmed

The 20261228-153205 log captures handle 514, slot 0, exactly one resolver
and formatter call, complete cursor 131, delay/event zero. Xbox -> DS ->
keyboard continues to render the originally built geometry; changing
the localization pointer is insufficient.

Opt-in RAYMAN2FIX_MURFY_LIVE_REFRESH=1 (implies the trace): after the
verified localization table changes, compare its selected immutable
variant with the captured static TextAffiche source. For complete,
left-aligned, non-event/non-delayed strings using only known static
formatter tags, guard the exact live actor, channel array, active
glyph pool ownership, capacity and lack of other animation resources.
Refuse ambiguous or unsupported actors. Use the original native
deinitializer, full formatter and child matrix propagation; retain
the same actor, root transform, script variable, slot, timer and delay.
Synchronize its completed cursor to the replacement length only
following successful formatting. No change to source files or artwork.
Test repeated Xbox -> keyboard -> DS -> keyboard without leaving the
first stone, then leave/reopen once. Inspect REFRESH rebuilt/refused
and verify absence of duplicate or misplaced letters/crashes. Keep
the refresh off by default until the owner validates it.

### Owner test 2333: remove the general animation cleanup dependency

Log 20261228-165315 shows both live transitions refused by animation-80.
The native deinitializer resets more than text channels, including a
16-bit animation index. Do not waive that guard while continuing to
invoke the general deinitializer. Instead, authenticate the entire
active glyph list and its exact parent, verify each writable link and
pool reservation, detach only those children, use the fingerprinted
native glyph-pool release and native channel-array free, then use the
same verified formatter and matrix propagation. Preserve the animation
index and other non-channel state. All remaining refusal checks apply;
no general actor rebuild, no default enablement before physical testing.

### Owner test 2334: account for the normal dormant lookup allocation

Log 20261228-173006 confirms handle 514 switches its selected table source
but the refresh was refused by animation-9c. The PC clone routine allocates
this separate six-byte-record animation lookup table as part of normal
object creation. The previous +80 dword guard also conflated the 16-bit
active link count with the lookup capacity at +82. On both executable
variants, authenticated end-state +8e bypasses animation updates, and
inactive event flag +cb bypasses the associated event stream. Permit only
a readable, independent, bounded cache with zero active link count;
preserve it without writing or freeing it. Keep all existing verified
child list, pool and other animation resource checks. Report exact
preflight failure stage and number of verified glyphs rather than a
generic chain refusal. Live refresh remains opt-in.

### Owner test 2335: promote the guarded live refresh

Romain confirms the live Murphy correction works. Log 20261228-184925
records handle 514, slot 0, device 0, result=rebuilt, bytes=125,
old-glyphs=83, builds=2, cache-capacity=1. The next observation confirms
the replacement cursor=125, unchanged timer=28410 and still one lookup;
the same native dialogue remained open.

Enable the validated static TextAffiche path by default, independent of
Log. Keep the existing actor identity, static-format, completion, native
code, cache and glyph ownership preflight unchanged. Only the six
resolver/formatter callsites are necessary in production. The unrelated
JFF draw observer is now explicitly diagnostic-only with
RAYMAN2FIX_MURFY_LIVE_TRACE=1; do not read the native dialogue registry
when no tracked tutorial is alive. Emergency opt-out
RAYMAN2FIX_MURFY_LIVE_REFRESH=0 retains the original table substitutions
without refreshing displayed text; explicit 1 is still supported.
Owner test the default launch without research environment variables
before merging.

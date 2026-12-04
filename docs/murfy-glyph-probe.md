# Native Murfy glyph probe (#70)

Developer-only experiment; no new public INI option. Standard executable
with `RAYMAN2FIX_MURFY_GLYPH_PROBE=1` through `5` and Log=1. Without a
valid single-digit value, normal behavior remains unchanged.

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

# Native Murfy glyph probe (#70)

Developer-only experiment; no new public INI option. Standard executable
with `RAYMAN2FIX_MURFY_GLYPH_PROBE=1` and Log=1. Without the environment
variable, normal behavior remains unchanged.

The five original byte fingerprints for handle 514 were derived from the
owner's Fix.sna/RTB. A bounded check and atomic pointer swap use the existing
native localization infrastructure on the game flip thread. No original
file, input action, script progression, or protection mechanism is changed.
The diagnostic replaces the three lines of this tutorial for the opted-in
process only. It can be installed again if the game reloads its language
table. Exit and restart without the variable to recover original wording.
Do not use the probe for normal play or save progression during the test.

Candidates: p (known from PC direction instructions), L (community text
example of uncertain edition), A and B (hypotheses). The probe displays
their ordinary labels beside their /o800: formatted forms, using the
native renderer. No candidate except p is known to be supported on PC.
If a glyph is missing or the game crashes, stop the test and report it.

Test: from the beginning of the Fairy Glade, reach the original tutorial
that explains jump, fire and calling Murfy. Capture the GLYPH TEST screen
and provide the runtime log. A log installation message proves only that
the pointer was replaced, not that the formatter used it or displayed a
specific glyph. If the screen is unchanged, inspect caching/lookup timing
before changing more handles.

This PR is deliberately experimental and should not be merged before
visual validation. No game assets are distributed.

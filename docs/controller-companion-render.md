# Controller companion: native render-stage experiment

The owner's log 2026-12-01 15:57:32 records MENU visits with 330 frames/0
source corrections and 396 frames/63 corrections; Pause 558/558.
Source conversion is therefore not a per-render positioning guarantee.

Offline disassembly of the owner's rayman2(5).exe (SHA256
9bae484bd84a4afad8d4e7b1bb30a85ce1ce2367f8451463696eabab28a72713,
timestamp 0x3807B68B) confirms:
- 0x45B9B0 adds a superobject with flag 0x20 to the list at 0x514E20
  (count 0x4B98DC, max 32).
- 0x45CC80 traverses the list; 0x45CCE6 calls 0x45CA30 once per root.
- 0x45CA45 calls 0x45C000, which passes actor+0x20's local matrix
  to 0x45B890. That function synchronously multiplies it into a native
  owned camera matrix stack of 88-byte entries.
- 0x446590 copies translation to matrix offsets +4,+8,+12; type 4 is
  independently established in the verified procedure 409 branch.
  The original root draw also uses a separate global matrix for
  culling/lighting. This experiment does not change it.

Cross-check: Torisutan/rayman2-pc-decomp HIE/HieDraw.c, HIE/HIE_types.h
and POS/POS_types.h. See docs/menu-cursor-scene-graph-offline.md for
the two relocation-checked links to YAM_CurseurMenu_I1 and
ARG_CurseurMenu and independent (2,11,11) type tuple in menu.sna.

The experiment hooks only the root dispatch and its camera push
callsite, with exact byte signatures and the approved PE layout.
A target must be an actual registered superimposed actor drawn
through the dedicated UI viewport, on the authenticated MENU
controller page, with both live reciprocal name links and type
tuple. No arbitrary scene memory is changed. The temporary matrix
copy replaces only translation in the camera stack. The original
source correction remains as fallback until the new render path
is visually verified. No changes to Pause.

The screen-plane solver uses the native inverse projection at
depth .015 (observed source depth), verifies the actor translation
lies near that plane, and moves only along its vertical basis.
The visual-center target comes from title bottom 17% and panel
top 284/768. A provisional .065 mesh-origin offset is based on
successful source-adjustment screenshots, not measured mesh bounds.
No assumption of confirmed visible actor identity, exact visual
centering, culling correctness or cross-aspect validation is made.
No game assets distributed. Runtime evidence must establish
RUNTIME-CONTROLLER-RENDER applied=1 and repeated visual consistency.

## 1 December follow-up — actual composed camera matrix

The owner log at 16:37:08 confirms 3,011 identity matches in 3,011 MENU frames across six visits, but zero successful projections. PAUSE source positioning succeeded 1,560 times in 1,562 frames. The original root hook and live name links are therefore established; the fixed-plane solver is not. CD disassembly at 0x471184 and 0x45C030 confirms procedure 409 writes the global matrix and derives a local matrix through the parent inverse. The previous code incorrectly assumed that local translation could be directly compared with a fixed world-space inverse-projection plane.

The new implementation calls the original camera push first. It verifies the native stack count 2 and exact current entry pointer (0x514F38), then projects the composed translation using the real viewport and camera mode, scale, center and depth (see GLI/Proj.c, GLI_xSerialProjection). It changes only the transient camera-stack Y component; the native pop discards it. Signature checks include the stack initializer and pointer update. Diagnostics distinguish stack/camera/projection refusal and report actual camera coordinates. The shared visual target is the center of the title/panel gap; the validated PAUSE formula is unchanged, with the MENU model offset remaining provisional. Old source fallback retained until visual validation. No game resource changes. The visible actor center is not yet measured from actual mesh bounds.

## 1 December follow-up — model center rather than root pivot

The 17:21:44 log reports a repeatedly identified root with camera mode 103 and translation (0.13467, 0.10936, ~0). All 119 matched render calls at each 120-frame checkpoint refused projection. The native source cross-check confirms mode 103 is perspective, not orthographic: GLI/Camera.h and GLI/Proj.c use a positive near plane and divide by Z. Clamping or substituting a made-up depth would not represent the mesh. HIE/HieDraw.c uses an actor bounding sphere for culling; HIE/HIE_types.h, GEO/GEO_types.h and POS/Position.c establish the sphere layout and column-major matrix transform. GLI/Object.c also establishes that ordinary geometry copies the composed camera stack. The new experiment reads the actor's native sphere when present and not flagged as a box, transforms its center with the actual composed matrix, and projects that point only if it is beyond the actual near plane. It shifts the transient root Y by the model-center delta, with the shared visual-center target (no provisional origin offset for this route). Original guarded origin and source routes remain fallbacks. If the sphere is unavailable, invalid or not projectable, bounded diagnostics report camera coefficients, sphere and local/global/first-child translations. PAUSE is unchanged. Visual verification remains necessary; the sphere is a model-bound proxy, not a measured visible pixel centroid. Reference: https://github.com/Torisutan/rayman2-pc-decomp/tree/7dcebffe738fcfb75c5bfcccd8df90ac73e11d2f/Rayman2.exe

## 1 December follow-up — actual Glide submission census

The 18:53:39 Wine log reports a linked cursor root with flags 0x29, no readable sphere or first child, local/global position (-0.12120,-5,0.10936), and camera pivot Z approximately zero despite near=0.25. At the 120-frame checkpoint 119/119 render projections were refused, and no source correction occurred. The root identity is proven, its visible geometry is not. The speculative camera-stack write hook is therefore no longer installed. The validated root callsite now scopes each registered root (including the other root) to a thread-local, bounded read-only geometry census. The pinned GameFrame draw.rs forwards prepared, non-culled triangles' normalized top-left XY coordinates synchronously to fix.dll during Debug.Log=1; the original draw command is forwarded unchanged. Logs report root kind/type tuple/flags/child count and triangle count and bounds. Deferred rendering or geometry submitted outside this root dispatch is not attributed and may require a separate native submission probe. No raw pointers, geometry dumps, assets, per-frame scene modifications or Pause changes. Existing source correction remains as fallback. No claim of visible butterfly identity until the next evidence.

## 1 December — four-triangle visible candidate

The 19:11:43 Wine log has 29 paired samples across three visits: (2,11,11) produces zero triangles in every sample, while the other root (kind=2, type tuple 10,10,65536, flags=0x21, one child) produces four non-culled triangles in every sample, with varying normalized bounds. This strongly identifies the visible companion candidate; the displayed result still requires visual confirmation. The new implementation scopes only that structurally validated root to a private GameFrame begin/end pair. It records the exact four triangle command indices under the queue mutex, verifies that no flush or unexpected draw occurred and the observed geometry is plausible, then translates their prepared Y coordinates together to the shared panel/title center. Other commands, draw order, X, UV, depth, texture, animation, and native scene state stay intact. No one-frame lag; first frame can be corrected. No correction if any guard fails. The original MENU script Y fallback is disabled to avoid competing transforms; PAUSE source placement is unchanged. Diagnostics only use Debug.Log=1; the actual correction is independent. Native viewport must be 1024x768; physical desktop resolution is independent. Bounding rectangle center may differ from the visible alpha centroid.

## 1 December — preserve native flight after visual validation

The 19:26:35 session and screenshot confirm the four-triangle candidate and position. At the 120-frame checkpoint of each of three MENU visits, 119/119 render corrections succeeded. The 52 logged native samples show varying center Y (0.420655..0.574830) and varying heights (0.14649..0.20158). The exact per-frame center lock necessarily cancels native vertical translation, even though relative vertex shape remains animated. Replace the exact lock with a visit-local exponentially tracked baseline (0.85 s time constant) and smoothly compressed native residual (nominal gain 0.7, bounded to +/-0.025 of native viewport height). First valid frame is centered; leaving the controller page explicitly resets the baseline even when logging is disabled. A gap over 250 ms resets it too. Preserve X and all relative triangle geometry; no artificial sine wave, no changes to native animation timing, PAUSE or game state. Test equal native movement at different initial positions, bounded amplitude, reset after a gap, and convergence for steady drift. The tuning is provisional pending motion validation in the game.

## 1 December — 19:40:34 Wine validation

Four completed MENU visits report 700/701, 186/186, 635/635 and 3403/3403 successful geometry corrections (4924/4925). The only refusal occurs on the first frame of the first visit: bounds 0.43732,0.55558..0.55438,0.69621, native center 0.625895, requested center 0.26990. The displacement is -0.355995, just beyond the prior 0.35 limit despite all structural and shape guards passing. Expand only this displacement limit to 0.45, retaining all other guards and the existing motion tuning. Add the exact observed bounds as a regression case and execute the extracted production Rust geometry/motion tests on Linux using the existing unittest harness. The previous log did not measure rendered motion amplitude, so add debug-only per-visit aggregate native and corrected center ranges. No visual animation verdict is inferred from this log alone. PAUSE is unchanged.

## 1 December — 19:59:25 motion tuning

Two completed MENU visits report 510/510 and 521/521 successful root corrections, with no render refusal. PAUSE reports 414/414 source corrections. At frame 120 of visit one, native center Y spans 0.40417..0.55086 (158.43 px at 1080p), versus corrected 0.24548..0.29180 (50.03 px, 31.6% of the native excursion). Visit two spans 0.42554..0.56413 versus 0.24514..0.28461 (28.5%). The user still perceives slight restriction. Keep the 0.85 s drift baseline and all structural/position guards, but replace gain 0.7 plus early tanh compression with unity gain for residuals within +/-0.020, then a continuous smooth knee with 0.020 headroom (maximum +/-0.040). At 1080p this permits up to 86.4 px peak-to-peak versus 54 before; actual measured motion will depend on native residuals. Native vertex deformation, X, textures, depth, timing and PAUSE remain unchanged. Unit tests cover exact small-motion gain, symmetry, monotonicity, continuity, bounds and retained existing visit/reset tests. New tuning requires visual validation; it does not claim complete restoration of the original flight trajectory.

## 1 December — rigid-offset comparison after visual rejection

The 20:16:58 Wine session reports 792/792 and 242/242 successful geometry corrections, but the owner rejects the animation as unnatural. At the second 120-frame checkpoint, native Y is 0.39233..0.53328 whereas corrected Y is 0.22990..0.26999 (152.23 versus 43.30 px at 1080p). The current adaptive baseline and compression distort the temporal trajectory even with unity small-motion gain. For the next comparison build, eliminate both mechanisms. Capture a single normalized-equivalent pixel translation from the first valid root draw of each MENU visit and keep it constant until leaving the page; no time-based resets, gains, clamps or phase changes. Keep the existing root, command, viewport and native geometry guards, and let normal renderer clipping handle large translated excursions. The test asserts that interframe differences are unchanged using both measured 120-frame center ranges. The diagnostic reports the fixed applied offset and reads the real visible root/first-child local and global matrix translations at the existing capped geometry samples, without writing those matrices. This is a comparison build, not a confirmed final layout: the measured second visit would yield a minimum corrected center of 0.12895 under a first-frame rigid translation, so title overlap is a known possible consequence. The goal is to distinguish natural flight from placement drift and identify a source anchor without further arbitrary animation filters. PAUSE remains unchanged.

## 1 December — restore native MENU presentation

Owner requested the original butterfly above the menu heading, as on VIDEO, instead of continuing to tune custom animation. Remove the MENU root interception, camera-stack experiment, triangle trace export, per-visit queue translation, private Glide begin/end exports and motion probes. Leave GameFrame's upstream draw queue untouched. Preserve the native CONTROL heading's original glyph coordinates rather than forcing it into 12..17%; keep native calibration-body suppression and the custom controller panel. The existing PAUSE source placement and title remain exactly as before. The MENU source helper explicitly refuses any butterfly Y correction. The Linux tests now assert unchanged MENU title coordinates and untouched native companion Y across both actor routes. This is the native-behavior baseline, not a proof that the original calibration script positions the butterfly above the heading; the user must verify that in-game. If its native target differs from VIDEO, inspect the native script's menu target rather than reintroducing per-frame vertex filters. The old diagnostic history above is retained for reference.

## 1 December — native CONTROL destination, no render interception

The 22:10:03 log confirms the native baseline is active (no root/Glide translation hook, zero MENU source adjustments), but the screenshot still shows the butterfly over the retired calibration body. The owner's original Menu.sna was recovered from the previously uploaded resource and decoded read-only; its SHA-256 is 73e754887d85954ee611b6fbff118293fa9f264f5f165c3e9b2823176998ecbb. The known controller model at static 0x079209A8 has 27 normal/7 reflex behaviors; normal3 script2 has 1383 nodes and verified shape 0xa73cf7f2ab1a2b17. The CONTROL entry branch starts at node 838 (V17==2); it initializes title/body V13[0]=150, V13[1]=500 and cursor V16[0]=150, V16[1]=500 (literal nodes 904/909), sets V17=V19=V20=1 (925/928/931), then assigns V53=V15[V17] and V54=V16[V17] (932..941) before transferring to normal21/reflex0 (1059..1061). Reflex0/script2 derives navigation differences from V15/V16 and updates V53/V54. Thus the original selection targets the calibration row at Y=500. Change only V16[1] to the existing native heading-row value 150 in the existing authenticated private clone, before VIDEO compaction. Do not edit the text V13, actor matrices, interpolation, input selection, PAUSE, or disk resources. Guards check the branch, both array assignments, selection singleton, V54 assignment and relocated transfer pointers. Test exact one-scalar mutation and preservation through existing compaction. Expected native cursor position is near/above CONTROL title, as on VIDEO; this visual inference is not yet validated. The separate normal23 calibration-return script also initializes V16[1]=500, but that route is intentionally blocked by the current controller UI; no change to it without evidence it is reachable.

## 1 December — align CONTROL with VIDEO native heading

The 22:23:08 session confirms the previous private script copy was installed, with CONTROL native glyphs at Y=15..20% and the butterfly above the title in the supplied screenshot. Read-only inspection of the original hash-verified Menu.sna confirms normal3/script2 CONTROL handle 373 at node864, V13[0]=150 at node884, and V16[0/1]=150/500 at nodes904/909. VIDEO's original normal5/script1 heading uses V13[0]=200 at node65 and V16[0]=200 at node105. The screenshots are consistent with VIDEO at 20..25% and CONTROL at 15..20%. Set the three validated CONTROL literals to 200 in the existing private clone before VIDEO compaction. This lowers both title and native cursor destination by five percent relative to the preceding build (54 pixels at 1080p), retaining their relative placement, original glyph size, native animation, panel geometry, and PAUSE. Regression tests verify exactly three scalar changes, unchanged calibration text body, preservation through compaction, and fail-closed guards. Visual alignment remains to be verified in game.

## 1 December — PAUSE CONTROL native heading/firefly

Read-only inspection of owner-supplied Fix.sna SHA256 0a1a9a86d20cb69f978e7c897a511cdb77c2c948149669e5a34ec1c74da21147 identifies the existing 23/6 Pause model at static 0x022A2214. Normal9/script1 VIDEO sets V11[0]=V14[0]=200 (nodes 65,105). CONTROL is entered through normal6/script2 (1303 nodes, shape d201f1c8bc668803, 3 scripts total), or returned to via normal19/script0 (278 nodes, shape e6ae9c2e2a76c639, one script). Both set V11[0]=150 (text), V14[0]=150 and V14[1]=500 (companion targets), V17=2/V16=1 and V47=V14[V16], before native transfer to normal17/reflex2. The exact literal nodes are 844/864/869 and 119/139/144, respectively. Set them to 200 in authenticated private clones, integrated into the existing transactional Pause script install and restore. Verify text handle373, source ASTs, selection and relocated transfer pointers. Remove the CONTROL-only source coordinate remap and the forced PAUSE title band 12..17%. Leave the separate VIDEO companion lift and VIDEO scripts untouched; the user's reference VIDEO appearance remains unchanged. No original resource writes, actor matrices, interpolation or panel changes. Tests check exact three-scalar changes per path and fail-closed rejection. Actual relative visible firefly placement requires visual verification because the existing VIDEO-specific lift remains in VIDEO only.

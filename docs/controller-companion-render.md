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

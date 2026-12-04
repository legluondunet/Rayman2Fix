# Rayman2Fix — roadmap

Maintainer scope decision, 4 December 2026.

## Release blocker

- [#69 — Standalone installation from original CD media](https://github.com/legluondunet/Rayman2Fix/issues/69).
  Resolve the supported CD installation path before the first public 1.0.0 release.
  Preserve the validated GOG workflow.

## Approved enhancements

The following three enhancements are approved for investigation and implementation.
Suggested work order (not a commitment to include every enhancement in 1.0.0):

1. [#70 — Dynamic keyboard and gamepad prompts in Murfy tutorials](https://github.com/legluondunet/Rayman2Fix/issues/70).
   Prefer native localized resources and preserve validated input behavior.
2. [#71 — Optional SDL3 controller rumble](https://github.com/legluondunet/Rayman2Fix/issues/71).
   Prefer native event semantics where available, with an off switch and safe device lifecycle.
3. [#72 — Improved 3D texture filtering in GameFrame](https://github.com/legluondunet/Rayman2Fix/issues/72).
   Preserve UI/loading artwork and original rendering intent; compare actual image quality and performance.

These enhancements are independent of #69. They are not designated as release blockers.
Exact algorithms, settings and release assignment remain subject to evidence and maintainer approval.

## Not selected

Do not initiate work on these proposals without a new maintainer decision:

- Controller remapping.
- Skipping additional cinematics.
- HD replacement texture packs.
- Shadow enhancements.
- Resizable windowed mode.
- Vulkan backend.
- Dedicated ultrawide support enhancements (retain existing aspect-ratio handling).

## Explicitly excluded

Save states / instant saves for the native PC game. Preserve the original save system.

## Maintenance policy

Issue [#65](https://github.com/legluondunet/Rayman2Fix/issues/65) remains a reference for historical engine defects.
Investigate only reproducible player-visible bugs; do not reopen exhaustive historical test matrices.
Reuse common CD/GOG runtime validation and perform targeted checks for new features.
Keep one standard executable per necessary build. No public release is authorized by this roadmap.

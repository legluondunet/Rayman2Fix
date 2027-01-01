# Rayman2Fix — roadmap

Maintainer scope decisions, updated 1 January 2027.

## 1.0.0 release preparation

- GOG offline edition only; the verified GOG fresh installation and repeat
  launch passed owner tests on Wine 11.23 (build #2341).
- Installer error dialogs and private-console handling approved and merged (#98).
- Finish GOG-only scope/documentation, final native Windows smoke test and
  release candidate audit. Publication requires maintainer authorization.

## Deferred edition support

- [#69 — Standalone installation from original CD media](https://github.com/legluondunet/Rayman2Fix/issues/69):
  deferred to a future version, not a 1.0.0 release blocker. Preserve the
  historical code and the independent CD research branch/PR #97.

## Approved enhancements

- [#99 — Optional Dreamcast-inspired extras](https://github.com/legluondunet/Rayman2Fix/issues/99):
  test the opt-in cave butterflies before the GOG release audit. Defer the
  purple Lum until there is a route to Globox Village. The PC scene lacks
  the landing ledge and the village entrance.
- [#103 — Globox Village and the five Dreamcast bonus destinations](https://github.com/legluondunet/Rayman2Fix/issues/103):
  investigate the route from The Woods of Light, local import, progression
  and return trips after 1.0.0. Track Globox Disc, Weblums, Pyralums, Lift
  and Invade separately from the butterfly test.

## Completed and deferred work

- [#70 — Dynamic keyboard and gamepad prompts in Murfy tutorials](https://github.com/legluondunet/Rayman2Fix/issues/70): validated and closed; live refresh enabled by #96.
- [#71 — Optional SDL3 controller rumble](https://github.com/legluondunet/Rayman2Fix/issues/71): validated and closed; optional effects enabled by #95 and #96.

- [#74 — Loading illustration filtering and startup logo pacing](https://github.com/legluondunet/Rayman2Fix/pull/74): merged after owner visual validation on 8 December; Lanczos3 and 1500 ms default retained.
- [#72 — 3D texture filtering](https://github.com/legluondunet/Rayman2Fix/issues/72): suspended after insufficient visible improvement. Preserve experimental work; do not integrate.
- [#75 — Offline AI artwork regeneration](https://github.com/legluondunet/Rayman2Fix/issues/75): removed from Rayman2Fix scope by maintainer. Real-ESRGAN logo and loading-art results rejected; diffusion research not validated. Possible separate complementary project. No model or inference runtime in the installer. Preserve optional local HD logo support.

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
Reuse common runtime validation and perform targeted checks on the supported GOG edition.
Keep one standard executable per necessary build. No public release is authorized by this roadmap.

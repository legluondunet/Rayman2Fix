# Experimental retail CD launch — WoW64 stage 1

This branch is for the single CD edition investigated in issue #69. It is not a public release or a claim that the CD can operate without its original media.

The owner-supplied CD and local WoW64 compatibility sample are exactly SHA-256 locked. The sample is generated locally by the existing unSafeDisc diagnostic script; no game executable or assets are included in this repository. No CD authentication or resource checks are removed by this launcher change.

## Static audit (2026-12-29)

Both the original CD image and the GOG image match all 25 existing code signatures and 3 writable-slot signatures in the shared runtime diagnostic. The CD PE has 3 sections and SizeOfImage 0x117000; GOG has 6 sections and SizeOfImage 0x1D7000. Several runtime features explicitly require the latter layout. Matching this subset is not proof of complete runtime compatibility.

Stage 1 thus uses Rayman2Fix's verified installation, generated local ubi.ini, GameFrame, audio initialization, presentation and logs, with fix.dll injection deliberately disabled. Keep the CD physically mounted in the supported Windows/Wine environment; do not create a 32-bit Wine prefix. Test with keyboard. Do not use direct-level or no-verify launches in this mode. Stage 2 will require an independent review of the remaining runtime hooks before activation.

## Opt-in test, separate installation only

Use a fresh launcher directory, not the stable GOG or existing CD installation. Place the owner's original ISO/CUE files and local `Rayman2-PE32-test.exe` (the Test E result) next to the experimental launcher. Set `RAYMAN2FIX_EXPERIMENTAL_CD=1` when invoking the normal verified install/launch path; the default workflow rejects the sample. The launcher retains the original as `game/rayman2.exe.bak` and verifies the existing file and executable receipts as usual. The original CD is still required at runtime.

The original CD executable reads the Windows-directory UbiSoft/ubi.ini, unlike the GOG portable path. For a test use a separate ordinary 64-bit Wine prefix with a visible original CD and copy the launcher-generated `game/ubi.ini` to that prefix's Windows/UbiSoft configuration **after** `--install-only`. This is a temporary validation procedure, not a supported final installation workflow. Do not overwrite another application's or the stable prefix's configuration. A proper portable configuration solution is required before release.

## Stage 1b — optional initial cinematic skips

The next experimental build reuses the established native Jail_20 keyboard skip
and guarded Learn_10 F248 director route in an explicit CD-only initializer.
It independently verifies the exact CD sample and loaded PE layout, installs
only the camera/frame-flip event sources with their original arguments,
and reuses the existing intro state guards. It does not initialize the
full runtime: Hor+, HUD, audio, SDL3, vibration, menu hooks and direct-map
launch remain inactive. CD checks and original files are untouched.

The ordinary `[Features] SkipCinematics=1` (default) enables the pilot;
`SkipCinematics=0` restores the unhooked stage-1 launch. The existing hidden
Learn_10 opt-out still applies. Press Space, Enter or Esc in Jail_20, then
test the guarded automatic Learn_10 skip. Runtime log lines begin
`RUNTIME-CD-INTRO:`. This is a separate, unvalidated gameplay experiment,
not proof of CD compatibility.

No change to the GOG approval policy, no game executable is distributed, and no global Windows/Wine configuration is modified by this implementation.

## Validation in development

Linux host build: changed launcher sources syntax-checked, existing automatic CD installer and game launch preflight test executables passed, and the new experiment approval policy passed. On the owner's exact local files the generated sample passed while the original and GOG were refused for this profile. A separate local integration harness verified the transactional replacement receipt, refused normal launch, and confirmed experimental launch reaches the unchanged verified GameFrame gate. No actual Windows/Wine launch was performed in the development environment.

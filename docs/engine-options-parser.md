# Native input options parser (issue #65)

The maintainer's isolated x86 reproduction on the approved CD executable
(SHA-256 9bae484bd84a4afad8d4e7b1bb30a85ce1ce2367f8451463696eabab28a72713)
reported two valid baselines, SIGSEGV on unknown or truncated names,
timeouts on missing list terminator or truncated value, and acceptance of
keyboard code 256. The latter is not proof of a downstream crash.

The new independent parser validates each read before interpreting it,
requires the native length-prefixed NUL-terminated name, uses the original
IPT lookup and the original MSVCRT fread import, and commits a complete
keyboard or pad value only after validation. Previously applied entries
remain intact. It retains the original AL=1 return contract, known
non-value keyword handling, caller-side fclose/validation and full pad
values (pad bounds have not been established). No file writes or changes
to saves, no INI option, no behavior gated on diagnostic logging.

The entry detour is installed before gameplay only after the existing
retail camera gate, fixed image base, PE identity, SHA-256 of both
original routines, exact caller instruction and live native CRT import
slots are checked. The on-disk executable remains unchanged. This first
integration deliberately supports the reproduced 0x1D7000 image only.
Other images must pass their own validation before enabling the guard.

Tests: 19 portable policy cases, including all seven original reproduction
streams, boundary keyboard values, valid-prefix preservation, malformed
names, null keyword table and atomic pad reads. These are not a full-game
integration test. On Windows/Wine with valid settings, confirm
`RUNTIME-OPTIONS: installed=1` and `native-reader-called=1` (Log=1), normal
startup, keyboard and pad controls, options save/reload and exit. Then
test a malformed input list in an isolated installation, retaining the
original backup and never touching a player's production saves.

Status: original native function reproduced; independent patch and tests
implemented, CI and real-game validation pending. See issue #65.

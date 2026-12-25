#!/usr/bin/env python3
"""Read-only inventory of matching trampoline models in locally owned PC SNA files.

Reports scene filenames and counts only. Unresolved cross-file pointers and
other trampoline implementations are not classified as matches.
"""
from __future__ import annotations

import argparse
import struct
from pathlib import Path
from inspect_rayman2_sna import decode_sna, inventory_blocks, SnaFormatError


def rule_fingerprint(data: bytes) -> tuple[int, int] | None:
    if len(data) != 70 * 8 or data[-8:-4] != b"\0" * 4:
        return None
    shape = scalar = 2166136261
    def mix(h: int, b: int) -> int:
        return ((h ^ b) * 16777619) & 0xFFFFFFFF
    for i, (value, _, depth, kind) in enumerate(struct.iter_unpack("<IHBB", data)):
        if kind > 40 or depth > 63 or (i == 0 and depth != 1):
            return None
        if i == 69:
            if depth != 0 or kind != 8:
                return None
        elif not depth or kind == 8:
            return None
        shape = mix(mix(shape, depth), kind)
        scalar = mix(mix(scalar, depth), kind)
        if kind <= 4 or kind in (11, 12):
            for b in value.to_bytes(4, "little"):
                scalar = mix(scalar, b)
    return shape, scalar


def count_trampolines(source: bytes) -> int:
    decoded = decode_sna(source)
    blocks = [
        (b["module"], b["base_in_memory"], memoryview(decoded)[
            b["data_offset"]:b["data_offset"] + b["data_size"]])
        for b in inventory_blocks(decoded) if b["data_size"]
    ]

    def read(address: int, length: int) -> memoryview:
        if address < 0x10000 or address + length > 0xFFFFFFFF:
            raise ValueError("unresolved pointer")
        found = [data[address-base:address-base+length]
                 for _, base, data in blocks
                 if base <= address and address + length <= base + len(data)]
        if len(found) != 1:
            raise ValueError("unresolved or ambiguous pointer")
        return found[0]

    def u(address: int) -> int:
        return struct.unpack("<I", read(address, 4))[0]

    def byte(address: int) -> int:
        return read(address, 1)[0]

    matches = set()
    for module, base, data in blocks:
        if module != 5:
            continue
        for offset in range(0, len(data) - 31, 4):
            if struct.unpack_from("<I", data, offset)[0] != 2:
                continue
            so = base + offset
            try:
                actor = u(so + 4)
                standard = u(actor + 4)
                if u(standard + 12) != so:
                    continue
                mind = u(u(actor + 12))
                model = u(mind)
                desc = u(model)
                if u(desc + 4) != 1:
                    continue
                table = u(desc)
                if byte(table + 8) != 1:
                    continue
                nodes = u(u(table))
                if rule_fingerprint(bytes(read(nodes, 560))) != (0x0DABD8D1, 0xBF7826FB):
                    continue
                mem = u(mind + 12)
                decl = u(u(mem))
                infos = u(decl + 4)
                if (u(decl + 8), byte(decl + 12), u(infos + 32), u(infos + 36)) != (20, 3, 8, 11):
                    continue
                read(u(mem + 8), 20)
                matches.add(so)
            except (ValueError, struct.error):
                continue
    return len(matches)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", type=Path,
                        help="local PC game directory or one or more .sna files")
    parser.add_argument("--include-empty", action="store_true")
    args = parser.parse_args()
    files = set()
    for p in args.paths:
        if p.is_dir():
            files.update(f.resolve() for f in p.rglob("*") if f.is_file() and f.suffix.lower() == ".sna")
        elif p.is_file() and p.suffix.lower() == ".sna":
            files.add(p.resolve())
        else:
            parser.error(f"not an existing directory or .sna file: {p}")
    print("Rayman2Fix trampoline inventory (read-only)")
    scanned = matched_files = total = errors = 0
    for path in sorted(files):
        try:
            count = count_trampolines(path.read_bytes())
        except (OSError, SnaFormatError) as exc:
            print(f"{path.name}: unsupported/unreadable ({exc})")
            errors += 1
            continue
        scanned += 1
        if count:
            matched_files += 1
            total += count
        if count or args.include_empty:
            print(f"{path.stem}: {count} matched")
    print(f"scanned={scanned} matched_files={matched_files} matches={total} errors={errors}")
    return 0 if scanned and not errors else 1


if __name__ == "__main__":
    raise SystemExit(main())

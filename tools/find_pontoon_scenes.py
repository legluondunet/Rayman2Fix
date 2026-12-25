#!/usr/bin/env python3
"""Read-only inventory of authenticated moving-pontoon models in local PC SNA files."""
from __future__ import annotations

import argparse
import struct
from pathlib import Path
from inspect_rayman2_sna import decode_sna, inventory_blocks, SnaFormatError

# Measured on the owner's retail PC level; shape/scalar hashes only.
RULES = ((0, 0, 36, 0xdae4b818, 0xfd760358),
         (0, 1, 7, 0x7277c336, 0x1020bc5c),
         (1, 0, 60, 0x2503a217, 0xfaee6e26),
         (2, 0, 20, 0x2ee60e24, 0x736f26cc))


def fingerprint(data: memoryview) -> tuple[int, int] | None:
    shape = scalar = 2166136261
    count = len(data) // 8
    for i, (value, _, depth, kind) in enumerate(struct.iter_unpack("<IHBB", data)):
        if kind > 40 or depth > 63 or (i == 0 and depth != 1):
            return None
        if i == count - 1:
            if value != 0 or depth != 0 or kind != 8:
                return None
        elif not depth or kind == 8:
            return None
        for b in (depth, kind):
            shape = ((shape ^ b) * 16777619) & 0xFFFFFFFF
            scalar = ((scalar ^ b) * 16777619) & 0xFFFFFFFF
        if kind <= 4 or kind in (11, 12):
            for b in value.to_bytes(4, "little"):
                scalar = ((scalar ^ b) * 16777619) & 0xFFFFFFFF
    return shape, scalar


def count_pontoons(source: bytes) -> int:
    decoded = decode_sna(source)
    blocks = [(b["module"], b["base_in_memory"], memoryview(decoded)[
        b["data_offset"]:b["data_offset"]+b["data_size"]])
        for b in inventory_blocks(decoded) if b["data_size"]]

    def read(address: int, length: int) -> memoryview:
        if address < 0x10000 or address + length > 0xFFFFFFFF:
            raise ValueError("unresolved pointer")
        found = [data[address-base:address-base+length] for _, base, data in blocks
                 if base <= address and address+length <= base+len(data)]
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
        for offset in range(0, len(data)-31, 4):
            if struct.unpack_from("<I", data, offset)[0] != 2:
                continue
            so = base + offset
            try:
                actor = u(so+4)
                standard = u(actor+4)
                if u(standard+12) != so:
                    continue
                mind = u(u(actor+12))
                desc = u(u(mind))
                table = u(desc)
                if u(desc+4) != 3 or tuple(byte(table+12*i+8) for i in range(3)) != (2,1,1):
                    continue
                nodes = [u(u(table+12*b)+4*r) for b,r,_,_,_ in RULES]
                if not all(fingerprint(read(n, count*8)) == (shape, scalar)
                           for n, (_,_,count,shape,scalar) in zip(nodes, RULES)):
                    continue
                if any((u(n+8*i),byte(n+8*i+6),byte(n+8*i+7)) != (table+12*target,depth,28)
                       for n,i,target,depth in ((nodes[1],5,1,2),(nodes[2],58,2,6),(nodes[3],18,0,3))):
                    continue
                decl = u(u(u(mind+12)))
                infos = u(decl+4)
                if (u(decl+8),byte(decl+12)) != (1,1):
                    continue
                if (u(infos),u(infos+4)) != (0,2):
                    continue
                matches.add(so)
            except (ValueError, struct.error):
                continue
    return len(matches)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", type=Path, help="local PC game directory or .sna files")
    args = parser.parse_args()
    files = set()
    for p in args.paths:
        if p.is_dir():
            files.update(f.resolve() for f in p.rglob("*") if f.is_file() and f.suffix.lower()==".sna")
        elif p.is_file() and p.suffix.lower()==".sna":
            files.add(p.resolve())
        else:
            parser.error(f"not an existing directory or .sna file: {p}")
    print("Rayman2Fix moving-pontoon inventory (read-only)")
    scanned=matched=total=errors=0
    for p in sorted(files):
        try:
            count=count_pontoons(p.read_bytes())
        except (OSError,SnaFormatError) as exc:
            print(f"{p.name}: unsupported/unreadable ({exc})")
            errors+=1
            continue
        scanned+=1
        if count:
            matched+=1
            total+=count
            print(f"{p.stem}: {count} matched")
    print(f"scanned={scanned} matched_files={matched} matches={total} errors={errors}")
    return 0 if scanned and not errors else 1


if __name__=="__main__":
    raise SystemExit(main())

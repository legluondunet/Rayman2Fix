#!/usr/bin/env python3
"""Read-only inventory of candidate Dreamcast contact-effect models in owner-held PC SNA files."""
from __future__ import annotations

import argparse
from collections import defaultdict
from pathlib import Path
import re
import struct

from inspect_rayman2_sna import decode_sna, inventory_blocks, SnaFormatError


REMAINING = {
    "STN_varappe": "climbing-wall",
    "STN_pitibastion": "bastion",
    "STN_pont": "bridge",
}
KNOWN = {
    "STN_planches": "plank",
    "STN_filetGI": "horizontal-net",
    "OLD_ponton": "moving-pontoon",
}
# Only complete NUL-terminated labels in the native module-4 name table.
# Do not match e.g. STN_pont as a substring of STN_ponton.
NAME_RE = re.compile(rb"[A-Za-z][A-Za-z0-9_]{2,79}\x00")


def inventory_names(source: bytes, models: dict[str, str]) -> dict[str, int]:
    data = decode_sna(source)
    model_names = {key.lower(): label for key, label in models.items()}
    instance_rx = {
        label: re.compile(r"(?:[a-z0-9]+_)*" + re.escape(key) + r"_[a-z0-9][a-z0-9_]*$")
        for key, label in model_names.items()
    }
    declarations = set()
    instances: dict[str, set[int]] = defaultdict(set)
    for block in inventory_blocks(data):
        if block["module"] != 4 or not block["data_size"]:
            continue
        start = block["data_offset"]
        payload = data[start:start + block["data_size"]]
        for match in NAME_RE.finditer(payload):
            offset = match.start()
            if offset < 12:
                continue
            ptr, marker, words = struct.unpack_from("<III", payload, offset - 12)
            address = block["base_in_memory"] + offset
            if ptr != address or marker != 1 or not 1 <= words <= 32:
                continue
            name = match.group()[:-1].decode("ascii").lower()
            if name in model_names:
                declarations.add(model_names[name])
                continue
            for label, rx in instance_rx.items():
                if rx.fullmatch(name):
                    instances[label].add(address)
    # A complete model declaration with named instances is a candidate.
    # This is not yet a live actor or rule-fingerprint authentication.
    return {label: len(instances[label]) for label in sorted(declarations)}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", type=Path,
                        help="local PC game directory or .sna files")
    parser.add_argument("--include-known", action="store_true",
                        help="include previously authenticated models as positive controls")
    args = parser.parse_args()
    models = {**REMAINING, **KNOWN} if args.include_known else REMAINING
    files = set()
    for path in args.paths:
        if path.is_dir():
            files.update(p.resolve() for p in path.rglob("*")
                         if p.is_file() and p.suffix.lower() == ".sna")
        elif path.is_file() and path.suffix.lower() == ".sna":
            files.add(path.resolve())
        else:
            parser.error(f"not an existing directory or .sna file: {path}")
    print("Rayman2Fix remaining contact-model inventory (read-only)")
    scanned = matched = declarations = instances = errors = 0
    for path in sorted(files):
        try:
            result = inventory_names(path.read_bytes(), models)
        except (OSError, SnaFormatError) as exc:
            print(f"{path.name}: unsupported/unreadable ({exc})")
            errors += 1
            continue
        scanned += 1
        if result:
            matched += 1
            declarations += len(result)
            instances += sum(result.values())
            print(f"{path.stem}: " + ", ".join(
                f"{label}={count} named candidates" for label, count in result.items()))
    print(f"scanned={scanned} matched_files={matched} models={declarations} "
          f"named_candidates={instances} errors={errors}")
    return 0 if scanned and not errors else 1


if __name__ == "__main__":
    raise SystemExit(main())

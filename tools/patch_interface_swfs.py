#!/usr/bin/env python3
"""Apply the LootBeams UI byte patch to matching Fallout 4 interface SWFs.

This distributes only a small patch recipe, not Bethesda's full interface assets.
Use the matching LootBeams workbench v20 and UI v11 files, or the preceding
patched versions from this branch. Stock game SWFs have different hashes.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def apply_patch(source: bytes, spec: dict, filename: str) -> bytes:
    expected = spec["original_sha256"]
    actual = sha256(source)
    # Upgrade the original baseline in memory. Verify every intermediate
    # result before using its byte offsets, and write only the final SWF.
    previous = spec.get("previous")
    if previous and actual == previous["original_sha256"]:
        source = apply_patch(source, previous, filename)
        actual = sha256(source)
    if actual != expected:
        raise ValueError(
            f"{filename}: source SHA-256 mismatch; expected {expected}, got {actual}. "
            "Use the matching LootBeams interface SWF version."
        )
    if len(source) != spec["original_size"]:
        raise ValueError(f"{filename}: source size mismatch")

    result = bytearray(source)
    operations = sorted(spec["operations"], key=lambda op: op["offset"], reverse=True)
    for operation in operations:
        offset = int(operation["offset"])
        old = bytes.fromhex(operation["delete"])
        new = bytes.fromhex(operation["insert"])
        if result[offset : offset + len(old)] != old:
            raise ValueError(f"{filename}: patch precondition failed at offset 0x{offset:X}")
        result[offset : offset + len(old)] = new

    output = bytes(result)
    if len(output) != spec["patched_size"] or sha256(output) != spec["patched_sha256"]:
        raise ValueError(f"{filename}: patched output failed size/hash verification")
    return output


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path, help="SWF files to patch")
    parser.add_argument(
        "--patch-data", type=Path,
        default=Path(__file__).with_name("lootbeams-ui-swf-patch.json"),
        help="patch recipe JSON (default: next to this script)",
    )
    parser.add_argument(
        "--in-place", action="store_true",
        help="replace each input SWF after creating a .bak backup",
    )
    args = parser.parse_args()

    if not args.files:
        parser.error("provide at least one SWF file")

    try:
        patch_data = json.loads(args.patch_data.read_text(encoding="utf-8"))
        file_specs = patch_data["files"]
        for path in args.files:
            name = path.name
            if name not in file_specs:
                raise ValueError(f"no patch is defined for {name}")
            original = path.read_bytes()
            patched = apply_patch(original, file_specs[name], name)
            if args.in_place:
                backup = path.with_suffix(path.suffix + ".bak")
                if backup.exists():
                    raise FileExistsError(f"refusing to overwrite existing backup: {backup}")
                backup.write_bytes(original)
                path.write_bytes(patched)
                destination = path
            else:
                destination = path.with_name(path.stem + ".LootBeams" + path.suffix)
                if destination.exists():
                    raise FileExistsError(f"refusing to overwrite existing output: {destination}")
                destination.write_bytes(patched)
            print(f"Patched {name} -> {destination} ({len(patched)} bytes; SHA-256 verified)")
    except (OSError, ValueError, KeyError, json.JSONDecodeError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

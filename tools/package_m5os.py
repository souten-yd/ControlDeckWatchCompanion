#!/usr/bin/env python3
"""Build the local CoreS3-only release asset set; never uploads or publishes anything."""
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

MAX = 4 * 1024 * 1024



def main() -> None:
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--version", required=True)
    cli.add_argument("--elf-dir", type=Path, required=True)
    cli.add_argument("--out", type=Path, required=True)
    args = cli.parse_args()
    if not re.fullmatch(r"\d{1,3}\.\d{1,3}\.\d{1,3}", args.version):
        cli.error("version must match the future official release tag (vX.Y.Z)")
    if args.out.exists():
        cli.error("use a fresh output directory to avoid overwriting anything")
    src = args.elf_dir / "companion-cores3.elf"
    if src.is_symlink() or not src.is_file() or not 52 <= src.stat().st_size <= MAX:
        cli.error(f"{src.name}: missing or outside allowed M5OS size")
    data = src.read_bytes()
    expected = b"M5OS-APP:1|companion|cores3|\0"
    if (not 52 <= len(data) <= MAX or data[:7] != b"\x7fELF\x01\x01\x01"
            or struct.unpack_from("<HHI", data, 16) != (3, 94, 1)  # ET_DYN / EM_XTENSA / EV_CURRENT
            or data.count(b"M5OS-APP:1|") != 1 or expected not in data):
        cli.error(f"{src.name}: not an ELF for Companion on CoreS3")
    manifest = {
        "id": "companion", "name": "ControlDeck コンパニオン", "version": args.version,
        "elf": {"cores3": {
            "file": src.name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        }},
    }
    args.out.mkdir(parents=True)
    (args.out / src.name).write_bytes(data)
    (args.out / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()

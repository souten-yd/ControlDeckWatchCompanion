#!/usr/bin/env python3
"""Build a local set of release assets; never uploads or publishes anything."""
import argparse
import hashlib
import json
import re
import shutil
from pathlib import Path

MAX = 4 * 1024 * 1024


def fileinfo(path: Path) -> dict:
    data = path.read_bytes()
    return {"file": path.name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def main() -> None:
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--version", required=True)
    cli.add_argument("--elf-dir", type=Path, required=True)
    cli.add_argument("--out", type=Path, required=True)
    cli.add_argument("--stopwatch-legacy-bin", type=Path,
                     help="Optional actual StopWatch legacy launcher image from this very release, not an ELF")
    args = cli.parse_args()
    if not re.fullmatch(r"\d{1,3}\.\d{1,3}\.\d{1,3}", args.version):
        cli.error("version must match the future official release tag (vX.Y.Z)")
    if args.out.exists():
        cli.error("use a fresh output directory to avoid overwriting anything")
    manifest = {"id": "companion", "name": "ControlDeck コンパニオン", "version": args.version, "elf": {}}
    inputs = []
    for board in ("stopwatch", "cores3"):
        src = args.elf_dir / f"companion-{board}.elf"
        if not src.is_file() or not 52 <= src.stat().st_size <= MAX:
            cli.error(f"{src.name}: missing or outside allowed M5OS size")
        data = src.read_bytes()
        expected = f"M5OS-APP:1|companion|{board}|\0".encode("ascii")
        if data[:7] != b"\x7fELF\x01\x01\x01" or data.count(b"M5OS-APP:1|") != 1 or expected not in data:
            cli.error(f"{src.name}: not an ELF for the selected app and board")
        manifest["elf"][board] = fileinfo(src)
        inputs.append((src, src.name))
    if args.stopwatch_legacy_bin:
        src = args.stopwatch_legacy_bin
        if not src.is_file() or not 65536 <= src.stat().st_size <= MAX or src.open("rb").read(1) != b"\xe9":
            cli.error("the optional StopWatch legacy file must be an actual verified ESP32 app .bin")
        name = "companion-launcher.bin"
        legacy = {**fileinfo(src), "file": name}
        manifest.update(legacy)     # older importers ignore the additive elf field
        manifest["boards"] = {"stopwatch": legacy}
        inputs.append((src, name))
    args.out.mkdir(parents=True)
    for src, name in inputs:
        shutil.copyfile(src, args.out / name)
    (args.out / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()

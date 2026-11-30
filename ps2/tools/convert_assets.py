#!/usr/bin/env python3
"""Batch-convert FNF asset PNGs to PS2 RGBA5551 textures.

The original assets submodule is read-only. Converted files and a manifest are
written to the separate PS2 output directory.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_texture import HEADER, convert_image


DEFAULT_INCLUDES = (
    "shared/images/characters",
    "shared/images/stages",
    "preload/images",
)


def convert_tree(input_root: Path, output_root: Path, includes: list[str], max_size: int, limit: int = 0) -> dict:
    manifest = []
    files: list[Path] = []

    for include in includes:
        directory = input_root / include
        if not directory.exists():
            continue
        files.extend(sorted(directory.rglob("*.png")))

    # Preserve deterministic ordering and avoid converting the same file twice.
    unique_files = sorted(set(files))
    if limit > 0:
        unique_files = unique_files[:limit]

    for source in unique_files:
        relative = source.relative_to(input_root)
        destination = (output_root / relative).with_suffix(".fnftex")
        destination.parent.mkdir(parents=True, exist_ok=True)

        with Image.open(source) as image:
            payload = convert_image(image, max_size)
        destination.write_bytes(payload)

        header = HEADER.unpack_from(payload)
        manifest.append({
            "source": relative.as_posix(),
            "output": destination.relative_to(output_root).as_posix(),
            "textureWidth": header[2],
            "textureHeight": header[3],
            "contentWidth": header[4],
            "contentHeight": header[5],
            "bytes": len(payload),
        })

    output_root.mkdir(parents=True, exist_ok=True)
    manifest_path = output_root / "asset-manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    return {"count": len(manifest), "manifest": manifest_path}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=Path("assets"), help="checked-out FNF assets submodule")
    parser.add_argument("--output", type=Path, default=Path("ps2/assets"), help="PS2 converted asset directory")
    parser.add_argument("--include", action="append", help="subdirectory to convert (can be repeated)")
    parser.add_argument("--max-size", type=int, choices=(64, 128, 256, 512), default=512)
    parser.add_argument("--limit", type=int, default=0, help="convert only the first N files (0 = all)")
    args = parser.parse_args()

    if not args.input.is_dir():
        parser.error(f"asset directory not found: {args.input}")
    includes = args.include or list(DEFAULT_INCLUDES)
    result = convert_tree(args.input, args.output, includes, args.max_size, args.limit)
    print(f"Converted {result['count']} PNG files. Manifest: {result['manifest']}")
    if result["count"] == 0:
        print("No PNGs found. Check that the FNF assets submodule is initialized.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

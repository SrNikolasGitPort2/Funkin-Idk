#!/usr/bin/env python3
"""Convert a modern FNF stage definition and its static prop images for PS2."""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_texture import convert_image


def resolve_prop_image(root: Path, directory: str, asset_path: str) -> Path | None:
    value = asset_path
    if ":" in value:
        namespace, relative = value.split(":", 1)
        if namespace not in ("shared", "preload"):
            return None
        candidate = root / namespace / "images" / f"{relative}.png"
        return candidate if candidate.is_file() else None

    candidates = [
        root / directory / "images" / f"{value}.png",
        root / "shared" / "images" / f"{value}.png",
        root / "preload" / "images" / f"{value}.png",
    ]
    return next((candidate for candidate in candidates if candidate.is_file()), None)


def convert_stage(input_root: Path, output_root: Path, stage_id: str) -> Path:
    stage_path = input_root / "preload" / "data" / "stages" / f"{stage_id}.json"
    if not stage_path.is_file():
        raise FileNotFoundError(f"stage definition not found: {stage_path}")

    stage = json.loads(stage_path.read_text(encoding="utf-8"))
    directory = str(stage.get("directory", ""))
    output_dir = output_root / "stages" / stage_id
    output_dir.mkdir(parents=True, exist_ok=True)

    props = []
    unresolved = []
    for index, prop in enumerate(stage.get("props", [])):
        asset_path = str(prop.get("assetPath", ""))
        source = resolve_prop_image(input_root, directory, asset_path) if asset_path else None
        texture_name = None

        if source is not None:
            texture_name = f"prop_{index:02d}.fnftex"
            with Image.open(source) as image:
                payload = convert_image(image, 512)
            (output_dir / texture_name).write_bytes(payload)
        else:
            unresolved.append(asset_path)

        props.append({
            "name": prop.get("name", f"prop_{index}"),
            "assetPath": asset_path,
            "texture": texture_name,
            "position": prop.get("position", [0, 0]),
            "scale": prop.get("scale", [1, 1]),
            "scroll": prop.get("scroll", [1, 1]),
            "zIndex": prop.get("zIndex", index),
            "danceEvery": prop.get("danceEvery", 0),
            "isPixel": bool(prop.get("isPixel", False)),
            "animations": prop.get("animations", []),
        })

    props.sort(key=lambda item: item["zIndex"])
    manifest = {
        "version": 1,
        "id": stage_id,
        "name": stage.get("name", stage_id),
        "cameraZoom": stage.get("cameraZoom", 1.0),
        "characters": stage.get("characters", {}),
        "props": props,
        "unresolvedAssets": unresolved,
    }
    manifest_path = output_dir / "stage.json"
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    return manifest_path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", help="stage ID, e.g. mainStage")
    parser.add_argument("--input", type=Path, default=Path("assets"), help="FNF assets submodule root")
    parser.add_argument("--output", type=Path, default=Path("ps2/assets"), help="PS2 output root")
    args = parser.parse_args()

    result = convert_stage(args.input, args.output, args.stage)
    print(f"Created stage package: {result}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

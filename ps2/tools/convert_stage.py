#!/usr/bin/env python3
"""Convert a modern FNF stage into PS2 texture atlases and a binary manifest."""
from __future__ import annotations

import argparse
import json
import struct
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_texture import convert_image
from convert_character import pack_frames

STAGE_MAGIC = b"FNFPS2S\0"
STAGE_HEADER = struct.Struct("<8sHHHHf")
STAGE_POSITIONS = struct.Struct("<ffffff")
STAGE_PROP = struct.Struct("<BBHHHHHffffffhHB")


def as_pair(value, default=(0.0, 0.0)):
    if isinstance(value, (int, float)):
        return float(value), float(value)
    if isinstance(value, list) and len(value) >= 2:
        return float(value[0]), float(value[1])
    return float(default[0]), float(default[1])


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


def character_position(characters: dict, key: str) -> tuple[float, float]:
    value = characters.get(key, {})
    if isinstance(value, dict):
        return as_pair(value.get("position", [0, 0]))
    return as_pair(value)


def write_binary_stage(output_dir: Path, manifest: dict) -> Path:
    name = str(manifest["name"]).encode("utf-8")
    atlases = [str(item).encode("utf-8") for item in manifest["atlases"]]
    props = manifest["props"]
    if len(name) >= 64 or len(atlases) > 8 or len(props) > 32:
        raise ValueError("stage exceeds PS2 binary manifest limits")

    positions = manifest["characters"]
    payload = bytearray(STAGE_HEADER.pack(
        STAGE_MAGIC,
        1,
        len(atlases),
        len(props),
        len(name),
        float(manifest["cameraZoom"]),
    ))
    payload.extend(name)
    payload.extend(STAGE_POSITIONS.pack(
        *positions["bf"], *positions["gf"], *positions["dad"]
    ))

    for atlas_name in atlases:
        if len(atlas_name) > 255:
            raise ValueError("stage atlas filename is too long")
        payload.extend(struct.pack("<B", len(atlas_name)))
        payload.extend(atlas_name)

    for prop in props:
        prop_name = str(prop["name"]).encode("utf-8")
        if len(prop_name) >= 64:
            raise ValueError("stage prop name exceeds runtime limit")

        frame = prop.get("frame") or {}
        atlas_index = int(frame.get("atlas", 255))
        x = int(frame.get("x", 0))
        y = int(frame.get("y", 0))
        width = int(frame.get("width", 0))
        height = int(frame.get("height", 0))
        position = as_pair(prop.get("position", [0, 0]))
        scale = as_pair(prop.get("scale", [1, 1]), (1, 1))
        scroll = as_pair(prop.get("scroll", [1, 1]), (1, 1))

        payload.extend(STAGE_PROP.pack(
            len(prop_name),
            atlas_index if atlas_index < 255 else 255,
            x, y, width, height, 0,
            position[0], position[1],
            scale[0], scale[1],
            scroll[0], scroll[1],
            int(prop.get("zIndex", 0)),
            int(prop.get("danceEvery", 0)),
            1 if prop.get("isPixel", False) else 0,
        ))
        payload.extend(prop_name)

    target = output_dir / "stage.fnfstage"
    target.write_bytes(payload)
    return target


def convert_stage(input_root: Path, output_root: Path, stage_id: str) -> Path:
    stage_path = input_root / "preload" / "data" / "stages" / f"{stage_id}.json"
    if not stage_path.is_file():
        raise FileNotFoundError(f"stage definition not found: {stage_path}")

    stage = json.loads(stage_path.read_text(encoding="utf-8-sig"))
    directory = str(stage.get("directory", ""))
    output_dir = output_root / "stages" / stage_id
    output_dir.mkdir(parents=True, exist_ok=True)

    raw_props = stage.get("props", [])
    frames = {}
    prop_sources = {}
    prop_resize_scales = {}

    for index, prop in enumerate(raw_props):
        asset_path = str(prop.get("assetPath", ""))
        source = resolve_prop_image(input_root, directory, asset_path) if asset_path else None
        frame_name = f"prop_{index:02d}"
        if source is not None:
            with Image.open(source) as image:
                frame = image.convert("RGBA")
                original_width, original_height = frame.size
                frame.thumbnail((508, 508), resample=Image.Resampling.LANCZOS)
                frames[frame_name] = frame
                prop_resize_scales[index] = (
                    original_width / frame.width,
                    original_height / frame.height,
                )
            prop_sources[index] = frame_name

    # Stages can contain many large background props. Progressively reduce
    # their texture resolution until the stage fits the same eight-atlas
    # budget used by the PS2 runtime, while compensating each prop's draw scale.
    atlases = []
    locations = {}
    chosen_factor = 1.0
    for factor in (1.0, 0.85, 0.70, 0.60, 0.50, 0.40, 0.30, 0.25):
        candidate_frames = {
            name: frame if factor == 1.0 else frame.resize(
                (max(1, int(round(frame.width * factor))),
                 max(1, int(round(frame.height * factor)))),
                Image.Resampling.LANCZOS,
            )
            for name, frame in frames.items()
        }
        candidate_atlases, candidate_locations = pack_frames(candidate_frames, 512)
        if len(candidate_atlases) <= 8:
            atlases, locations, chosen_factor = (
                candidate_atlases, candidate_locations, factor
            )
            break
    else:
        raise ValueError(
            f"stage {stage_id}: props still need more than 8 atlases "
            "after 4x downsampling"
        )

    if chosen_factor != 1.0:
        for index, scales in list(prop_resize_scales.items()):
            prop_resize_scales[index] = (
                scales[0] / chosen_factor,
                scales[1] / chosen_factor,
            )

    atlas_files = []
    for index, atlas in enumerate(atlases):
        filename = f"atlas_{index:02d}.fnftex"
        (output_dir / filename).write_bytes(convert_image(atlas, 512))
        atlas_files.append(filename)

    props = []
    unresolved = []
    for index, prop in enumerate(raw_props):
        asset_path = str(prop.get("assetPath", ""))
        frame_name = prop_sources.get(index)
        frame = locations.get(frame_name) if frame_name else None
        if frame is None and asset_path:
            unresolved.append(asset_path)

        base_scale = as_pair(prop.get("scale", [1, 1]), (1, 1))
        resize_scale = prop_resize_scales.get(index, (1.0, 1.0))
        props.append({
            "name": prop.get("name", f"prop_{index}"),
            "assetPath": asset_path,
            "texture": atlas_files[frame["atlas"]] if frame is not None else None,
            "frame": frame,
            "position": prop.get("position", [0, 0]),
            "scale": [base_scale[0] * resize_scale[0], base_scale[1] * resize_scale[1]],
            "scroll": prop.get("scroll", [1, 1]),
            "zIndex": prop.get("zIndex", index),
            "danceEvery": prop.get("danceEvery", 0),
            "isPixel": bool(prop.get("isPixel", False)),
            "animations": prop.get("animations", []),
        })

    props.sort(key=lambda item: item["zIndex"])
    raw_characters = stage.get("characters", {})
    manifest = {
        "version": 1,
        "id": stage_id,
        "name": stage.get("name", stage_id),
        "cameraZoom": stage.get("cameraZoom", 1.0),
        "characters": {
            "bf": character_position(raw_characters, "bf"),
            "gf": character_position(raw_characters, "gf"),
            "dad": character_position(raw_characters, "dad"),
        },
        "atlases": atlas_files,
        "props": props,
        "unresolvedAssets": unresolved,
    }
    manifest_path = output_dir / "stage.json"
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    write_binary_stage(output_dir, manifest)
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

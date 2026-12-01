#!/usr/bin/env python3
"""Pack a modern FNF character's TexturePacker frames into PS2-sized atlases.

Reads the checked-out FNF assets submodule, extracts individual sprite frames,
repacks them into 512x512 RGBA5551 textures, and writes animation metadata.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys
import struct

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_texture import convert_image

CHAR_MAGIC = b"FNFPS2H\0"
CHAR_HEADER = struct.Struct("<8sHHHHhhhhHH")
ANIMATION_HEADER = struct.Struct("<BBHhhH")
FRAME_RECORD = struct.Struct("<HHHHHH")


def write_binary_character(output_dir: Path, manifest: dict) -> Path:
    name = str(manifest["name"]).encode("utf-8")
    atlases = [str(item).encode("utf-8") for item in manifest["atlases"]]
    animations = manifest["animations"]
    offsets = manifest.get("offsets", [0, 0])
    camera = manifest.get("cameraOffsets", [0, 0])
    flags = 1 if manifest.get("flipX", False) else 0
    render_scale = int(manifest.get("renderScalePercent", 100))

    if len(name) >= 64:
        raise ValueError(f"character name exceeds 63 UTF-8 bytes: {len(name)}")
    if len(atlases) > 8:
        raise ValueError(f"character has {len(atlases)} atlases; PS2 limit is 8")
    if len(animations) > 32:
        raise ValueError(f"character has {len(animations)} animations; PS2 limit is 32")

    payload = bytearray(CHAR_HEADER.pack(
        CHAR_MAGIC,
        1,
        len(atlases),
        len(animations),
        flags,
        int(offsets[0]),
        int(offsets[1]),
        int(camera[0]),
        int(camera[1]),
        len(name),
        render_scale,
    ))
    payload.extend(name)

    for atlas_name in atlases:
        if len(atlas_name) > 255:
            raise ValueError("atlas filename is too long")
        payload.extend(struct.pack("<B", len(atlas_name)))
        payload.extend(atlas_name)

    for animation in animations:
        anim_name = str(animation["name"]).encode("utf-8")
        prefix = str(animation["prefix"]).encode("utf-8")
        anim_offsets = animation.get("offsets", [0, 0])
        frames = animation["frames"]
        if len(anim_name) >= 64 or len(prefix) >= 128 or len(frames) > 128:
            raise ValueError("animation exceeds the PS2 binary manifest limits")
        payload.extend(ANIMATION_HEADER.pack(
            len(anim_name),
            1 if animation.get("looped", False) else 0,
            len(frames),
            int(anim_offsets[0]),
            int(anim_offsets[1]),
            len(prefix),
        ))
        payload.extend(anim_name)
        payload.extend(prefix)

        for frame in frames:
            payload.extend(FRAME_RECORD.pack(
                int(frame["atlas"]),
                int(frame["x"]),
                int(frame["y"]),
                int(frame["width"]),
                int(frame["height"]),
                1,
            ))

    target = output_dir / "character.fnfchar"
    target.write_bytes(payload)
    return target


def resolve_asset_path(root: Path, asset_path: str) -> Path:
    if ":" in asset_path:
        namespace, relative = asset_path.split(":", 1)
        if namespace not in ("shared", "preload"):
            raise ValueError(f"unsupported asset namespace: {namespace}")
        return root / namespace / "images" / relative
    return root / "preload" / "images" / asset_path


def load_atlas(asset_dir: Path):
    atlas_json_path = asset_dir / "spritemap1.json"
    atlas_image_path = asset_dir / "spritemap1.png"
    animation_path = asset_dir / "Animation.json"
    if not atlas_json_path.is_file() or not atlas_image_path.is_file():
        raise FileNotFoundError(f"missing spritemap1.json/png in {asset_dir}")

    atlas_json = json.loads(atlas_json_path.read_text(encoding="utf-8-sig"))
    with Image.open(atlas_image_path) as source:
        atlas_image = source.convert("RGBA")

    frames = {}
    for entry in atlas_json.get("ATLAS", {}).get("SPRITES", []):
        sprite = entry.get("SPRITE", {})
        name = str(sprite.get("name", ""))
        if not name:
            continue
        x, y = int(sprite["x"]), int(sprite["y"])
        width, height = int(sprite["w"]), int(sprite["h"])
        frame = atlas_image.crop((x, y, x + width, y + height))
        if sprite.get("rotated", False):
            frame = frame.rotate(90, expand=True)
        frames[name] = frame

    labels = []
    if animation_path.is_file():
        animation_json = json.loads(animation_path.read_text(encoding="utf-8-sig"))
        layers = animation_json.get("AN", {}).get("TL", {}).get("L", [])
        if layers:
            for item in layers[0].get("FR", []):
                if "N" in item and "I" in item and "DU" in item:
                    labels.append({
                        "prefix": str(item["N"]),
                        "start": int(item["I"]),
                        "duration": int(item["DU"]),
                    })
    return frames, labels


def pack_frames(frames: dict[str, Image.Image], max_size: int = 512):
    """Deterministic shelf packer; leaves a two-pixel transparent border."""
    items = sorted(frames.items(), key=lambda item: (-item[1].height, -item[1].width, item[0]))
    atlases: list[Image.Image] = []
    locations: dict[str, dict] = {}
    atlas = None
    x = y = row_height = 2

    def new_atlas():
        return Image.new("RGBA", (max_size, max_size), (0, 0, 0, 0))

    for name, frame in items:
        width, height = frame.size
        if width + 4 > max_size or height + 4 > max_size:
            raise ValueError(f"frame {name} ({width}x{height}) exceeds {max_size}px atlas limit")

        if atlas is None:
            atlas = new_atlas()
            atlases.append(atlas)

        if x + width + 2 > max_size:
            x = 2
            y += row_height + 2
            row_height = 0

        if y + height + 2 > max_size:
            atlas = new_atlas()
            atlases.append(atlas)
            x = y = row_height = 2

        atlas_index = len(atlases) - 1
        atlas.paste(frame, (x, y))
        locations[name] = {
            "atlas": atlas_index,
            "x": x,
            "y": y,
            "width": width,
            "height": height,
        }
        x += width + 2
        row_height = max(row_height, height)

    # Crop each packed atlas to its used rectangle. The PS2 GS has only
    # 4 MiB of VRAM, so avoiding unused 512x512 padding is important.
    cropped_atlases = []
    for atlas_index, atlas_image in enumerate(atlases):
        used_frames = [
            location for location in locations.values()
            if location["atlas"] == atlas_index
        ]
        used_width = max(item["x"] + item["width"] for item in used_frames)
        used_height = max(item["y"] + item["height"] for item in used_frames)
        cropped_atlases.append(atlas_image.crop((0, 0, used_width, used_height)))

    return cropped_atlases, locations


def convert_character(input_root: Path, output_root: Path, character_id: str,
                      include_variants: bool = False) -> Path:
    character_path = input_root / "preload" / "data" / "characters" / f"{character_id}.json"
    if not character_path.is_file():
        raise FileNotFoundError(f"character definition not found: {character_path}")

    character = json.loads(character_path.read_text(encoding="utf-8-sig"))
    default_asset = character.get("assetPath")
    animation_defs = character.get("animations", [])

    # Keep the default playable character form within the PS2 GS texture budget.
    # Alternate/death/fakeout atlases are optional and can be requested explicitly.
    asset_paths = [default_asset] if default_asset else []
    if include_variants:
        for animation in animation_defs:
            asset = animation.get("assetPath", default_asset)
            if asset and asset not in asset_paths:
                asset_paths.append(asset)

    # The PS2 runtime has a strict GS VRAM budget. Select supported animations
    # before packing and include only sprite frames referenced by those animations;
    # modern TexturePacker maps often contain many unused/alternate frames.
    animation_priority = {
        "idle": 0,
        "singLEFT": 1, "singDOWN": 2, "singUP": 3, "singRIGHT": 4,
        "singLEFTmiss": 5, "singDOWNmiss": 6, "singUPmiss": 7, "singRIGHTmiss": 8,
        "hey": 9, "scared": 10, "danceLeft": 11, "danceRight": 12,
        "firstDeath": 13, "deathLoop": 14, "deathConfirm": 15,
    }
    indexed_animations = list(enumerate(animation_defs))
    indexed_animations.sort(key=lambda pair: (
        animation_priority.get(str(pair[1].get("name", "")), 100),
        pair[0],
    ))
    selected_indices = {index for index, _ in indexed_animations[:32]}

    output_dir = output_root / "characters" / character_id
    output_dir.mkdir(parents=True, exist_ok=True)

    # Downsample source frames to fit the PS2 4 MiB GS VRAM budget. The runtime\n    # compensates with renderScalePercent so the character keeps its intended\n    # on-screen size while using substantially less texture memory.\n    render_scale_percent = 200\n    source_scale = 1.0 / (render_scale_percent / 100.0)\n\n    asset_records = {}\n    all_atlases = []
    for asset_path in asset_paths:
        asset_dir = resolve_asset_path(input_root, asset_path)
        frames, labels = load_atlas(asset_dir)
        required_frame_names = set()
        for animation_index, animation in enumerate(animation_defs):
            if animation_index not in selected_indices:
                continue
            animation_asset = animation.get("assetPath", default_asset)
            if animation_asset != asset_path:
                continue
            label = next(
                (item for item in labels if item["prefix"] == animation.get("prefix")),
                None,
            )
            if label is not None:
                required_frame_names.update(
                    str(frame_index)
                    for frame_index in range(label["start"], label["start"] + label["duration"])
                )
        # Keep only frames actually used by the selected animations. If the
        # atlas has no matching animation labels, retain its frames so the
        # resulting package remains diagnosable rather than silently empty.
        if required_frame_names:
            frames = {
                frame_name: frame
                for frame_name, frame in frames.items()
                if frame_name in required_frame_names
            }
        if source_scale != 1.0:\n            frames = {\n                frame_name: frame.resize(\n                    (max(1, int(round(frame.width * source_scale))),\n                     max(1, int(round(frame.height * source_scale)))),\n                    Image.Resampling.LANCZOS,\n                )\n                for frame_name, frame in frames.items()\n            }\n        atlases, locations = pack_frames(frames)\n        atlas_base = len(all_atlases)
        all_atlases.extend(atlases)
        asset_records[asset_path] = {
            "atlasBase": atlas_base,
            "atlasCount": len(atlases),
            "frames": locations,
            "labels": labels,
        }

    atlas_files = []
    for index, atlas in enumerate(all_atlases):
        path = output_dir / f"atlas_{index:02d}.fnftex"
        path.write_bytes(convert_image(atlas, 512))
        atlas_files.append(path.name)

    animations = []
    excluded_animations = []
    for animation_index, animation in enumerate(animation_defs):
        if animation_index not in selected_indices:
            excluded_animations.append(str(animation.get("name", "")))
            continue
        asset_path = animation.get("assetPath", default_asset)
        record = asset_records.get(asset_path)
        if record is None:
            excluded_animations.append(str(animation.get("name", "")))
            continue
        label = next(
            (item for item in record["labels"] if item["prefix"] == animation.get("prefix")),
            None,
        )
        frame_list = []
        if label is not None:
            for frame_index in range(label["start"], label["start"] + label["duration"]):
                location = record["frames"].get(str(frame_index))
                if location is not None:
                    frame_list.append({**location, "atlas": location["atlas"] + record["atlasBase"]})

        animations.append({
            "name": animation.get("name", ""),
            "prefix": animation.get("prefix", ""),
            "assetPath": asset_path,
            "looped": bool(animation.get("looped", False)),
            "offsets": animation.get("offsets", character.get("offsets", [0, 0])),
            "frames": frame_list,
        })

    manifest = {
        "version": 1,\n        "renderScalePercent": render_scale_percent,\n        "id": character_id,
        "name": character.get("name", character_id),
        "flipX": bool(character.get("flipX", False)),
        "offsets": character.get("offsets", [0, 0]),
        "cameraOffsets": character.get("cameraOffsets", [0, 0]),
        "atlases": atlas_files,
        "animations": animations,
        "excludedAnimations": excluded_animations,
    }
    manifest_path = output_dir / "character.json"
    manifest_path.write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    write_binary_character(output_dir, manifest)
    return manifest_path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("character", help="character ID, e.g. bf, dad, gf, pico")
    parser.add_argument("--input", type=Path, default=Path("assets"), help="FNF assets submodule root")
    parser.add_argument("--output", type=Path, default=Path("ps2/assets"), help="PS2 output root")
    parser.add_argument("--include-variants", action="store_true",
                        help="also pack alternate/death/fakeout character atlases (may exceed PS2 VRAM limits)")
    args = parser.parse_args()

    result = convert_character(args.input, args.output, args.character, args.include_variants)
    print(f"Created character package: {result}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

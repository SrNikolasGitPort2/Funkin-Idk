#!/usr/bin/env python3
"""Pack a modern FNF character's TexturePacker frames into PS2-sized atlases.

Reads the checked-out FNF assets submodule, extracts individual sprite frames,
repacks them into 512x512 RGBA5551 textures, and writes animation metadata.
"""
from __future__ import annotations

import argparse
import json
import hashlib
from pathlib import Path
import sys
import struct
import xml.etree.ElementTree as ET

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
    preload_path = root / "preload" / "images" / asset_path
    if preload_path.exists():
        return preload_path
    shared_path = root / "shared" / "images" / asset_path
    if shared_path.exists() or shared_path.with_suffix(".xml").is_file() or shared_path.with_suffix(".png").is_file():
        return shared_path
    if preload_path.exists() or preload_path.with_suffix(".xml").is_file() or preload_path.with_suffix(".png").is_file():
        return preload_path
    return preload_path


def load_atlas(asset_dir: Path):
    atlas_json_path = asset_dir / "spritemap1.json"
    atlas_image_path = asset_dir / "spritemap1.png"
    animation_path = asset_dir / "Animation.json"
    frames = {}
    labels = []

    if atlas_json_path.is_file() and atlas_image_path.is_file():
        atlas_json = json.loads(atlas_json_path.read_text(encoding="utf-8-sig"))
        with Image.open(atlas_image_path) as source:
            atlas_image = source.convert("RGBA")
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
    else:
        # Legacy base-game characters may use Sparrow XML or Flixel TXT
        # frame maps. Spirit (Week 6) uses the latter format.
        txt_path = asset_dir.with_suffix(".txt") if not asset_dir.is_dir() else None
        if txt_path is not None and txt_path.is_file():
            image_path = txt_path.with_suffix(".png")
            if not image_path.is_file():
                expected = image_path.name.casefold()
                candidates = sorted(
                    path for path in txt_path.parent.iterdir()
                    if path.is_file() and path.suffix.casefold() == ".png"
                )
                image_path = next(
                    (path for path in candidates if path.name.casefold() == expected),
                    next((path for path in candidates
                          if path.stem.casefold() == txt_path.stem.casefold()), None),
                )
                if image_path is None and len(candidates) == 1:
                    image_path = candidates[0]
                if image_path is None:
                    raise FileNotFoundError(
                        f"missing Flixel atlas image for {txt_path}; "
                        f"PNG candidates: {', '.join(str(p) for p in candidates[:8]) or 'none'}"
                    )
            with Image.open(image_path) as source:
                atlas_image = source.convert("RGBA")
            for line_number, line in enumerate(txt_path.read_text(encoding="utf-8-sig").splitlines(), 1):
                line = line.strip()
                if not line or "=" not in line:
                    continue
                name, _, rectangle = line.partition("=")
                values = rectangle.split()
                if len(values) != 4:
                    raise ValueError(
                        f"invalid Flixel atlas entry at {txt_path}:{line_number}: {line!r}"
                    )
                x, y, width, height = (int(value) for value in values)
                if min(x, y) < 0 or min(width, height) <= 0:
                    raise ValueError(
                        f"invalid Flixel atlas bounds at {txt_path}:{line_number}: {line!r}"
                    )
                if x + width > atlas_image.width or y + height > atlas_image.height:
                    raise ValueError(
                        f"Flixel atlas frame {name.strip()} exceeds image bounds "
                        f"at {txt_path}:{line_number}"
                    )
                frames[name.strip()] = atlas_image.crop((x, y, x + width, y + height))
        else:
            # Sparrow XML is used by older base-game characters.
            if asset_dir.is_dir():
                xml_candidates = sorted(asset_dir.glob("*.xml"))
            else:
                sibling_xml = asset_dir.with_suffix(".xml")
                xml_candidates = [sibling_xml] if sibling_xml.is_file() else []
            if not xml_candidates:
                raise FileNotFoundError(
                    f"missing spritemap1.json/png, Flixel TXT, and Sparrow XML atlas in {asset_dir}"
                )
            xml_path = xml_candidates[0]
            atlas_xml = ET.parse(xml_path).getroot()
            image_name = str(
                atlas_xml.attrib.get("imagePath", xml_path.with_suffix(".png").name)
            )
            image_path = xml_path.parent / image_name
            if not image_path.is_file():
                expected_name = Path(image_name).name.casefold()
                local_pngs = sorted(
                    path for path in xml_path.parent.iterdir()
                    if path.is_file() and path.suffix.casefold() == ".png"
                )
                case_match = next(
                    (path for path in local_pngs if path.name.casefold() == expected_name),
                    None,
                )
                stem_match = next(
                    (path for path in local_pngs
                     if path.stem.casefold() == xml_path.stem.casefold()),
                    None,
                )
                if case_match is not None:
                    image_path = case_match
                elif stem_match is not None:
                    image_path = stem_match
                elif len(local_pngs) == 1:
                    image_path = local_pngs[0]
                else:
                    nearby = []
                    for folder in (asset_dir, asset_dir.parent):
                        if folder.is_dir():
                            nearby.extend(
                                path for path in folder.iterdir()
                                if path.is_file() and path.suffix.casefold() == ".png"
                            )
                    nearby = sorted(set(nearby))
                    named_match = next(
                        (path for path in nearby
                         if path.stem.casefold() == asset_dir.name.casefold()),
                        None,
                    )
                    if named_match is not None:
                        image_path = named_match
                    elif len(nearby) == 1:
                        image_path = nearby[0]
                    else:
                        candidates = ", ".join(str(path) for path in nearby[:8]) or "none"
                        raise FileNotFoundError(
                            f"Sparrow XML {xml_path} references missing image "
                            f"{image_name!r}; nearby PNG candidates: {candidates}"
                        )
            with Image.open(image_path) as source:
                atlas_image = source.convert("RGBA")
            for sprite in atlas_xml.findall("SubTexture"):
                name = str(sprite.attrib.get("name", ""))
                if not name:
                    continue
                x, y = int(sprite.attrib["x"]), int(sprite.attrib["y"])
                width, height = int(sprite.attrib["width"]), int(sprite.attrib["height"])
                cropped = atlas_image.crop((x, y, x + width, y + height))
                frame_width = int(sprite.attrib.get("frameWidth", width))
                frame_height = int(sprite.attrib.get("frameHeight", height))
                frame_x = int(sprite.attrib.get("frameX", 0))
                frame_y = int(sprite.attrib.get("frameY", 0))
                if frame_width != width or frame_height != height or frame_x or frame_y:
                    frame = Image.new("RGBA", (frame_width, frame_height), (0, 0, 0, 0))
                    frame.paste(cropped, (-frame_x, -frame_y))
                else:
                    frame = cropped
                frames[name] = frame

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


def animation_frame_names(frames: dict, prefix: str, labels: list) -> list[str]:
    label = next((item for item in labels if item["prefix"] == prefix), None)
    if label is not None:
        # AnimateAtlas spritemaps use zero-padded numeric sprite names
        # (0000, 0001, ...), while Animation.json stores integer frame
        # indices. Resolve by numeric value instead of requiring an exact
        # unpadded string match.
        numeric_names = {
            int(name): name for name in frames
            if name.isdigit()
        }
        indexed = [
            numeric_names[index]
            for index in range(label["start"], label["start"] + label["duration"])
            if index in numeric_names
        ]
        if indexed:
            return indexed
        return [
            str(index)
            for index in range(label["start"], label["start"] + label["duration"])
            if str(index) in frames
        ]
    matches = [name for name in frames if name.startswith(prefix)]
    def frame_order(name):
        suffix = name[len(prefix):]
        digits = "".join(char for char in suffix if char.isdigit())
        return (int(digits) if digits else 0, name)
    return sorted(matches, key=frame_order)


def pack_frames(frames: dict[str, Image.Image], max_size: int = 512):
    """Deterministic shelf packer; leaves a two-pixel transparent border."""
    # Sparrow exports commonly contain many duplicate frames (often the
    # same pose repeated for timing). Pack each unique pixel image only once,
    # while keeping every animation frame name mapped to the shared location.
    unique_items = {}
    frame_keys = {}
    for name, frame in frames.items():
        pixel_data = frame.tobytes()
        key = (frame.size, hashlib.sha256(pixel_data).digest())
        unique_items.setdefault(key, (name, frame))
        frame_keys[name] = key

    items = sorted(unique_items.values(), key=lambda item: (-item[1].height, -item[1].width, item[0]))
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

    # Alias duplicate animation frame names to the same packed texture region.
    unique_locations = dict(locations)
    for name, key in frame_keys.items():
        unique_name = unique_items[key][0]
        locations[name] = dict(unique_locations[unique_name])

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
    # Alternate/death/fakeout atlases are optional and excluded from the first PS2 test build.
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

    # First PS2 test build: retain the five gameplay-critical animations.
    # Optional miss/hey/death/censor variants can multiply atlas memory several
    # times and are added back only after runtime streaming/budget support exists.
    core_names = {"idle", "singLEFT", "singDOWN", "singUP", "singRIGHT"}
    core = [
        (index, animation) for index, animation in indexed_animations
        if str(animation.get("name", "")) in core_names
    ]
    selected = core[:]
    if len(selected) < 5:
        selected_indices_so_far = {index for index, _ in selected}
        selected.extend(
            (index, animation)
            for index, animation in indexed_animations
            if index not in selected_indices_so_far
        )
        selected = selected[:5]
    selected_indices = {index for index, _ in selected}

    output_dir = output_root / "characters" / character_id
    output_dir.mkdir(parents=True, exist_ok=True)

    # Adaptively reduce every character atlas until the complete character
    # fits the PS2's eight-atlas limit. The runtime compensates with
    # renderScalePercent, preserving the intended on-screen dimensions.
    asset_records = {}
    frames_by_asset = {}
    source_frames_by_asset = {}
    labels_by_asset = {}
    for asset_path in asset_paths:
        asset_dir = resolve_asset_path(input_root, asset_path)
        frames, labels = load_atlas(asset_dir)
        frames_by_asset[asset_path] = frames
        labels_by_asset[asset_path] = labels
        required_frame_names = set()
        for animation_index, animation in enumerate(animation_defs):
            if animation_index not in selected_indices:
                continue
            animation_asset = animation.get("assetPath", default_asset)
            if animation_asset != asset_path:
                continue
            required_frame_names.update(
                animation_frame_names(frames, str(animation.get("prefix", "")), labels)
            )
        if required_frame_names:
            frames = {
                frame_name: frame
                for frame_name, frame in frames.items()
                if frame_name in required_frame_names
            }
        if not frames:
            raise ValueError(
                f"{character_id}: no sprite frames matched selected animations "
                f"for asset {asset_path}"
            )
        source_frames_by_asset[asset_path] = frames

    render_scale_percent = 300
    all_atlases = []
    for attempt_scale in range(3, 9):
        render_scale_percent = attempt_scale * 100
        source_scale = 1.0 / attempt_scale
        all_atlases = []
        pending_records = {}
        for asset_path in asset_paths:
            frames = source_frames_by_asset[asset_path]
            resized_frames = {
                frame_name: frame.resize(
                    (max(1, int(round(frame.width * source_scale))),
                     max(1, int(round(frame.height * source_scale)))),
                    Image.Resampling.LANCZOS,
                )
                for frame_name, frame in frames.items()
            }
            atlases, locations = pack_frames(resized_frames)
            atlas_base = len(all_atlases)
            all_atlases.extend(atlases)
            pending_records[asset_path] = {
                "atlasBase": atlas_base,
                "atlasCount": len(atlases),
                "frames": locations,
                "labels": labels_by_asset[asset_path],
            }
        if len(all_atlases) <= 8:
            asset_records = pending_records
            break
    else:
        raise ValueError(
            f"{character_id}: still needs {len(all_atlases)} atlases after "
            "maximum 8x downsampling; split the character or implement texture streaming"
        )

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
        frame_list = []
        frame_names = animation_frame_names(
            frames_by_asset.get(asset_path, {}),
            str(animation.get("prefix", "")),
            record["labels"],
        )
        for frame_name in frame_names:
            location = record["frames"].get(frame_name)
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
        "version": 1,
        "renderScalePercent": render_scale_percent,
        "id": character_id,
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

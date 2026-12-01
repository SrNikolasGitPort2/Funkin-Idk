import importlib.util
import json
import struct
import tempfile
import unittest
from pathlib import Path

from PIL import Image

MODULE_PATH = Path(__file__).parents[1] / "tools" / "convert_character.py"
SPEC = importlib.util.spec_from_file_location("convert_character", MODULE_PATH)
converter = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(converter)


class CharacterConverterTests(unittest.TestCase):
    def test_deduplicates_repeated_animation_frames(self):
        repeated = Image.new("RGBA", (120, 120), (20, 40, 60, 255))
        frames = {f"pose-{index:03d}": repeated.copy() for index in range(40)}
        atlases, locations = converter.pack_frames(frames)
        self.assertEqual(len(atlases), 1)
        self.assertEqual(len({(item["atlas"], item["x"], item["y"]) for item in locations.values()}), 1)
        self.assertEqual(len(locations), 40)

    def test_converts_legacy_sparrow_xml_character_atlas(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            output = Path(temp) / "out"
            character_dir = root / "preload" / "data" / "characters"
            sprite_dir = root / "shared" / "images" / "characters" / "legacy"
            character_dir.mkdir(parents=True)
            sprite_dir.mkdir(parents=True)

            (character_dir / "legacy.json").write_text(json.dumps({
                "name": "Legacy",
                "assetPath": "characters/legacy",
                "animations": [
                    {"name": "idle", "prefix": "Idle"},
                    {"name": "singLEFT", "prefix": "Left"},
                ],
            }), encoding="utf-8")
            (sprite_dir / "legacy.xml").write_text(
                '<TextureAtlas imagePath="spritesheet.png">'
                '<SubTexture name="Idle0000" x="0" y="0" width="3" height="3" '
                'frameX="-1" frameY="0" frameWidth="4" frameHeight="3"/>'
                '<SubTexture name="Idle0001" x="3" y="0" width="3" height="3"/>'
                '<SubTexture name="Left0000" x="6" y="0" width="3" height="3"/>'
                '</TextureAtlas>',
                encoding="utf-8",
            )
            Image.new("RGBA", (9, 3), (255, 0, 0, 255)).save(sprite_dir / "atlas-legacy.png")

            manifest_path = converter.convert_character(root, output, "legacy")
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            self.assertEqual(len(manifest["animations"][0]["frames"]), 2)
            self.assertEqual(len(manifest["animations"][1]["frames"]), 1)
            self.assertEqual(len(manifest["atlases"]), 1)

    def test_packs_frames_and_exports_animation_metadata(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            output = Path(temp) / "out"
            character_dir = root / "preload" / "data" / "characters"
            sprite_dir = root / "shared" / "images" / "characters" / "test"
            character_dir.mkdir(parents=True)
            sprite_dir.mkdir(parents=True)

            (character_dir / "test.json").write_text("\ufeff" + json.dumps({
                "name": "Test",
                "assetPath": "shared:characters/test",
                "animations": [
                    {"name": "idle", "prefix": "Idle"},
                    {"name": "death", "prefix": "Death", "assetPath": "shared:characters/test-variant"},
                ],
            }), encoding="utf-8")
            (sprite_dir / "Animation.json").write_text(json.dumps({
                "AN": {"TL": {"L": [{"FR": [{"N": "Idle", "I": 0, "DU": 2}]}]}}
            }), encoding="utf-8")
            (sprite_dir / "spritemap1.json").write_text(json.dumps({
                "ATLAS": {"SPRITES": [
                    {"SPRITE": {"name": "0", "x": 0, "y": 0, "w": 2, "h": 2}},
                    {"SPRITE": {"name": "1", "x": 2, "y": 0, "w": 2, "h": 2}},
                ]}
            }), encoding="utf-8")
            Image.new("RGBA", (4, 2), (255, 0, 0, 255)).save(sprite_dir / "spritemap1.png")

            manifest_path = converter.convert_character(root, output, "test")
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            self.assertEqual(manifest["name"], "Test")
            self.assertEqual(len(manifest["atlases"]), 1)
            self.assertEqual(manifest["animations"][0]["name"], "idle")
            self.assertEqual(len(manifest["animations"][0]["frames"]), 2)
            self.assertEqual(manifest["excludedAnimations"], ["death"])
            atlas_path = manifest_path.parent / manifest["atlases"][0]
            self.assertTrue(atlas_path.is_file())
            atlas_header = struct.unpack("<8sHHHHHHHHI", atlas_path.read_bytes()[:28])
            self.assertLess(atlas_header[2], 512)
            self.assertLess(atlas_header[3], 512)

            binary = (manifest_path.parent / "character.fnfchar").read_bytes()
            header = converter.CHAR_HEADER.unpack_from(binary)
            self.assertEqual(header[0], converter.CHAR_MAGIC)
            self.assertEqual(header[1], 1)
            self.assertEqual(header[2], 1)
            self.assertEqual(header[3], 1)
            self.assertEqual(header[4] & 1, 0)


    def test_converts_legacy_flixel_txt_character_atlas(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            output = Path(temp) / "out"
            character_dir = root / "preload" / "data" / "characters"
            sprite_dir = root / "shared" / "images" / "characters"
            character_dir.mkdir(parents=True)
            sprite_dir.mkdir(parents=True)

            (character_dir / "spirit.json").write_text(json.dumps({
                "name": "Spirit",
                "assetPath": "characters/spirit",
                "animations": [
                    {"name": "idle", "prefix": "idle spirit_"},
                    {"name": "singLEFT", "prefix": "left_"},
                    {"name": "singDOWN", "prefix": "spirit down_"},
                    {"name": "singUP", "prefix": "up_"},
                    {"name": "singRIGHT", "prefix": "right_"},
                ],
            }), encoding="utf-8")
            (sprite_dir / "spirit.txt").write_text(
                "idle spirit_0 = 0 0 4 4\\n"
                "left_0 = 4 0 4 4\\n"
                "spirit down_0 = 8 0 4 4\\n"
                "up_0 = 12 0 4 4\\n"
                "right_0 = 16 0 4 4\\n",
                encoding="utf-8",
            )
            Image.new("RGBA", (20, 4), (255, 0, 0, 255)).save(
                sprite_dir / "spirit.png"
            )

            manifest_path = converter.convert_character(root, output, "spirit")
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            self.assertEqual(len(manifest["animations"]), 5)
            self.assertTrue(all(item["frames"] for item in manifest["animations"]))
            self.assertEqual(len(manifest["atlases"]), 1)


if __name__ == "__main__":
    unittest.main()

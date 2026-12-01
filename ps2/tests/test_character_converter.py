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

    def test_scales_large_frames_to_fit_the_vram_budget(self):
        frames = {str(i): Image.new("RGBA", (400, 400), (255, 0, 0, 255)) for i in range(6)}
        scale, packed = converter.pack_for_budget([frames], 640)
        atlases, locations = packed[0]
        self.assertLess(scale, 1.0)
        self.assertLessEqual(converter.atlas_vram_bytes(atlases), 640 * 1024)
        self.assertEqual(len(locations), 6)
        self.assertEqual(locations["0"]["width"], round(400 * scale))

    def test_small_frames_keep_full_size(self):
        frames = {"0": Image.new("RGBA", (16, 16), (0, 255, 0, 255))}
        scale, _ = converter.pack_for_budget([frames], 640)
        self.assertEqual(scale, 1.0)


if __name__ == "__main__":
    unittest.main()

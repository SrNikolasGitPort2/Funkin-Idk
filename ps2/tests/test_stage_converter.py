import importlib.util
import json
import struct
import tempfile
import unittest
from pathlib import Path

from PIL import Image

MODULE_PATH = Path(__file__).parents[1] / "tools" / "convert_stage.py"
SPEC = importlib.util.spec_from_file_location("convert_stage", MODULE_PATH)
converter = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(converter)


class StageConverterTests(unittest.TestCase):
    def test_downscales_stage_when_props_exceed_eight_atlases(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            output = Path(temp) / "out"
            stage_dir = root / "preload" / "data" / "stages"
            image_dir = root / "shared" / "images"
            stage_dir.mkdir(parents=True)
            image_dir.mkdir(parents=True)

            props = []
            for index in range(9):
                asset = f"large_prop_{index}"
                props.append({
                    "name": asset,
                    "assetPath": asset,
                    "position": [index * 10, 0],
                    "scale": [1, 1],
                })
                Image.new(
                    "RGBA", (508, 508),
                    (index * 20, 255 - index * 20, 80, 255),
                ).save(image_dir / f"{asset}.png")

            (stage_dir / "crowded.json").write_text(json.dumps({
                "name": "Crowded Stage",
                "directory": "",
                "props": props,
            }), encoding="utf-8")

            manifest_path = converter.convert_stage(root, output, "crowded")
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            self.assertLessEqual(len(manifest["atlases"]), 8)
            self.assertTrue(all(prop["frame"] is not None for prop in manifest["props"]))
            self.assertGreater(manifest["props"][0]["scale"][0], 1.0)

    def test_converts_static_stage_props_and_preserves_layout(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            output = Path(temp) / "out"
            stage_dir = root / "preload" / "data" / "stages"
            image_dir = root / "shared" / "images"
            stage_dir.mkdir(parents=True)
            image_dir.mkdir(parents=True)

            (stage_dir / "mainStage.json").write_text("\ufeff" + json.dumps({
                "name": "Main Stage",
                "directory": "week1",
                "cameraZoom": 1.1,
                "characters": {"bf": {"position": [100, 200]}},
                "props": [{
                    "name": "back",
                    "assetPath": "stageback",
                    "position": [-600, -200],
                    "scale": [1, 1],
                    "scroll": [0.9, 0.9],
                    "zIndex": 10,
                }],
            }), encoding="utf-8")
            Image.new("RGBA", (1024, 512), (0, 0, 255, 255)).save(image_dir / "stageback.png")

            manifest_path = converter.convert_stage(root, output, "mainStage")
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            self.assertEqual(manifest["name"], "Main Stage")
            self.assertEqual(manifest["props"][0]["position"], [-600, -200])
            self.assertAlmostEqual(manifest["props"][0]["scale"][0], 1024 / 508, places=4)
            self.assertEqual(manifest["props"][0]["texture"], "atlas_00.fnftex")
            atlas_path = manifest_path.parent / "atlas_00.fnftex"
            self.assertTrue(atlas_path.is_file())
            atlas_header = struct.unpack("<8sHHHHHHHHI", atlas_path.read_bytes()[:28])
            self.assertLess(atlas_header[3], 512)
            binary = (manifest_path.parent / "stage.fnfstage").read_bytes()
            header = converter.STAGE_HEADER.unpack_from(binary)
            self.assertEqual(header[0], converter.STAGE_MAGIC)
            self.assertEqual(header[1], 1)
            self.assertEqual(header[2], 1)
            self.assertEqual(header[3], 1)
            self.assertEqual(manifest["unresolvedAssets"], [])


if __name__ == "__main__":
    unittest.main()

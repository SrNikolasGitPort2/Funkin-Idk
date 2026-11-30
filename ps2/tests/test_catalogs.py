import importlib.util
import json
import tempfile
import unittest
from pathlib import Path


def load_tool(filename, module_name):
    path = Path(__file__).parents[1] / "tools" / filename
    spec = importlib.util.spec_from_file_location(module_name, path)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


song_catalog = load_tool("build_song_catalog.py", "build_song_catalog")
week_converter = load_tool("convert_weeks.py", "convert_weeks")


class CatalogTests(unittest.TestCase):
    def test_builds_freeplay_catalog(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "songs"
            folder = root / "tutorial"
            folder.mkdir(parents=True)
            (folder / "song.pcm").write_bytes(b"pcm")
            (folder / "song.json").write_text(json.dumps({
                "id": "tutorial",
                "name": "Tutorial",
                "difficulties": ["easy", "normal", "hard"],
            }), encoding="utf-8")
            output = song_catalog.build_catalog(root)
            self.assertEqual(output.read_text(encoding="utf-8"), "tutorial|Tutorial|easy,normal,hard\n")

    def test_exports_story_week_catalog(self):
        with tempfile.TemporaryDirectory() as temp:
            assets = Path(temp) / "assets"
            levels = assets / "preload" / "data" / "levels"
            levels.mkdir(parents=True)
            (levels / "week1.json").write_text(json.dumps({
                "name": "DADDY DEAREST",
                "songs": ["bopeebo", "fresh", "dadbattle"],
            }), encoding="utf-8")
            output = week_converter.convert_weeks(assets, Path(temp) / "out")
            self.assertEqual(
                output.read_text(encoding="utf-8"),
                "week1|DADDY DEAREST|bopeebo,fresh,dadbattle\n",
            )


if __name__ == "__main__":
    unittest.main()

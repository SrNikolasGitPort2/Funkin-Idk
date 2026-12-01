import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

MODULE_PATH = Path(__file__).parents[1] / "tools" / "convert_song.py"
SPEC = importlib.util.spec_from_file_location("convert_song", MODULE_PATH)
converter = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(converter)


class SongConverterTests(unittest.TestCase):
    def test_discovers_instrumental_and_all_vocal_tracks(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            for name in ("Inst.ogg", "Voices-bf.ogg", "Voices-gf.ogg"):
                (folder / name).write_bytes(b"test")
            tracks = converter.discover_audio_files(folder)
            self.assertEqual([item.name for item in tracks], [
                "Inst.ogg", "Voices-bf.ogg", "Voices-gf.ogg"
            ])

    def test_can_skip_vocals(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            (folder / "Inst.mp3").write_bytes(b"test")
            (folder / "Voices-bf.mp3").write_bytes(b"test")
            tracks = converter.discover_audio_files(folder, include_vocals=False)
            self.assertEqual([item.name for item in tracks], ["Inst.mp3"])

    def test_exports_song_metadata_for_catalog(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "assets"
            data_dir = root / "preload" / "data" / "songs" / "demo"
            data_dir.mkdir(parents=True)
            (data_dir / "demo-metadata.json").write_text("\\ufeff" + json.dumps({
                "songName": "Demo Song",
                "timeFormat": "ms",
                "timeChanges": [{"t": 0, "bpm": 120}],
                "playData": {"difficulties": ["normal"]},
            }), encoding="utf-8")
            (data_dir / "demo-chart.json").write_text("\\ufeff" + json.dumps({
                "notes": {"normal": [{"t": 100, "d": 0}]},
                "events": [],
            }), encoding="utf-8")
            outputs = converter.convert_song(
                root, Path(temp) / "out", "demo", None, True, False
            )
            info_path = Path(temp) / "out" / "songs" / "demo" / "song.json"
            info = json.loads(info_path.read_text(encoding="utf-8"))
            self.assertEqual(info["name"], "Demo Song")
            self.assertEqual(info["difficulties"], ["normal"])
            self.assertTrue(any(item.name == "normal.fnfchart" for item in outputs))

    def test_can_skip_vocals(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            (folder / "Inst.mp3").write_bytes(b"test")
            (folder / "Voices-bf.mp3").write_bytes(b"test")
            tracks = converter.discover_audio_files(folder, include_vocals=False)
            self.assertEqual([item.name for item in tracks], ["Inst.mp3"])


if __name__ == "__main__":
    unittest.main()

import importlib.util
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


if __name__ == "__main__":
    unittest.main()

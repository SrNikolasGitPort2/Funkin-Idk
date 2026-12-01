import importlib.util
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).parents[1] / "tools"
import sys
sys.path.insert(0, str(TOOLS))
spec = importlib.util.spec_from_file_location("create_test_package", TOOLS / "create_test_package.py")
module = importlib.util.module_from_spec(spec)
assert spec.loader is not None
spec.loader.exec_module(module)


class TestPackageTests(unittest.TestCase):
    def test_creates_bootable_catalog_and_song_fixture(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = module.build_test_package(Path(temporary))
            self.assertEqual(
                (root / "songs" / "catalog.txt").read_text(encoding="utf-8"),
                "ps2-test|PS2 Test Tone|normal\n",
            )
            self.assertEqual(
                (root / "weeks" / "catalog.txt").read_text(encoding="utf-8"),
                "ps2-test-week|PS2 TEST WEEK|ps2-test\n",
            )
            song = root / "songs" / "ps2-test"
            self.assertGreater((song / "normal.fnfchart").stat().st_size, 32)
            self.assertEqual((song / "song.pcm").stat().st_size, 48000 * 8 * 4)
            self.assertTrue((root / "TESTING.txt").is_file())


if __name__ == "__main__":
    unittest.main()

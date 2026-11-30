import importlib.util
import struct
import unittest
from pathlib import Path

MODULE_PATH = Path(__file__).parents[1] / "tools" / "convert_chart.py"
SPEC = importlib.util.spec_from_file_location("convert_chart", MODULE_PATH)
converter = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(converter)


class ConverterTests(unittest.TestCase):
    def test_converts_notes_tempos_sustains_and_kinds(self):
        metadata = {
            "timeFormat": "ms",
            "timeChanges": [{"t": 0, "bpm": 120}, {"t": 10000, "bpm": 150, "n": 3, "d": 4}],
        }
        chart = {
            "events": [],
            "notes": {
                "normal": [
                    {"t": 500, "d": 0, "l": 250},
                    {"t": 1000, "d": 3, "k": "Hurt Note"},
                ]
            },
        }
        data = converter.convert(metadata, chart, "normal")
        magic, version, header_size, note_count, tempo_count, kind_count, flags = converter.HEADER.unpack_from(data)
        self.assertEqual(magic, converter.MAGIC)
        self.assertEqual(version, 1)
        self.assertEqual(header_size, converter.HEADER.size)
        self.assertEqual((note_count, tempo_count, kind_count), (2, 2, 1))
        self.assertEqual(flags, 0)

        first_tempo = converter.TEMPO.unpack_from(data, header_size)
        self.assertEqual(first_tempo[0], 0)
        self.assertAlmostEqual(first_tempo[1], 120.0)

        note_offset = header_size + 2 * converter.TEMPO.size
        first_note = converter.NOTE.unpack_from(data, note_offset)
        self.assertEqual(first_note[:3], (500000, 0, 250000))

    def test_rejects_non_millisecond_timing(self):
        with self.assertRaises(ValueError):
            converter.convert(
                {"timeFormat": "ticks", "timeChanges": [{"t": 0, "bpm": 120}]},
                {"notes": {"normal": []}},
                "normal",
            )

    def test_marks_unported_events(self):
        data = converter.convert(
            {"timeFormat": "ms", "timeChanges": [{"t": 0, "bpm": 100}]},
            {"events": [{"t": 100, "e": "FocusCamera"}], "notes": {"normal": []}},
            "normal",
        )
        flags = converter.HEADER.unpack_from(data)[-1]
        self.assertTrue(flags & converter.FLAG_HAS_UNPORTED_EVENTS)


if __name__ == "__main__":
    unittest.main()

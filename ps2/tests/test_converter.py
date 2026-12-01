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
        magic, version, header_size, note_count, tempo_count, kind_count, event_count, flags = converter.HEADER.unpack_from(data)
        self.assertEqual(magic, converter.MAGIC)
        self.assertEqual(version, 2)
        self.assertEqual(header_size, converter.HEADER.size)
        self.assertEqual((note_count, tempo_count, kind_count, event_count), (2, 2, 1, 0))
        self.assertEqual(flags, 0)

        first_tempo = converter.TEMPO.unpack_from(data, header_size)
        self.assertEqual(first_tempo[0], 0)
        self.assertAlmostEqual(first_tempo[1], 120.0)

        note_offset = header_size + 2 * converter.TEMPO.size
        first_note = converter.NOTE.unpack_from(data, note_offset)
        self.assertEqual(first_note[:3], (500000, 0, 250000))

    def test_accepts_charts_with_more_than_256_events(self):
        events = [
            {"t": index * 10, "e": "FocusCamera", "v": {"char": index % 3}}
            for index in range(468)
        ]
        data = converter.convert(
            {"timeFormat": "ms", "timeChanges": [{"t": 0, "bpm": 120}]},
            {"notes": {"normal": [{"t": 100, "d": 0}]}, "events": events},
            "normal",
        )
        header = converter.HEADER.unpack_from(data)
        self.assertEqual(header[6], 468)

    def test_rejects_non_millisecond_timing(self):
        with self.assertRaises(ValueError):
            converter.convert(
                {"timeFormat": "ticks", "timeChanges": [{"t": 0, "bpm": 120}]},
                {"notes": {"normal": []}},
                "normal",
            )

    def test_converts_common_camera_and_character_events(self):
        chart = {
            "events": [
                {"t": 0, "e": "FocusCamera", "v": {"char": 1, "x": 12, "y": -4}},
                {"t": 100, "e": "ZoomCamera", "v": {"zoom": 1.3, "duration": 4}},
                {"t": 150, "e": "Camera Follow Pos", "v": [20, -10]},
                {"t": 200, "e": "PlayAnimation", "v": {"target": "dad", "anim": "cheer"}},
                {"t": 300, "e": "UnimplementedEvent", "v": 1},
            ],
            "notes": {"normal": []},
        }
        data = converter.convert(
            {"timeFormat": "ms", "timeChanges": [{"t": 0, "bpm": 100}]},
            chart,
            "normal",
        )
        header = converter.HEADER.unpack_from(data)
        self.assertEqual(header[6], 5)
        self.assertTrue(header[7] & converter.FLAG_HAS_UNPORTED_EVENTS)

        offset = converter.HEADER.size + converter.TEMPO.size
        focus = converter.EVENT.unpack_from(data, offset)
        self.assertEqual(focus[:4], (0, converter.EVENT_FOCUS_CAMERA, 1, 0))
        self.assertEqual(focus[4:], (12.0, -4.0))

        offset += converter.EVENT.size
        zoom = converter.EVENT.unpack_from(data, offset)
        self.assertEqual(zoom[1], converter.EVENT_ZOOM_CAMERA)
        self.assertAlmostEqual(zoom[4], 1.3)
        self.assertAlmostEqual(zoom[5], 4.0)

        offset += converter.EVENT.size
        camera_follow = converter.EVENT.unpack_from(data, offset)
        self.assertEqual(camera_follow[1], converter.EVENT_CAMERA_FOLLOW_POS)
        self.assertEqual(camera_follow[4:], (20.0, -10.0))

        offset += converter.EVENT.size
        animation = converter.EVENT.unpack_from(data, offset)
        self.assertEqual(animation[1], converter.EVENT_PLAY_ANIMATION)
        self.assertEqual(animation[2], 0)
        self.assertEqual(data[offset + converter.EVENT.size:offset + converter.EVENT.size + animation[3]], b"cheer")


if __name__ == "__main__":
    unittest.main()

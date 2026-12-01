#!/usr/bin/env python3
"""Create a tiny, original smoke-test song package for the PS2 runtime.

The generated tone is a technical audio test signal, not FNF music. It lets
users verify menu loading, chart parsing, note timing and SPU2 playback before
converting their own legally obtained song assets.
"""
from __future__ import annotations

import argparse
import json
import math
import struct
from pathlib import Path

from convert_chart import convert as convert_chart


def build_test_package(output_root: Path) -> Path:
    root = output_root / "FNF"
    song_dir = root / "songs" / "ps2-test"
    song_dir.mkdir(parents=True, exist_ok=True)

    metadata = {
        "timeFormat": "ms",
        "songName": "PS2 Test Tone",
        "timeChanges": [{"t": 0, "bpm": 120, "n": 4, "d": 4}],
    }
    notes = []
    # Eight measures of simple player notes, followed by opponent notes.
    for index in range(16):
        notes.append({"t": 750 + index * 375, "d": index % 4, "l": 0})
    for index in range(8):
        notes.append({"t": 750 + index * 750, "d": 4 + (index % 4), "l": 0})
    chart = {"notes": {"normal": notes}, "events": []}
    chart_path = song_dir / "normal.fnfchart"
    chart_path.write_bytes(convert_chart(metadata, chart, "normal"))

    # Raw signed 16-bit little-endian stereo PCM at 48 kHz, as expected by audsrv.
    sample_rate = 48000
    duration_seconds = 8
    frequency = 220.0
    with (song_dir / "song.pcm").open("wb") as audio:
        for frame in range(sample_rate * duration_seconds):
            sample = int(math.sin(2.0 * math.pi * frequency * frame / sample_rate) * 3500)
            audio.write(struct.pack("<hh", sample, sample))

    (song_dir / "song.json").write_text(json.dumps({
        "id": "ps2-test",
        "name": "PS2 Test Tone",
        "difficulties": ["normal"],
        "audio": "song.pcm",
    }, indent=2), encoding="utf-8")
    (root / "songs" / "catalog.txt").write_text(
        "ps2-test|PS2 Test Tone|normal\n", encoding="utf-8"
    )
    (root / "weeks").mkdir(parents=True, exist_ok=True)
    (root / "weeks" / "catalog.txt").write_text(
        "ps2-test-week|PS2 TEST WEEK|ps2-test\n", encoding="utf-8"
    )
    (root / "TESTING.txt").write_text(
        "PS2 PORT SMOKE TEST PACKAGE\n"
        "This package contains an original synthesized test tone and a small test chart.\n"
        "Copy the FNF folder to the root of a USB drive, then launch funkin-ps2.elf.\n"
        "In the menu, choose FREEPLAY > PS2 TEST TONE > NORMAL.\n"
        "D-pad selects menu items; CROSS confirms; CIRCLE goes back; START pauses.\n"
        "This is a technical test fixture, not the original FNF soundtrack or full game assets.\n",
        encoding="utf-8",
    )
    return root


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path("ps2/build/test-assets"))
    args = parser.parse_args()
    root = build_test_package(args.output)
    print(f"Created smoke-test package: {root}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

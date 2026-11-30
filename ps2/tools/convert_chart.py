#!/usr/bin/env python3
"""Convert one modern FNF chart difficulty into the compact FNF-PS2C binary format.

Supported source timing: milliseconds ("ms"). Notes retain their strumline data,
sustain length and note-kind names. Song events are currently reported in the
header flags; their behavior is not yet implemented by the PS2 runtime.
"""
from __future__ import annotations

import argparse
import json
import math
import struct
from pathlib import Path
from typing import Any

MAGIC = b"FNFPS2C\0"
VERSION = 1
HEADER = struct.Struct("<8sHHIIII")
TEMPO = struct.Struct("<QfHH")
NOTE = struct.Struct("<QHIHH")
FLAG_HAS_UNPORTED_EVENTS = 1 << 0


def _milliseconds_to_us(value: Any, label: str) -> int:
    number = float(value)
    if not math.isfinite(number) or number < 0:
        raise ValueError(f"{label} must be a finite non-negative number")
    return int(round(number * 1000.0))


def convert(metadata: dict[str, Any], chart: dict[str, Any], difficulty: str) -> bytes:
    time_format = metadata.get("timeFormat", "ms")
    if time_format != "ms":
        raise ValueError(
            f"Unsupported timeFormat {time_format!r}; this converter currently accepts only 'ms'"
        )

    difficulties = chart.get("notes")
    if not isinstance(difficulties, dict) or difficulty not in difficulties:
        available = ", ".join(sorted(difficulties.keys())) if isinstance(difficulties, dict) else "none"
        raise ValueError(f"Difficulty {difficulty!r} not found. Available: {available}")

    raw_notes = difficulties[difficulty]
    if not isinstance(raw_notes, list):
        raise ValueError("The selected difficulty must contain a note array")

    raw_tempos = metadata.get("timeChanges")
    if not isinstance(raw_tempos, list) or not raw_tempos:
        raise ValueError("metadata.timeChanges must contain at least one BPM change")

    tempos: list[tuple[int, float, int, int]] = []
    for index, item in enumerate(raw_tempos):
        if not isinstance(item, dict):
            raise ValueError(f"timeChanges[{index}] must be an object")
        bpm = float(item.get("bpm", 0))
        if not math.isfinite(bpm) or bpm <= 0:
            raise ValueError(f"timeChanges[{index}].bpm must be positive")
        beat_times = item.get("bt", [])
        inferred_numerator = len(beat_times) if isinstance(beat_times, list) and beat_times else 4
        numerator = int(item.get("n", inferred_numerator))
        denominator = int(item.get("d", 4))
        if numerator < 1 or denominator < 1:
            raise ValueError(f"timeChanges[{index}] has an invalid time signature")
        tempos.append((
            _milliseconds_to_us(item.get("t", 0), f"timeChanges[{index}].t"),
            bpm,
            numerator,
            denominator,
        ))
    tempos.sort(key=lambda item: item[0])

    kinds = sorted({
        str(note.get("k", ""))
        for note in raw_notes
        if isinstance(note, dict) and note.get("k")
    })
    if any(len(kind.encode("utf-8")) > 255 for kind in kinds):
        raise ValueError("A note kind name exceeds the 255-byte format limit")
    kind_ids = {name: index + 1 for index, name in enumerate(kinds)}

    notes: list[tuple[int, int, int, int, int]] = []
    for index, item in enumerate(raw_notes):
        if not isinstance(item, dict):
            raise ValueError(f"notes[{index}] must be an object")
        data = int(item.get("d", -1))
        if data < 0 or data > 65535:
            raise ValueError(f"notes[{index}].d is outside the supported 0..65535 range")
        length_us = _milliseconds_to_us(item.get("l", 0), f"notes[{index}].l")
        time_us = _milliseconds_to_us(item.get("t", -1), f"notes[{index}].t")
        kind = str(item.get("k", "") or "")
        notes.append((time_us, data, length_us, kind_ids.get(kind, 0), 0))
    notes.sort(key=lambda item: (item[0], item[1]))

    flags = FLAG_HAS_UNPORTED_EVENTS if chart.get("events") else 0
    header = HEADER.pack(MAGIC, VERSION, HEADER.size, len(notes), len(tempos), len(kinds), flags)
    body = bytearray(header)
    for time_us, bpm, numerator, denominator in tempos:
        body.extend(TEMPO.pack(time_us, bpm, numerator, denominator))
    for record in notes:
        body.extend(NOTE.pack(*record))
    for kind in kinds:
        encoded = kind.encode("utf-8")
        body.append(len(encoded))
        body.extend(encoded)
    return bytes(body)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("metadata", type=Path, help="song metadata JSON")
    parser.add_argument("chart", type=Path, help="song chart JSON")
    parser.add_argument("difficulty", help="difficulty ID, e.g. easy, normal, hard")
    parser.add_argument("-o", "--output", type=Path, required=True, help="output .fnfchart file")
    args = parser.parse_args()

    metadata = json.loads(args.metadata.read_text(encoding="utf-8"))
    chart = json.loads(args.chart.read_text(encoding="utf-8"))
    payload = convert(metadata, chart, args.difficulty)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(payload)

    flags = HEADER.unpack_from(payload)[-1]
    print(f"Wrote {len(payload)} bytes: {args.output}")
    print(f"Difficulty: {args.difficulty}; notes: {len(chart['notes'][args.difficulty])}")
    if flags & FLAG_HAS_UNPORTED_EVENTS:
        print("WARNING: song events are present and are not yet executed by the PS2 runtime.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

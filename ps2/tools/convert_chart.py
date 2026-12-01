#!/usr/bin/env python3
"""Convert one modern FNF chart difficulty into the compact FNF-PS2C binary format.

Supports millisecond timing, BPM/time-signature changes, player/opponent notes,
sustain lengths, note-kind names, and the common FocusCamera, ZoomCamera,
PlayAnimation and Hey! song events. Unknown event types are preserved as
metadata and flagged for the runtime.
"""
from __future__ import annotations

import argparse
import json
import math
import struct
from pathlib import Path
from typing import Any

MAGIC = b"FNFPS2C\0"
VERSION = 2
HEADER = struct.Struct("<8sHHIIIII")
TEMPO = struct.Struct("<QfHH")
NOTE = struct.Struct("<QHIHH")
EVENT = struct.Struct("<QBBHff")

FLAG_HAS_UNPORTED_EVENTS = 1 << 0
EVENT_UNKNOWN = 0
EVENT_FOCUS_CAMERA = 1
EVENT_ZOOM_CAMERA = 2
EVENT_PLAY_ANIMATION = 3
EVENT_HEY = 4
EVENT_CAMERA_FOLLOW_POS = 5
MAX_EVENTS = 1024


def _milliseconds_to_us(value: Any, label: str) -> int:
    number = float(value)
    if not math.isfinite(number) or number < 0:
        raise ValueError(f"{label} must be a finite non-negative number")
    return int(round(number * 1000.0))


def _target_id(value: Any, default: int = 0) -> int:
    candidate = value
    if isinstance(value, dict):
        candidate = value.get("char", value.get("target", default))
    if isinstance(candidate, (int, float)):
        result = int(candidate)
        return result if 0 <= result <= 2 else default
    names = {"dad": 0, "opponent": 0, "bf": 1, "boyfriend": 1,
             "player": 1, "gf": 2, "girlfriend": 2}
    return names.get(str(candidate).lower(), default)


def _convert_events(raw_events: Any) -> tuple[list[tuple[int, int, int, str, float, float]], bool]:
    if raw_events is None:
        return [], False
    if not isinstance(raw_events, list):
        raise ValueError("chart.events must be an array")

    converted = []
    has_unknown = False
    for index, item in enumerate(raw_events):
        if not isinstance(item, dict):
            raise ValueError(f"events[{index}] must be an object")

        time_us = _milliseconds_to_us(item.get("t", 0), f"events[{index}].t")
        event_name = str(item.get("e", ""))
        value = item.get("v")
        event_type = EVENT_UNKNOWN
        target = 255
        name = event_name
        value1 = 0.0
        value2 = 0.0

        if event_name == "FocusCamera":
            event_type = EVENT_FOCUS_CAMERA
            target = _target_id(value, 0)
            if isinstance(value, dict):
                value1 = float(value.get("x", 0))
                value2 = float(value.get("y", 0))
            name = ""
        elif event_name == "ZoomCamera":
            event_type = EVENT_ZOOM_CAMERA
            if isinstance(value, dict):
                value1 = float(value.get("zoom", 1.0))
                value2 = float(value.get("duration", 0.0))
            else:
                value1 = float(value if value is not None else 1.0)
            name = ""
        elif event_name == "PlayAnimation":
            event_type = EVENT_PLAY_ANIMATION
            if not isinstance(value, dict):
                value = {}
            target = _target_id(value.get("target", "dad"), 0)
            name = str(value.get("anim", ""))
        elif event_name == "Hey!":
            event_type = EVENT_HEY
            target = _target_id(value, 1)
            name = "hey"
        elif event_name == "Camera Follow Pos":
            event_type = EVENT_CAMERA_FOLLOW_POS
            if isinstance(value, dict):
                value1 = float(value.get("x", 0.0))
                value2 = float(value.get("y", 0.0))
            elif isinstance(value, list) and len(value) >= 2:
                value1 = float(value[0])
                value2 = float(value[1])
            name = ""
        else:
            has_unknown = True

        if not math.isfinite(value1) or not math.isfinite(value2):
            raise ValueError(f"events[{index}] contains a non-finite value")
        if len(name.encode("utf-8")) > 63:
            raise ValueError(f"events[{index}] name exceeds 63 bytes")
        converted.append((time_us, event_type, target, name, value1, value2))

    converted.sort(key=lambda item: item[0])
    if len(converted) > MAX_EVENTS:
        raise ValueError(f"chart has {len(converted)} events; maximum is {MAX_EVENTS}")
    return converted, has_unknown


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
    if any(len(kind.encode("utf-8")) >= 64 for kind in kinds):
        raise ValueError("A note kind name exceeds the 63-byte runtime limit")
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

    events, has_unknown_events = _convert_events(chart.get("events", []))
    flags = FLAG_HAS_UNPORTED_EVENTS if has_unknown_events else 0
    header = HEADER.pack(
        MAGIC, VERSION, HEADER.size,
        len(notes), len(tempos), len(kinds), len(events), flags
    )
    body = bytearray(header)
    for time_us, bpm, numerator, denominator in tempos:
        body.extend(TEMPO.pack(time_us, bpm, numerator, denominator))
    for record in notes:
        body.extend(NOTE.pack(*record))
    for kind in kinds:
        encoded = kind.encode("utf-8")
        body.append(len(encoded))
        body.extend(encoded)
    for time_us, event_type, target, name, value1, value2 in events:
        encoded = name.encode("utf-8")
        body.extend(EVENT.pack(time_us, event_type, target, len(encoded), value1, value2))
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

    header = HEADER.unpack_from(payload)
    print(f"Wrote {len(payload)} bytes: {args.output}")
    print(f"Difficulty: {args.difficulty}; notes: {len(chart['notes'][args.difficulty])}; events: {header[6]}")
    if header[7] & FLAG_HAS_UNPORTED_EVENTS:
        print("WARNING: some event types are preserved but not executed by the PS2 runtime.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

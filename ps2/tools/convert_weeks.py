#!/usr/bin/env python3
"""Export upstream FNF level/week metadata for the PS2 Story Mode selector."""
from __future__ import annotations

import argparse
import json
from pathlib import Path


def convert_weeks(assets_root: Path, output_root: Path) -> Path:
    levels_dir = assets_root / "preload" / "data" / "levels"
    entries = []
    if levels_dir.is_dir():
        for source in sorted(levels_dir.glob("*.json")):
            data = json.loads(source.read_text(encoding="utf-8-sig"))
            songs = [str(song).replace("|", " ") for song in data.get("songs", [])]
            if not songs:
                continue
            week_id = source.stem.replace("|", " ")
            name = str(data.get("name", week_id)).replace("|", " ")
            entries.append((week_id, name, songs))

    output = output_root / "weeks" / "catalog.txt"
    output.parent.mkdir(parents=True, exist_ok=True)
    lines = [f"{week_id}|{name}|{','.join(songs)}" for week_id, name, songs in entries]
    output.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
    return output


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", type=Path, default=Path("assets"))
    parser.add_argument("--output", type=Path, default=Path("ps2/assets"))
    args = parser.parse_args()
    print(convert_weeks(args.assets, args.output))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

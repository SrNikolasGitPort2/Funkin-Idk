#!/usr/bin/env python3
"""Build a plain-text Freeplay catalog from converted PS2 song packages."""
from __future__ import annotations

import argparse
import json
from pathlib import Path


def build_catalog(songs_root: Path) -> Path:
    entries = []
    for info_path in sorted(songs_root.glob("*/song.json")):
        info = json.loads(info_path.read_text(encoding="utf-8"))
        song_id = str(info.get("id", info_path.parent.name)).replace("|", " ")
        name = str(info.get("name", song_id)).replace("|", " ")
        difficulties = [str(value) for value in info.get("difficulties", [])]
        audio_file = info_path.parent / str(info.get("audio", "song.pcm"))
        if not difficulties or not audio_file.is_file():
            continue
        entries.append((song_id, name, difficulties))

    output = songs_root / "catalog.txt"
    output.parent.mkdir(parents=True, exist_ok=True)
    lines = [f"{song_id}|{name}|{','.join(difficulties)}" for song_id, name, difficulties in entries]
    output.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
    return output


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--songs", type=Path, default=Path("ps2/assets/songs"))
    args = parser.parse_args()
    print(build_catalog(args.songs))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

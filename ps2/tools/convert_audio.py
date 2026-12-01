#!/usr/bin/env python3
"""Convert an FNF OGG/MP3/WAV track to PS2 audsrv raw PCM format.

Requires ffmpeg on the host computer. Output is 48 kHz, signed 16-bit,
stereo, little-endian PCM (no WAV header) for streaming in bounded chunks.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="source audio file (OGG, MP3, WAV, etc.)")
    parser.add_argument("output", type=Path, help="output raw .pcm file")
    args = parser.parse_args()

    ffmpeg = shutil.which("ffmpeg")
    if ffmpeg is None:
        parser.error("ffmpeg was not found; install ffmpeg and add it to PATH")
    if not args.input.is_file():
        parser.error(f"input file does not exist: {args.input}")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    command = [
        ffmpeg, "-hide_banner", "-loglevel", "error", "-y",
        "-i", str(args.input),
        "-vn", "-f", "s16le", "-acodec", "pcm_s16le",
        "-ar", "48000", "-ac", "2", str(args.output),
    ]
    subprocess.run(command, check=True)
    print(f"Created {args.output} ({args.output.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

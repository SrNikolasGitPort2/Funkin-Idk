#!/usr/bin/env python3
"""Convert a modern FNF song folder into PS2 chart files and one mixed PCM track.

Expected upstream layout:
  assets/preload/data/songs/<song>/<song>-metadata.json
  assets/preload/data/songs/<song>/<song>-chart.json
  assets/songs/<song>/Inst.ogg
  assets/songs/<song>/Voices-*.ogg

Requires FFmpeg unless --charts-only is used.
"""
from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from convert_chart import convert as convert_chart


def _find_audio_file(directory: Path, stem: str) -> Path | None:
    for extension in (".ogg", ".mp3", ".wav"):
        candidate = directory / f"{stem}{extension}"
        if candidate.is_file():
            return candidate
    return None


def discover_audio_files(directory: Path, include_vocals: bool = True) -> list[Path]:
    instrumental = _find_audio_file(directory, "Inst")
    if instrumental is None:
        raise FileNotFoundError(f"instrumental track not found in {directory}")

    tracks = [instrumental]
    if include_vocals:
        vocals = sorted(directory.glob("Voices*.ogg"))
        if not vocals:
            vocals = sorted(directory.glob("Voices*.mp3"))
        if not vocals:
            vocals = sorted(directory.glob("Voices*.wav"))
        tracks.extend(vocals)
    return tracks


def mix_audio(tracks: list[Path], output: Path) -> None:
    ffmpeg = shutil.which("ffmpeg")
    if ffmpeg is None:
        raise RuntimeError("ffmpeg was not found; install FFmpeg and add it to PATH")

    command = [ffmpeg, "-hide_banner", "-loglevel", "error", "-y"]
    for track in tracks:
        command.extend(["-i", str(track)])

    if len(tracks) == 1:
        command.extend(["-map", "0:a:0"])
    else:
        inputs = "".join(f"[{index}:a:0]" for index in range(len(tracks)))
        command.extend([
            "-filter_complex",
            f"{inputs}amix=inputs={len(tracks)}:duration=longest:dropout_transition=0:normalize=1[aout]",
            "-map", "[aout]",
        ])

    command.extend([
        "-vn", "-ar", "48000", "-ac", "2",
        "-c:a", "pcm_s16le", "-f", "s16le", str(output),
    ])
    output.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(command, check=True)


def convert_song(assets_root: Path, output_root: Path, song_id: str,
                 difficulties: list[str] | None, charts_only: bool, no_vocals: bool) -> list[Path]:
    song_data_dir = assets_root / "preload" / "data" / "songs" / song_id
    metadata_path = song_data_dir / f"{song_id}-metadata.json"
    chart_path = song_data_dir / f"{song_id}-chart.json"

    if not metadata_path.is_file() or not chart_path.is_file():
        raise FileNotFoundError(f"missing metadata/chart JSON in {song_data_dir}")

    metadata = json.loads(metadata_path.read_text(encoding="utf-8-sig"))
    chart = json.loads(chart_path.read_text(encoding="utf-8-sig"))
    available = chart.get("notes", {})
    if difficulties is None:
        difficulties = metadata.get("playData", {}).get("difficulties") or sorted(available.keys())

    song_output = output_root / "songs" / song_id
    song_output.mkdir(parents=True, exist_ok=True)
    outputs = []

    for difficulty in difficulties:
        payload = convert_chart(metadata, chart, difficulty)
        target = song_output / f"{difficulty}.fnfchart"
        target.write_bytes(payload)
        outputs.append(target)

    song_info = {
        "id": song_id,
        "name": metadata.get("songName", song_id),
        "difficulties": difficulties,
        "audio": "song.pcm",
    }
    info_path = song_output / "song.json"
    info_path.write_text(json.dumps(song_info, indent=2), encoding="utf-8")
    outputs.append(info_path)

    if not charts_only:
        audio_dir = assets_root / "songs" / song_id
        tracks = discover_audio_files(audio_dir, include_vocals=not no_vocals)
        audio_target = song_output / "song.pcm"
        mix_audio(tracks, audio_target)
        outputs.append(audio_target)

    return outputs


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("song", help="song ID, e.g. tutorial")
    parser.add_argument("--assets", type=Path, default=Path("assets"), help="checked-out FNF assets submodule")
    parser.add_argument("--output", type=Path, default=Path("ps2/assets"), help="PS2 output root")
    parser.add_argument("--difficulty", action="append", help="difficulty to convert (repeatable; default: all)")
    parser.add_argument("--charts-only", action="store_true", help="convert charts without invoking FFmpeg")
    parser.add_argument("--no-vocals", action="store_true", help="mix instrumental only")
    args = parser.parse_args()

    outputs = convert_song(
        args.assets, args.output, args.song,
        args.difficulty, args.charts_only, args.no_vocals
    )
    for output in outputs:
        print(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

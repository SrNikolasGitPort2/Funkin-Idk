#!/usr/bin/env python3
"""Convert one modern FNF song (base, Erect, or Pico Mix) into PS2 chart/audio files."""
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


def discover_audio_files(directory: Path, include_vocals: bool = True,
                         variant: str | None = None) -> list[Path]:
    instrumental_stem = "Inst" if not variant else f"Inst-{variant}"
    instrumental = _find_audio_file(directory, instrumental_stem)
    if instrumental is None:
        raise FileNotFoundError(f"{instrumental_stem} track not found in {directory}")

    tracks = [instrumental]
    if include_vocals:
        vocals = []
        for extension in (".ogg", ".mp3", ".wav"):
            for path in directory.glob(f"Voices*{extension}"):
                stem = path.stem
                is_variant = stem.endswith("-erect") or stem.endswith("-pico")
                if variant is None and not is_variant:
                    vocals.append(path)
                elif variant is not None and stem.endswith(f"-{variant}"):
                    vocals.append(path)
        tracks.extend(sorted(set(vocals)))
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
                 difficulties: list[str] | None, charts_only: bool, no_vocals: bool,
                 variant: str | None = None) -> list[Path]:
    song_data_dir = assets_root / "preload" / "data" / "songs" / song_id
    suffix = f"-{variant}" if variant else ""
    metadata_path = song_data_dir / f"{song_id}-metadata{suffix}.json"
    chart_path = song_data_dir / f"{song_id}-chart{suffix}.json"

    if not metadata_path.is_file() or not chart_path.is_file():
        raise FileNotFoundError(f"missing metadata/chart JSON for {song_id}{suffix} in {song_data_dir}")

    metadata = json.loads(metadata_path.read_text(encoding="utf-8-sig"))
    chart = json.loads(chart_path.read_text(encoding="utf-8-sig"))
    available = chart.get("notes", {})
    if difficulties is None:
        difficulties = metadata.get("playData", {}).get("difficulties") or sorted(available.keys())
    difficulties = [difficulty for difficulty in difficulties if difficulty in available]
    if not difficulties:
        raise ValueError(f"no supported chart difficulties found for {song_id}{suffix}")

    package_id = f"{song_id}-{variant}" if variant else song_id
    song_output = output_root / "songs" / package_id
    song_output.mkdir(parents=True, exist_ok=True)
    outputs = []

    for difficulty in difficulties:
        payload = convert_chart(metadata, chart, difficulty)
        target = song_output / f"{difficulty}.fnfchart"
        target.write_bytes(payload)
        outputs.append(target)

    song_info = {
        "id": package_id,
        "name": metadata.get("songName", package_id),
        "difficulties": difficulties,
        "audio": "song.pcm",
        "variant": variant or "standard",
    }
    info_path = song_output / "song.json"
    info_path.write_text(json.dumps(song_info, indent=2), encoding="utf-8")
    outputs.append(info_path)

    if not charts_only:
        audio_dir = assets_root / "songs" / song_id
        tracks = discover_audio_files(audio_dir, include_vocals=not no_vocals, variant=variant)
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
    parser.add_argument("--variant", choices=("erect", "pico"), help="alternate chart/audio set")
    parser.add_argument("--charts-only", action="store_true", help="convert charts without invoking FFmpeg")
    parser.add_argument("--no-vocals", action="store_true", help="mix instrumental only")
    args = parser.parse_args()

    outputs = convert_song(
        args.assets, args.output, args.song,
        args.difficulty, args.charts_only, args.no_vocals, args.variant
    )
    for output in outputs:
        print(output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

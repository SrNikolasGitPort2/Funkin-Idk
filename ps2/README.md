# Friday Night Funkin' — PlayStation 2 port

This directory is a separate native PS2 runtime. It does not change the existing HaxeFlixel/Lime targets.

## Target platforms

- Physical PlayStation 2, launched as a homebrew ELF.
- PCSX2, using the same ELF build.

## Implemented foundation

- PS2SDK Makefile producing `build/funkin-ps2.elf`.
- GS/gsKit initialization and a low-cost four-lane video test scene.
- DualShock 2 input adapter using PS2SDK `libpad`.
- SPU2 audio initialization and bounded PCM streaming through `audsrv`.
- fileXio plus USB mass-storage driver initialization for `mass:` content paths.
- Four-lane rhythm judgement core with frame-rate-independent microsecond timestamps and sustain holds.
- First playable chart loop: load converted chart, render both four-lane strumlines, autoplay opponent notes, judge player inputs and sustain holds against the audio clock.
- Host-side chart converter for one modern FNF difficulty at a time.
- Host-side audio conversion helper using FFmpeg to create streamable raw PCM.
- RGBA5551 texture converter and GS VRAM texture loader for power-of-two images.
- Host-side tests and a GitHub Actions build job.

## Current limitations

**This is an early playable gameplay prototype, not a complete FNF port.** The current ELF can start a four-lane chart when launched with valid chart and PCM paths; without them it shows a platform bring-up scene. It can load a converted chart, render falling notes and judge four-lane inputs against the audio clock when chart/PCM paths are supplied. It still does not draw original FNF assets, execute song events/custom note kinds, provide character/stage logic, menus, Story Mode or Freeplay. The filesystem modules are now loaded by the ELF, but USB device detection, file access and audio playback still require PCSX2 and physical-console validation.

The chart converter currently accepts charts using millisecond timing (`timeFormat: "ms"`). It preserves note time, strumline data, sustain length, BPM changes and note-kind names in the converted file. Song events are flagged but not executed by the runtime yet. Custom note-kind behavior is also not implemented.

## Build

Install a current PS2DEV toolchain with PS2SDK and gsKit, then:

```sh
make -C ps2
```

The ELF is written to `ps2/build/funkin-ps2.elf`.

Run portable gameplay-core tests:

```sh
make -C ps2 -f Makefile.host test
python3 -m unittest discover -s ps2/tests -p "test_*.py"
```

## Convert a chart

```sh
python3 ps2/tools/convert_chart.py \
  path/to/song-metadata.json \
  path/to/song-chart.json \
  normal \
  --output ps2/assets/song.fnfchart
```

The converter only handles the chart data format documented in `docs/FNFC-SPEC.md` when timing is expressed in milliseconds. The C loader reads the generated file into bounded memory. Song events are flagged but not executed yet.

## Convert audio

Install FFmpeg on the host computer, then convert an instrumental or vocal track:

```sh
python3 ps2/tools/convert_audio.py path/to/Inst.ogg ps2/assets/Inst.pcm
```

The output is raw 48 kHz, signed 16-bit, stereo PCM. It is streamed in 4 KiB chunks; the complete track is not loaded into EE RAM. The runtime streams in a dedicated EE worker thread. The current ELF accepts the chart path as `argv[1]` and PCM path as `argv[2]`; without both arguments it shows the diagnostic scene. The texture converter/loader exists, but the current gameplay scene still uses primitive shapes rather than original sprite assets.

## Performance direction

- Keep song loading bounded; do not load the full song library into RAM.
- Stream music and preload only the active song's data.
- Use small atlases and a bounded texture cache.
- Minimize per-frame allocation and GS state changes.
- Synchronize note judgement to the audio clock, not the render loop.
- Scale optional visual effects to protect note readability and frame pacing.
- Validate on PCSX2 and real hardware; 60 FPS remains a target, not a verified result.

## Next milestones

1. Verify the current gameplay ELF build and boot on PCSX2 and physical hardware.
2. Validate fileXio/USB `mass:` access and audio playback on PCSX2 and hardware.
3. Add sustain holds, opponent strumline, scoring UI and song events.
4. Add hit feedback, score/health presentation and event/custom-note execution.
5. Convert original characters, stages, note skins and fonts.
6. Build Freeplay, Story Mode, pause, results, options and save data.
7. Port events, alternate variations, custom note kinds and supported mod behavior.

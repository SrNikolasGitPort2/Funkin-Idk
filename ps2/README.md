# Friday Night Funkin' — PlayStation 2 port

This is a separate native PS2 runtime. The original HaxeFlixel/Lime project and its existing build targets remain unchanged.

## Target platforms

- Physical PlayStation 2, launched as a homebrew ELF.
- PCSX2, using the same ELF build.

## Implemented

- PS2SDK ELF build target.
- GS/gsKit renderer with four-lane and falling-note scenes.
- DualShock 2 input through PS2SDK `libpad`.
- fileXio and USB mass-storage driver initialization for `mass:` paths.
- SPU2 audio initialization through `audsrv`, with 4 KiB PCM streaming on a dedicated EE worker thread.
- Audio-derived gameplay clock.
- Four-lane hit judgement, scoring, combo, misses, health and sustain holds.
- Player and opponent strumlines, including opponent autoplay and falling-note rendering.
- Main menu, catalog-based Freeplay, week-based Story Mode playlist, pause/resume and results flow.
- Converted player, opponent and Girlfriend atlases with directional/alternate animations and GF Sing notes.
- Common chart events: FocusCamera, ZoomCamera, PlayAnimation and Hey!.
- Modern FNF chart converter and bounded C binary chart loader.
- FFmpeg audio converter and RGBA5551 texture converter/GS texture loader.
- Host-side tests and GitHub Actions builds.

## Current status and limitations

**This is an early playable gameplay prototype, not a complete FNF port.** It can load a converted chart and PCM file when valid filesystem paths are supplied, render two four-lane strumlines, and judge player inputs against the audio clock.

It can load optional converted player, opponent and Girlfriend character atlases, play directional and alternate animation timelines, and draw static stage props from a converted stage package. Animated stage props, more advanced camera effects/events, remaining custom note-kind behaviors and advanced options remain incomplete. Player, opponent and Girlfriend characters with `danceLeft`/`danceRight` animations now perform a basic two-beat idle dance synchronized to the chart BPM. The Options screen currently exposes a persistent master volume setting (0–100); the results screen saves best scores per song and difficulty to `scores.txt`. Start pauses/resumes streamed audio at its current audio-clock position, and Circle exits a paused song. Results report score, misses, combo, accuracy and health. The main menu, catalog-driven Freeplay and basic week-based Story Mode playlist are implemented. The runtime executes FocusCamera, ZoomCamera, PlayAnimation and Hey! events; unknown event types are retained and flagged. The USB/fileXio modules and audio backend are implemented but still need validation on PCSX2 and a physical console.

The chart converter currently accepts `timeFormat: "ms"`. It preserves note time, strumline data, sustain length, BPM changes and note-kind names. The runtime executes the supported common event subset; unknown event types are preserved and flagged. Custom note-kind parameters are not yet converted.

## Build

Install a PS2DEV toolchain with PS2SDK and gsKit, then:

```sh
make -C ps2
```

The ELF is written to `ps2/build/funkin-ps2.elf`.

Run the portable tests:

```sh
make -C ps2 -f Makefile.host test
python3 -m pip install Pillow
python3 -m unittest discover -s ps2/tests -p "test_*.py"
```

## Quick test package (no original assets required)

Every successful GitHub Actions build also publishes a **funkin-ps2-test-assets** artifact. It contains a ready-to-copy `FNF/` folder with a small chart and an original synthesized test tone (not copyrighted FNF music).

1. Download both artifacts from the latest successful [PS2 Port Build](https://github.com/SrNikolasGitPort2/Funkin-Idk/actions/workflows/ps2-build.yml).
2. Extract `funkin-ps2-elf` and `funkin-ps2-test-assets`.
3. Copy the extracted `FNF` folder to the root of a FAT32 USB drive.
4. Launch `funkin-ps2.elf` in PCSX2 with the USB folder exposed as `mass:/FNF`, or on a physical PS2 with the USB device mounted by the homebrew launcher.
5. Select **Freeplay → PS2 Test Tone → Normal**.

The test chart includes player notes and opponent autoplay. The generated tone checks the PCM streaming path. This package is only a smoke-test fixture: it does not include original FNF art, music or the full song library. The same folder layout can later be populated with converted assets.

To generate the package locally (Python standard library only):

```sh
python3 ps2/tools/create_test_package.py --output ps2/build/test-assets
```

## Bootable ISO and the single V1 release

The CI pipeline now assembles a PlayStation 2 disc image named `Funkin-PS2-V1.iso` from the tested ELF and a converted selection of original base-game content. The ISO root contains `SYSTEM.CNF`, the game ELF named `SLUS_999.99` (an ID-style name that Open PS2 Loader expects), `FNF/` and a short readme. The boot entry is `cdrom0:\SLUS_999.99;1`. The content job checks out the exact upstream assets submodule revision pinned by this repository and converts Tutorial, Bopeebo, Fresh and Dadbattle, plus Boyfriend, Daddy Dearest, Girlfriend and Main Stage.

Every branch build publishes the ISO as the `funkin-ps2-iso` Actions artifact for inspection and emulator testing. The public GitHub Release is intentionally reserved for one exact tag: **`V1`**. Pushing that tag triggers the release job, which attaches `Funkin-PS2-V1.iso` to the single release named **Friday Night Funkin' PS2 Port - V1**. Do not create version tags such as v1.0, V1.1 or V2.

**Current package limitation:** the ISO contains only a selected set of four songs, three characters and one stage; it is not the complete FNF library. The build proves that the content converters and ISO packager run in CI, not that the game has booted in PCSX2 or on a physical PS2. Do not publish the `V1` tag until the remaining game systems/content and actual PCSX2/console tests are ready.

### Running the ISO from OPL (USB)

1. Format the USB drive as FAT32 and copy the ISO into the `DVD` folder (the ISO is small, so `CD` also works), renamed to `SLUS_999.99.Funkin-PS2-V1.iso`. The file name must start with the same ID as the boot file in `SYSTEM.CNF`.
2. The ISO file must be contiguous on the drive (not fragmented). Copy it alone onto a freshly formatted drive, or defragment it. A fragmented ISO makes OPL hang on a black screen.
3. Launch it from OPL's game list. When started from `cdrom0:` the ELF does not load its own USB drivers (OPL is already reading the ISO through USB) and reads assets from `cdrom0:/FNF`.

Boot diagnostics: the boot screen shows five boxes at the top (video, filesystem, controller, audio, menu/assets). Green means the step finished, red means it failed, dark means it was not reached. If the game freezes, the first dark box is where it stopped.

## Convert a chart

```sh
python3 ps2/tools/convert_chart.py \
  path/to/song-metadata.json \
  path/to/song-chart.json \
  normal \
  --output ps2/assets/song.fnfchart
```

The C runtime loader reads the generated chart into bounded memory. The current gameplay pass handles the player and opponent strumlines, sustain duration, and note timing. The converter serializes common camera/character events (FocusCamera, ZoomCamera, PlayAnimation and Hey!) for the runtime. Unknown events are retained and flagged; custom note-kind parameters and behaviors are not implemented.

## Convert a complete song package

The song converter finds the metadata, chart and audio in the upstream assets submodule, converts every listed difficulty, mixes the instrumental with all available vocal tracks, and writes a song metadata file:

```sh
python3 ps2/tools/convert_song.py tutorial --assets assets --output ps2/assets
```

It writes `ps2/assets/songs/tutorial/{difficulty}.fnfchart` files and a mixed `song.pcm`. Use the selected difficulty chart and PCM path as the ELF's two launch arguments. Add `--no-vocals` for an instrumental-only mix or `--difficulty hard` to convert only one difficulty.

After converting the songs you want to play, build the Freeplay catalog and Story Mode week catalog:

```sh
python3 ps2/tools/build_song_catalog.py --songs ps2/assets/songs
python3 ps2/tools/convert_weeks.py --assets assets --output ps2/assets
```

Copy the generated `ps2/assets/` contents to the root of a USB device under the folder `FNF/`. The runtime expects:

- `mass:/FNF/songs/catalog.txt` and `mass:/FNF/songs/<song-id>/...`
- `mass:/FNF/weeks/catalog.txt`
- Optional `mass:/FNF/characters/bf/`, `mass:/FNF/characters/dad/` and `mass:/FNF/stages/mainStage/`

With no launch arguments, the ELF opens the main menu. It searches asset roots in this order: `mass:/FNF` (USB on real PS2), `cdrom0:/FNF` (disc image), then `host:FNF` (PCSX2 host filesystem when configured). Freeplay lets you choose a converted song and difficulty; Story Mode plays the converted songs listed in the selected week. Weeks whose songs have not been converted are skipped. PCSX2 can use the same ELF, but the selected asset device must be exposed by the emulator.

## Convert audio

Install FFmpeg on the host computer:

```sh
python3 ps2/tools/convert_audio.py path/to/Inst.ogg ps2/assets/Inst.pcm
```

The output is raw 48 kHz, signed 16-bit, stereo PCM. It is streamed in 4 KiB chunks; the complete song is not loaded into EE RAM.

## Convert textures

Install Pillow:

```sh
python3 -m pip install Pillow
python3 ps2/tools/convert_texture.py path/to/sprite.png --output ps2/assets/sprite.fnftex
```

The converter scales the image to the selected maximum size, pads it to power-of-two dimensions and writes 16-bit RGBA5551 pixels. The C loader uploads it into GS VRAM. Converted character atlases and stage prop atlases can be loaded by the runtime. The gameplay UI and several remaining visual effects still use lightweight primitive rendering; full original HUD, menus and animated stage sprites are not yet integrated.

## Launch arguments

The current ELF expects:

- `argv[1]`: converted chart path.
- `argv[2]`: converted raw PCM path.
- `argv[3]` (optional): player character package directory.
- `argv[4]` (optional): opponent character package directory.
- `argv[5]` (optional): converted stage package directory.

When launched without chart/audio arguments, the main menu reads the USB catalogs. In direct-launch mode, character and stage packages are loaded when the optional paths are supplied. The filesystem layer initializes fileXio and USB mass-storage support; the exact path syntax depends on the launcher and mounted device (for example, a `mass:` path on a USB setup).

## Convert original FNF assets

After initializing the repository's `assets` submodule, batch-convert selected artwork:

```sh
python3 ps2/tools/convert_assets.py --input assets --output ps2/assets
```

To pack one character's sprite frames into PS2-sized atlases and export its animation manifest:

```sh
python3 ps2/tools/convert_character.py bf --input assets --output ps2/assets
```

The converter downscales every character uniformly so its atlases fit a GS VRAM budget (`--vram-budget-kb`, default 512 KiB, i.e. one 512x512 RGBA5551 atlas); the scale is stored in the `.fnfchar` header and the runtime draws the frames proportionally larger. With the base-game assets this gives Boyfriend 0.27x, Daddy Dearest 0.45x and Girlfriend 0.30x.

The character converter reads the upstream character definition, TexturePacker sprite map and animation timeline. It repacks individual frames into 512x512 textures and writes both `character.json` and the compact runtime `character.fnfchar` manifest. Pass the output character directory as `argv[3]` for the player and `argv[4]` for the opponent to load their sprite atlases and animation timelines.

To export a stage definition and its static prop images:

```sh
python3 ps2/tools/convert_stage.py mainStage --input assets --output ps2/assets
```

The stage converter packs static prop images into shared GS atlases and writes both `stage.json` and `stage.fnfstage`. The runtime loads the compact manifest, draws static props, and uses stage character positions for a basic camera transform. Animated stage props and scripted camera behavior are not implemented yet.

## Performance direction

- Keep song loading bounded; never load the full song library into RAM.
- Stream music and preload only the active song's chart and assets.
- Use small atlases and a bounded texture cache.
- Minimize per-frame allocation and GS state changes.
- Synchronize note judgement to the audio clock, not the render loop.
- Scale optional effects to protect note readability and frame pacing.
- Validate frame time, memory use, input latency and audio underruns on PCSX2 and real hardware.

A 60 FPS target is a performance objective, not a verified result.

## Next milestones

1. Validate the latest ELF build, boot, USB filesystem and audio on PCSX2 and physical PS2.
2. Integrate original FNF sprite atlases, characters, stages, animations and fonts.
3. Implement song events, custom note kinds, camera behavior and remaining chart features.
4. Build main menu, Freeplay, Story Mode, pause, results, options and save data.
5. Optimize memory, GS VRAM, frame pacing and audio/video synchronization.

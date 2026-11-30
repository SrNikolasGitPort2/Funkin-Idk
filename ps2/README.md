# Friday Night Funkin' — PlayStation 2 port

This directory is the beginning of a **separate native PS2 runtime**. It does not change the existing HaxeFlixel/Lime targets.

## Target platforms

- PlayStation 2 hardware, launched as a homebrew ELF (for example through Free McBoot/OPL workflows).
- PCSX2, using the same ELF build.

## Technical direction

The current desktop/mobile game cannot be compiled directly for the PS2. The port needs a native runtime built with PS2SDK and a staged reimplementation of the game systems.

Planned modules:

- `platform/`: EE startup, frame pacing, controller input and filesystem abstraction.
- `video/`: GS rendering, texture upload, sprite batching and 4:3 output.
- `audio/`: SPU2 playback and streamed music.
- `gameplay/`: chart parsing, note timing, hit windows, scoring and song state.
- `assets/`: converted, size-budgeted game assets and metadata.

## Performance constraints

Design for the PS2's constrained memory and bandwidth:

- Keep runtime memory budgets explicit; avoid loading every song and texture at once.
- Stream long music tracks instead of keeping full tracks in main RAM.
- Use pre-converted textures, atlases and a small number of draw-state changes.
- Avoid expensive per-frame allocations.
- Keep gameplay timing independent from rendering frame rate.
- Provide a stable 4:3 output mode first; widescreen can be a later option.

A 60 FPS target is a goal to measure, not a guarantee. Audio/video synchronization and note judgement must be validated on both real hardware and PCSX2.

## Current status

**Foundation only.** This folder currently documents the port architecture. There is not yet a playable PS2 executable, renderer, audio backend, chart loader, or converted asset pipeline.

## Build prerequisites (planned)

- PS2SDK toolchain and EE compiler.
- PS2SDK libraries for graphics, controller input, filesystem and SPU2 audio.
- A host-side asset conversion toolchain.
- PCSX2 for rapid iteration, followed by tests on a physical console.

Build scripts will be added only after the selected PS2SDK library APIs and toolchain versions are pinned and verified.

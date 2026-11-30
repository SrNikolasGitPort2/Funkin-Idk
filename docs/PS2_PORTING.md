# Friday Night Funkin' PS2 port — engineering plan

## Goal

Create a native PlayStation 2 homebrew port that runs from one ELF on both real PS2 hardware and PCSX2. The target is a complete, performance-adapted FNF experience, not a PC build wrapped for emulation.

## Source repository assessment

The repository is a fork of the modern HaxeFlixel-based Friday Night Funkin' project. Its project configuration identifies version 0.8.7 and uses Haxe/Lime/OpenFL. The `art` and `assets` directories are Git submodules.

That codebase is useful as the gameplay and content reference, but its existing target stack is not a PS2 toolchain. The PS2 version therefore requires a separate native runtime and a deliberate port of systems and content. The existing PC/mobile build workflow must remain unaffected.

## Target architecture

| Layer | PS2 implementation |
| --- | --- |
| Entry point | PS2SDK EE executable, ELF |
| Video | Native GS rendering, 4:3 baseline, fixed-resolution framebuffer |
| Input | DualShock 2 digital controls; analog support optional |
| Audio | SPU2 playback with streamed music and separately scheduled sound effects |
| Timing | Monotonic game clock; judgement clock synchronized to audio |
| Content | Host-side conversion of charts, atlases, fonts and audio |
| Storage | Disc/USB/HDD-compatible filesystem abstraction where supported |
| Save data | Small versioned save file; Memory Card support can be added after core gameplay |

## Performance policy

The port must be designed around the PS2 hardware rather than desktop assumptions:

1. Never load the full content library into RAM.
2. Stream music and preload only the current song's required data.
3. Use texture atlases and a bounded texture cache.
4. Minimize texture uploads, state changes and per-frame allocations.
5. Keep note judgement and audio scheduling independent from render cadence.
6. Make effects scalable: preserve readability and timing before expensive visual effects.
7. Measure memory, frame time, audio underruns and input latency on PCSX2 and real hardware.

The initial video mode should be 640x448 interlaced-compatible 4:3 output only after validating the selected GS mode and framebuffer implementation. A 60 FPS gameplay target is a performance objective, not a claim of achieved performance.

## Port milestones

### P0 — Repository and toolchain foundation
- Keep this work isolated in a dedicated branch.
- Pin a reproducible PS2SDK environment.
- Verify a minimal ELF can be built and booted in PCSX2 and on hardware.

### P1 — Native platform layer
- EE startup and shutdown.
- Frame pacing and timer.
- DualShock 2 input.
- Basic filesystem access.
- Basic GS clear/sprite test.

### P2 — Media pipeline
- Texture and atlas conversion.
- Font conversion.
- Music and sound-effect conversion/streaming.
- Asset manifests with memory budgets.

### P3 — Rhythm-game core
- Chart parser.
- Note scheduling and rendering.
- Hit windows, input judgement, misses and scoring.
- Audio-clock synchronization and pause/resume.

### P4 — Complete game flow
- Main menu and navigation.
- Story Mode and Freeplay.
- Character/stage presentation.
- Results, options and save data.

### P5 — Content and optimization
- Port songs and content in legally distributable form.
- Reduce/replace effects that exceed the hardware budget.
- Test long songs, dense charts, transitions and failure/retry paths.
- Validate on PCSX2 and multiple physical PS2 configurations.

## Acceptance criteria

A milestone is not complete merely because it compiles. The same ELF must boot on PCSX2 and real hardware; input, audio and rendering must work; gameplay timing must remain stable through dense charts; and memory use must remain within measured budgets.

## Licensing and assets

This repository contains upstream project code and references to asset submodules. Before packaging or redistributing a PS2 release, review the upstream license and the separate terms for all art, music, fonts and other assets. Do not assume that a public repository automatically grants redistribution rights.

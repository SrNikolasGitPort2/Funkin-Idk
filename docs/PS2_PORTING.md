# Friday Night Funkin' PS2 port — engineering plan

## Goal

Create a native PlayStation 2 homebrew port that runs from one ELF on both real PS2 hardware and PCSX2. The target is a complete, performance-adapted FNF experience, not a PC build wrapped for emulation.

## Source assessment

The repository is a fork of the modern HaxeFlixel-based Friday Night Funkin' project. Its project configuration identifies version 0.8.7 and uses Haxe/Lime/OpenFL. The `art` and `assets` directories are Git submodules.

The original project is the gameplay/content reference. The PS2 port uses a separate C runtime and a conversion pipeline; it does not try to compile HaxeFlixel for the PS2.

## Implemented in the current branch

- PS2SDK ELF Makefile and bootstrap entry point.
- gsKit initialization and a simple four-lane GS test scene.
- DualShock 2 polling through `libpad`.
- Four-lane note judgement/scoring core using microsecond timestamps and sustain holds.
- Initial gameplay loop connected to chart loading, audio clock, DualShock lane presses, sustain judgement, opponent autoplay and GS rendering for both strumlines.
- Host chart converter for modern FNF chart JSON, including BPM changes, note data, sustains and note-kind labels.
- Host tests and GitHub Actions jobs for the portable core and PS2 ELF build.

The current ELF is a diagnostic bring-up scene, **not a playable FNF build**. The native renderer has no FNF art/font assets yet; audio, chart runtime loading, menus and full gameplay integration remain future work.

## Target architecture

| Layer | PS2 implementation |
| --- | --- |
| Entry point | PS2SDK EE executable, ELF |
| Video | GS/gsKit, 4:3 baseline, low-memory framebuffer |
| Input | DualShock 2 through libpad |
| Audio | SPU2 backend; streamed music and separately scheduled sound effects |
| Timing | Audio-clock gameplay time; rendering cadence independent |
| Content | Host conversion of charts, atlases, fonts and audio |
| Storage | Filesystem abstraction for supported PS2 launch/storage methods |
| Save data | Versioned save format; Memory Card support after core gameplay |

## Chart conversion format

The host tool writes a compact little-endian `.fnfchart` file:

- Header: magic `FNFPS2C\0`, version, header size, note/tempo/kind counts and feature flags.
- Tempo records: microsecond timestamp, BPM, time-signature numerator and denominator.
- Note records: microsecond timestamp, original strumline data, sustain duration, note-kind index and flags.
- A UTF-8 string table stores note-kind names.

The converter currently requires `timeFormat: "ms"`. It preserves event presence in a flag, but event execution is not implemented. The runtime still needs its binary chart loader.

## Performance policy

1. Never load the full content library into RAM.
2. Stream music and preload only the current song's required data.
3. Use texture atlases and a bounded texture cache.
4. Minimize texture uploads, state changes and per-frame allocations.
5. Keep note judgement and audio scheduling independent from render cadence.
6. Make effects scalable: preserve readability and timing before expensive visual effects.
7. Measure memory, frame time, audio underruns and input latency on PCSX2 and real hardware.

A 60 FPS target is a performance objective, not a claim of achieved performance.

## Milestones

### P0 — Foundation
- [x] Dedicated PS2 branch and architecture docs.
- [x] PS2SDK ELF Makefile.
- [x] Basic GS initialization and four-lane test scene.
- [x] DualShock 2 input adapter.
- [x] Portable four-lane judgement core and host tests.
- [x] Modern FNF chart conversion tool and tests.
- [ ] Verified ELF build in CI.
- [ ] Boot validation in PCSX2.
- [ ] Boot validation on physical PS2.

### P1 — Platform and media
- [ ] Stable timer/audio clock.
- [x] SPU2 audsrv initialization and PCM streaming worker.
- [ ] Verify SPU2 audio output and music streaming on PCSX2 and hardware.
- [x] fileXio/USB mass-storage module initialization.
- [ ] Validate filesystem and asset loading on real devices.
- [ ] Texture/font/audio conversion tools.

### P2 — Gameplay
- [x] Binary chart loader.
- [x] Basic falling notes, four-lane hit windows and misses.
- [x] Sustain hold judgement and opponent strumline autoplay/rendering.
- [ ] Full scoring/health presentation.
- [ ] Score, combo, health and pause/resume.
- [ ] Audio/video synchronization and latency calibration.

### P3 — Complete game flow
- [ ] Main menu and navigation.
- [ ] Story Mode and Freeplay.
- [x] Optional character atlas loading and basic animation playback.
- [x] Static stage prop atlas loading and basic stage camera transform.
- [x] Common FocusCamera/ZoomCamera events and character PlayAnimation/Hey! events.
- [x] Hurt Note judgement, red rendering, damage and dodge reward.
- [x] Player/opponent/GF directional sing animations, Alt Animation variants, No Animation and GF Sing notes.
- [ ] Animated stage props, other event types and remaining note kinds.
- [ ] Results, options and save data.

### P4 — Compatibility and optimization
- [ ] Song events and supported note kinds.
- [ ] Alternate variations and difficulty handling.
- [ ] Memory, frame pacing and audio stress tests.
- [ ] PCSX2 and physical-console validation.

## Acceptance criteria

A milestone is not complete merely because it compiles. The same ELF must boot on PCSX2 and real hardware; input, audio and rendering must work; gameplay timing must remain stable through dense charts; and memory use must remain within measured budgets.

## Licensing and assets

Review the upstream license and separate terms for art, music, fonts and other assets before packaging or redistributing a PS2 release. A public repository does not automatically grant redistribution rights for every asset.

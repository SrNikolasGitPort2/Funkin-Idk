# PS2 port smoke-test checklist

Use the ELF and matching `FNF-test-assets.zip` from the same successful GitHub Actions run.

## Before launching

- [ ] Extract `funkin-ps2-elf` and `funkin-ps2-test-assets`.
- [ ] Keep the ELF and extracted `FNF/` folder together in an accessible location.
- [ ] On a USB test device, copy `FNF/` to the device root.
- [ ] On PCSX2, configure a USB mass-storage device or a host filesystem mapping that exposes the package as one of the runtime roots documented in README.

## PCSX2 first boot

- [ ] Mount `Funkin-PS2-V1.iso` as a DVD image and boot it directly (this checks `SYSTEM.CNF` and `FUNKIN.ELF`).
- [ ] Separately test the ELF with USB/host assets to isolate optical-disc versus filesystem problems.

- [ ] Launch `funkin-ps2.elf`.
- [ ] Confirm the main menu appears without a black screen or freeze.
- [ ] Confirm Freeplay lists `PS2 Test Tone`.
- [ ] Start `PS2 Test Tone` on `Normal`.
- [ ] Confirm the test tone is audible and continues without stopping.
- [ ] Confirm notes scroll on both strumlines.
- [ ] Press the D-pad directions in time and confirm score/combo change.
- [ ] Press START to pause, then START again to resume.
- [ ] Let the chart finish and confirm the results screen appears.
- [ ] Return to Freeplay and confirm the menu remains responsive.
- [ ] Open Options, change volume, leave and re-enter to check persistence.

## Physical PS2

- [ ] Burn the ISO to suitable DVD media or use the user's optical-disc loading method and confirm the PS2 starts `FUNKIN.ELF` from `SYSTEM.CNF`.

Repeat the same checks on real hardware with the ELF launched by the user's homebrew method and the USB device mounted. Record the console model, video mode, launcher, USB format and any compatibility modules used.

## Report results

For each test, record **PASS**, **FAIL**, or **NOT TESTED**. If something fails, include the exact screen/state, what button was pressed, whether audio continued, and a photo/video or serial/log output if available.

A successful ELF compile is not proof of emulator or console compatibility. Do not mark the port release-ready until both PCSX2 and physical hardware checks have been completed.

# Roadmap

Each stage is "done" when it has a checkable result, not just code.

1. **Disc + ELF survey.** Extract `SYSTEM.CNF` and the boot ELF. Record entry point, sections, whether symbols survived, linked SCE library versions, IOP modules (`.IRX`) the game loads, and any overlays.
   *Done when:* `docs/elf-survey.md` exists.
2. **Static recompilation of EE code.** Run `ps2_analyzer`, hand-tune `config/doc.toml` (stubs, skips, function boundaries from Ghidra), run `ps2_recomp`.
   *Done when:* `generated/` compiles with no missing-function errors.
3. **Runtime core.** Memory map (32 MB RDRAM, scratchpad, I/O regs), BIOS syscalls, threads/semaphores, SIF RPC with high-level IOP emulation (CDVD, memory card, pad, sound).
   *Done when:* the game reaches its main loop without crashing.
4. **VU0 / VU1.** VU0 macro mode comes from the recompiler. VU1 microprograms need interpreting or recompiling separately.
5. **Graphics.** GIF/DMA path into a GS backend (Vulkan or D3D12), then native rendering of the 3D where practical.
   *Done when:* the title screen draws.
6. **Audio, FMV, input.** SPU2, IPU (MPEG-2 movies), controller mapping.
7. **Verification.** Trace-compare against PCSX2 for divergence hunting.
8. **Enhancements.** Resolution, frame rate, widescreen, controls. Last.

## Open decisions

- **Licence.** PS2Recomp is GPL-3. Linking its runtime makes this project GPL-3. Writing our own runtime from scratch would leave the choice open. Note that PCSX2 is also GPL-3, so any code adapted from it carries the same requirement.
- **Graphics API.** Vulkan vs D3D12.

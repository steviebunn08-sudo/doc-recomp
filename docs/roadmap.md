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

## Decisions

- **Licence: GPL-3.0** (2026-10-30). We build on PS2Recomp's existing runtime instead of writing our own, so the project takes its GPL-3 licence. Code adapted from PCSX2 (also GPL-3) is therefore fine to use.
- **Build:** the repo's `CMakeLists.txt` links PS2Recomp's IOP + runtime libraries with `generated/`, so the PS2Recomp submodule stays unmodified. DoC-specific runtime changes go in `runtime/`.

## Open decisions

- **Graphics API.** PS2Recomp's runtime currently draws through raylib/OpenGL. Keep that, or move to Vulkan / D3D12 later.

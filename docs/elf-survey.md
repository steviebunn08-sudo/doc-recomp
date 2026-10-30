# ELF survey: SLUS_214.19 (NTSC-U, VER 1.00)

Boot line from `SYSTEM.CNF`: `BOOT2 = cdrom0:\SLUS_214.19;1`, `VMODE = NTSC`.

## Header

- 32-bit MIPS ELF, flags `5900, eabi64, mips3`, **stripped** (no symbol table).
- Entry point `0x00100000`.
- Size 4,733,144 bytes.

## Sections that matter

| Section | Address | Size | Notes |
|---|---|---|---|
| `.text` | `0x00100000` | `0x35F914` | Main EE code. `0x100100`–`0x15C20C` is ~377 KB of zeros (a reserved buffer, not code) |
| `.vutext` | `0x0045F920` | `0xA8F0` | VU microcode, not R5900; needs its own handling |
| `.DVP.overlay.*` | — | 18 × ≤ 2 KB | VU1 microprogram overlays loaded at runtime (5 overlay groups) |
| `.data` / `.rodata` / `.bss` | `0x0046A280`… | | |
| `.kel_sound_section` | `0x0050D480` | `0x9684` | NOBITS sound work area |
| `.kel_us_overwrap_extended_program_section` | `0x00516B40` | `0x3110` | US-specific code patch area |
| `.kel_extended_program_section` | `0x00526D00` | `0x7E000` | Extra code, separate LOAD segment |
| `.kel_draw_section` | `0x005A4D00` | `0xCEF0` | Rendering code |
| `.kel_debugmenu` / `.kel_commandline` | `0x00780000` | 0 | Empty in retail |
| `.kel_title` | `0x00AA0000` | `0x7C50` | Title-screen code, own segment |
| `.kel_net` | `0x00BBFF00` | `0x33D00` | Online/network code, own segment |

The `.kel_*` segments live at fixed high addresses, so the runtime memory map must back them even though they are in the main ELF.

## Sony SDK libraries linked (version strings)

| Library | Version |
|---|---|
| libkernl | 2305 |
| libcdvd | 2300 |
| libdma | 2300 |
| libgraph | 2300 |
| libscf | 2300 |
| libmc | 2430 |
| libpad | 3000 |

Runtime 2.3-era SDK. The analyzer recognised 208 SDK functions (e.g. the `sceGs*` family) and bound them to runtime stubs.

## IOP side

- Two IOP replacement images on disc: `\D730AA92\IOPRP.IMG` and `\E419C51B\IOPRP.IMG`.
- Game sound driver: `data/sound/lib/iopsound.irx` (custom; will need high-level emulation of its RPC interface).
- Standard modules referenced: `padman`, `mcman`, `mcserv`.
- A `\POL\S%sSBOOT.ELF` path, which is probably PlayOnline/network boot related.

## FILELIST.BIN

285,865 bytes. 12-byte header, then a table of 8-byte entries (looks like ID + offset/LBA). Probably the index for the packed asset archives. Format not decoded yet.

## Recompilation results (PS2Recomp `e563698`)

| Pass | Functions | Unhandled-instruction errors |
|---|---|---|
| Analyzer only | ~11,000 | 35,397 |
| With `config/functions.csv` from `tools/find_functions.py` | 13,243 | **0** |

The analyzer-only errors came from a handful of functions running past their real end into data. The finder cuts functions where code turns into data and treats long zero runs as buffers.

Generated output: 13,250 C++ files (~213 MB), local only.

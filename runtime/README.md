# runtime/

Our C++ glue for the port. Most of what stands in for the PS2 is PS2Recomp's own runtime and IOP emulator, changed by
the patches in `../patches/ps2recomp/`; this folder holds what is better kept outside PS2Recomp:

| File | What it does |
|---|---|
| `iso9660.cpp`, `doc_iso.h` | Reads the game straight from the ISO (used by patch 0001) |
| `delay_thread.cpp` | `DelayThread` on the runtime clock (patch 0002) |
| `stall_watchdog.cpp`, `doc_diag.h` | Prints every EE thread's state when nothing has been runnable for 5 s |
| `profiler.cpp` | `PS2TK_PROFILE` sampling profiler |
| `kzvu_vu1.cpp` | VU1 and VU0 micro mode on PCSX2's microVU through kzvu (adapted from PS2Recomp-Fixer's `dod_kzvu.cpp`) |
| `kzipu_ipu.cpp` | PCSX2's IPU through kzipu, for movies |
| `overlay_swap.cpp`, `overlay_swap.h` | Swaps in the recompiled code overlays the game loads at 0xAA0000 (boss AI, the movie player) |
| `game_fixes.cpp` | Fixes to the game's own code (the boot logo) |
| `movie_audio_diag.cpp` | `PS2TK_MOVIE_AUDIO_LOG=1`: logs the movie player's sound hand-over to the IOP (stop 42) |
| `pcsx2gs/` | The bridge to PCSX2's hardware GS, copied from PS2Recomp-Fixer; see its README |

Licence: GPL-3.0, like PS2Recomp (decided 2026-10-30, `docs/roadmap.md`).

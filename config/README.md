# config/

DoC-specific recompiler configuration lives here once the ELF has been analyzed:

- `doc.toml` — PS2Recomp config: input ELF path, output dir, functions to stub or skip, instruction patches.
- Function boundaries / names exported from Ghidra, if the analyzer misses functions.
- `overlay_calls.txt` — addresses in the executable that only runtime-loaded overlays call, written by `tools/recomp_overlays.py` and read by `tools/find_functions.py`.

These files describe the game's code layout but contain no game code, so they are safe to commit.

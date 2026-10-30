# config/

DoC-specific recompiler configuration lives here once the ELF has been analyzed:

- `doc.toml` — PS2Recomp config: input ELF path, output dir, functions to stub or skip, instruction patches.
- Function boundaries / names exported from Ghidra, if the analyzer misses functions.

These files describe the game's code layout but contain no game code, so they are safe to commit.

# config/

One folder per disc release, named after its serial: `SLUS-21419` (US, the one the port supports) and `SLES-54185`
(Europe, in progress: `docs/plans/other-regions.md`). In each:

- `doc.toml`: PS2Recomp config: input ELF path, output dir, functions to stub or skip, instruction patches.
- `functions.csv`: the function map, written by `tools/find_functions.py`.
- `overlay_calls.txt`: addresses in the executable that only runtime-loaded overlays call, written by
  `tools/recomp_overlays.py` and read by `tools/find_functions.py`.
- `region.toml`: the boot program's name, and which code images in `KEL.DAT` belong to it and where they load.

Another release's `doc.toml` is written by `tools/match_functions.py` from the US one.

These files describe the game's code layout but contain no game code, so they are safe to commit.

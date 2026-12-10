# Start here (Claude Code on the PC)

Plans prepared away from the PC, so a session can start on code instead of research. **Read only the plan for the
stop you are on.** `README.md` (~74 KB) and `docs/roadmap.md` (~51 KB) are long: search them (`grep -n`) for the
section you need instead of reading them whole.

## Order (from the roadmap's "Next" list, 2026-11-25)

| Stop | Plan | First thing to do |
|---|---|---|
| ~~Texture dumping~~ (done, stop 65) | [texture-dumping.md](texture-dumping.md) | Left: frame rate while saving in a level, the Insert switch in game |
| ~~Rogue Galaxy comparison~~ (done, stop 66) | [rogue-galaxy-comparison.md](rogue-galaxy-comparison.md) | Left: the playtester's look at the new options; the deferred items are listed in the plan |
| ~~Field of view with widescreen~~ (done, stop 67) | - | Left: the scope seen by eye; see the roadmap's stop 67 entry |
| ~~Bug reports~~ (done, stop 72) | [bug-reports.md](bug-reports.md) | Left: the browser over a fullscreen game, a long description cut to fit, controller-only |
| Installer + launcher (spike done, stop 74; ~~step 1~~ payload script, stop 75; ~~step 2~~ launcher, stop 76) | [installer-and-launcher.md](installer-and-launcher.md) | Step 3: `iscc installer\doc-recomp.iss`, run `DoC Recomp.exe --check` on a page, install and upgrade tests |
| Recommended settings (asked 2026-12-10) | - | A "Recommended for this PC" button in the settings window from the launcher's hardware check; needs the cost of each setting measured |
| **Weight trim (last, before pre-alpha)** | Below | Only once everything above is done and the game plays through |

## Last step before the pre-alpha release: weight trim

Armored Wheels' rule (2026-11-11, again 2026-11-25): the final pass before releasing to pre-alpha, after every
feature stop. Nothing new goes in; things only come out.

- **Dead code:** take out what no longer works or is no longer used: switches that do nothing in this port (the
  README's "Does nothing in this port" `DOD_*` rows, e.g. `DOD_IPU_REPORT`), the old software GS path if PCSX2's GS
  fully replaced it (`PS2TK_GS=soft`, kept only for comparisons), one-off diagnostics added for a single stop
  (`*_diag` files, dump switches no longer needed), and patches superseded by later ones.
- **File size:** a smaller exe and download: release build settings (optimisation, link-time code generation,
  stripped symbols with a separate `.pdb` kept for crash reports), only the DLLs the game loads, no test or debug
  files in the release folder. Measure the exe, the DLLs and the generated code before and after.
- **Keep:** anything a player or the playtester still uses, and the debug switches useful for bug reports (logs,
  the stats banner). When unsure, ask before removing.
- **Check after:** a full clean build from the installer, then the title, chapter 1 and a chapter 2 save, so the
  trim broke nothing.
- Then update the README (remove the rows for what was taken out) and the roadmap's "Quality control" entry.
- **Before the repo goes public** (stop 72): delete the pictures zips attached to issues (game art; fine only while
  the repo is private) and name a private channel for them in the Report tab's note ([bug-reports.md](bug-reports.md), step 5).

## Where things are

| What | Where |
|---|---|
| Widescreen / the FOV values | `runtime/widescreen.cpp` |
| Depth of field and glow (the game's) | `patches/pcsx2gs/0006-skip-dirge-post-effects.patch`, `0013-dirge-dof-strength.patch`, `ps2tkDofSet` in `runtime/pcsx2gs/dod_pcsx2_gs.cpp` |
| Settings window, `settings.ini` | `runtime/launcher.cpp` |
| Insert menu | `runtime/pcsx2gs/ingame_menu.cpp` |
| Live graphics options (AA, sharpening) | `patches/pcsx2gs/0012-live-image-options.patch`, `runtime/pcsx2gs/pcsx2gs_glue.cpp` |
| HD movies | `runtime/pcsx2gs/hd_movies.cpp`, `patches/pcsx2gs/0003` |
| Icon and installer art | `assets/branding/` (its README) |
| Setup today | `scripts/setup_windows.ps1` |
| Every stop's history | ps2-recomp-toolkit's `games/SLUS-21419.md` |

## Reference project

Rogue Galaxy Recompiled (`github.com/victor-takai/rogue-galaxy-recomp`, GPL-3 like us, also on PS2Recomp): its
`src/camera_view.cpp` (FOV), `tools/install/install.ps1` (portable toolchain), `tools/texture_pack/` (upscaling).
Clone it shallow into a scratch folder outside the repo if needed; reuse code with credit.

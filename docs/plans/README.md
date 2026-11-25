# Start here (Claude Code on the PC)

Plans prepared away from the PC, so a session can start on code instead of research. **Read only the plan for the
stop you are on.** `README.md` (~74 KB) and `docs/roadmap.md` (~51 KB) are long: search them (`grep -n`) for the
section you need instead of reading them whole.

## Order (from the roadmap's "Next" list, 2026-11-25)

| Stop | Plan | First thing to do |
|---|---|---|
| FOV + depth of field | [fov-and-depth-of-field.md](fov-and-depth-of-field.md) | Log 0x4FB248 / 0x4FB250 while walking, aiming, in a cutscene; find their reads in `generated/` |
| Texture dumping | [texture-dumping.md](texture-dumping.md) | Turn on PCSX2's texture dump in `pcsx2gs.dll`'s config; check a dumped file replaces itself |
| Rogue Galaxy comparison | [rogue-galaxy-comparison.md](rogue-galaxy-comparison.md) | Vsync choice, fullscreen key, volume (items 1, 7, 2) |
| Installer + launcher | [installer-and-launcher.md](installer-and-launcher.md) | The llvm-mingw spike (option A) |

## Where things are

| What | Where |
|---|---|
| Widescreen / the FOV values | `runtime/widescreen.cpp` |
| Remove blur (game's DoF and glow) | `patches/pcsx2gs/0006-skip-dirge-post-effects.patch`, `ps2tkRemoveBlurSet` in `runtime/pcsx2gs/dod_pcsx2_gs.cpp` |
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

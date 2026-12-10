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
| ~~Installer + launcher~~ (spike stop 74; payload stop 75; launcher stop 76; installer stop 77) | [installer-and-launcher.md](installer-and-launcher.md) | Left: step 4 (update check, with the release page) |
| Recommended settings (asked 2026-12-10) | - | A "Recommended for this PC" button in the settings window from the launcher's hardware check; needs the cost of each setting measured |
| ~~Weight trim~~ (done, stop 78) | - | Left: nobody has played the trimmed build yet (sound, controls, a fight) |
| **Pre-alpha release page + update check (next)** | [installer-and-launcher.md](installer-and-launcher.md), step 4 | The list under "Before the release" below; must show in Quiver Launcher |

## Before the release (the next stop)

- Licence texts for the FFmpeg package's libraries (the to-do in `installer/THIRD_PARTY.txt`: FFmpeg's LGPL, libjxl,
  libwebp, Brotli, zlib).
- **Before the repo goes public** (stop 72): delete the pictures zips attached to issues (game art; fine only while
  the repo is private) and name a private channel for them in the Report tab's note ([bug-reports.md](bug-reports.md), step 5).
- The launcher's update check warns that an update rebuilds the game before it downloads (the installer already asks).
- The release page has to show in Quiver Launcher.
- The private set-up zip (`scripts/make_private_bundle.ps1`) holds the game: never attach it to anything.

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

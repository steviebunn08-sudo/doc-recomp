# doc-recomp

A work-in-progress static recompilation of **Dirge of Cerberus: Final Fantasy VII** (PS2, NTSC-U) aiming at a native PC build.

## The game

*Dirge of Cerberus: Final Fantasy VII* (Square Enix, 2006 in North America)
is a third-person shooter set three years after *Final Fantasy VII*,
starring Vincent Valentine. It shipped only on PlayStation 2 and has never had
a PC release. This project targets the North American disc, SLUS-21419
version 1.00.

## What we want it to become

A native Windows build of the game, played from **your own disc image**, with
the things a PC version should have: fullscreen and any resolution,
widescreen, 60 fps, anti-aliasing and optional modern effects (always with an
"original look" preset), keyboard and mouse through the game's own USB
support, controller prompts that match your device, a settings overlay in
game, and a portable launcher that finds your ISO, builds the game on first
run and can add it to Steam. The full plan is in
[docs/roadmap.md](docs/roadmap.md).

How: the game's main CPU (R5900 / Emotion Engine) code is translated ahead
of time into C++ by [PS2Recomp](https://github.com/ran-j/PS2Recomp), then
compiled together with a runtime that stands in for the rest of the console
(I/O processor, graphics, sound, discs, memory cards).

## Current state

*Updated at each milestone. Last update: 2026-11-06 (movies play: the opening movie shows with its sound, can be skipped and returns to the game).*

**Pre-alpha: not playable yet.**

| Area | State |
|---|---|
| Boot | Boots from the ISO through the disc, its I/O-processor modules (sound driver, USB keyboard/mouse, memory card) and into the game's main loop |
| Graphics | The full title sequence plays and **the main menu appears** (Game Start / Tutorial Menu). **Font text is drawn**: the Tutorial Menu's dialogs and mode selection work. **3D scenes render**: Training Mode shows a full 3D corridor with an enemy and detailed character close-ups (fixed by patch 0026; before it, most 3D geometry collapsed to points). **Game Start's prologue cutscene plays** with subtitles: Vincent on the rooftop, then the town at night (patches 0027, 0028, 0030). Display setup matches the hardware: no more wrapping, ghosting or jitter. Compared with footage of the real PS2, the menu is offset (right and down) and its background is missing |
| Speed | **A steady 60 fields/s through menus, the prologue cutscenes and the first gameplay** (2026-11-05: 59.8-60.2 from 25 s to 200 s, VBlanks ~1 ms from their real-time slots). Was ~18 in gameplay on 2026-11-04 morning. VU1 and VU0 run on PCSX2's microVU (kzvu), drawing on PCSX2's hardware GS, the IOP skips its idle scans (0041), EE timers / IOP get time in batches (0044), VIF1 UNPACK has a verified fast path (0046), and every EE wait is paced on one timeline so overruns are made up (0047). The game thread is ~95% busy in gameplay, so heavy fights may still dip: next is the recompiled code itself. PCSX2's shader cache now survives rebuilds (fewer first-time hitches at scene changes) |
| Audio | **Menu music, movies, cutscenes, dialogue and gameplay sound all sound right** (playtester, 2026-11-06, stop 35). **Sound is on by default** (`PS2TK_AUDIO=off` silences it). The SPU2 is emulated (upstream PR #308 by VariableDeclared, patch 0038) with PS2Recomp-Fixer's AutoDMA streaming, reverb and interpolation (She39, patch 0040). Music is ATRAC3, decoded by the game's own code on the EE, which needed correct MMI instructions (patch 0057). When the game runs below full speed the sound slows with it at the same pitch instead of breaking up (patch 0058). Later movies are not checked yet |
| Input | A controller drives the menus and **gameplay** (2026-11-05): Vincent runs with the left stick, the right stick turns the camera and aim, R1 fires and R2 reloads (checked with a scripted run on the rooftop). The broken controls were a recompiler bug: `sqrt.s` read register $f0 instead of its operand, so all 357 square roots in the game (vector lengths, normalisation) were wrong; fixed with PS2Recomp-Fixer's FPU/VU0/MMI fixes (patch 0048). LT/RT reach the game as L2/R2 (patch 0045) |
| Movies | **The opening movie plays with its sound** (2026-11-06, playtester confirmed): the game's own player runs as recompiled code on PCSX2's IPU (kzipu, from KillzoneRecomp). Start skips it, it returns to the logo and menu, and the menu's idle replay works. `PS2TK_MOVIES=off` skips it entirely. Movies later in the game are not checked yet. The SQUARE ENIX logo before it shows too (`runtime/game_fixes.cpp`) |
| Saves | **The first-run flow works** (2026-11-05): a new game on an empty card asks to create save data, shows the autosave notice and the Config window, then starts the game; later launches show the Load screen and skip Config. Save files have the same names and sizes as on PCSX2's card. **Autosaves work** (stop 31, fixed 2026-11-05): the first in-level autosave writes `scene000` and the level carries on. Loading works too: the playtester loaded the autosave and a temporary save made later |

| Graphics renderer | **Default:** drawn by PCSX2's own hardware GS (DX11, 4x resolution by default, `PS2TK_GS_SCALE=1..8`), from PS2Recomp-Fixer by She39. The title sequence and main menu show sharp and correct (the menu's background and position too, both wrong with our software GS). 38-54 fields/s at the menu since patch 0037 (our software GS no longer draws while PCSX2's presents; `PS2TK_GS_BUILTIN=1` brings it back for comparisons). With it, Game Start plays the prologue and **reaches gameplay** (Vincent on the rooftop, HUD, shooting, pause menu) |
| Current blocker | Playtesting the first level (controls, the first ladder and soldier colours work). The first level's final boss now fights and can be beaten (stop 33). Open: interlacing scanlines, and heavy fights run at about 45-57 fields/s. Speed: 60 through menus, prologue and first gameplay |

Milestones so far: main loop reached (boot stop 18), first image (stop 18),
playable speed on the first screen (stop 19), title screen (stop 20), full
title sequence without crashes (stop 21), main menu with working controller
input (stop 22), font text and the Tutorial Menu (stop 24), 3D scenes in Training Mode (stop 25), the Game Start prologue (stop 26), first gameplay with PCSX2's GS (stop 27), working gameplay controls (stop 28), ladder climbing: VIF0 collision data reaches VU0 (stop 29). Every
stop and its fix is recorded in
[ps2-recomp-toolkit's game note](https://github.com/steviebunn08-sudo/ps2-recomp-toolkit/blob/main/games/SLUS-21419.md).

## How this is made

This port is built **mostly by AI**: the code, patches, tools, analysis and
notes are written by Claude (Anthropic's Claude Code), directed by
**Armored Wheels**, who decides what gets built and **playtests it**. Commits made this way carry a
`Co-Authored-By: Claude` line. Treat the code accordingly: every change is
tested by running the game, but review it before reusing it elsewhere.

## This repo contains no game code or assets

You need your own copy of the game. The tools here read the executable from your disc image and generate C++ on your machine. That output goes in `generated/`, which is ignored by git and must never be committed or shared. The same applies to anything in `game/`.

## Layout

| Path | What it is |
|---|---|
| `external/PS2Recomp/` | Recompiler + analyzer (git submodule, pinned) |
| `config/` | DoC recompiler config (`doc.toml`) and function map (`functions.csv`) |
| `tools/` | Our helper tools, e.g. the function finder for the stripped ELF |
| `scripts/` | Extract the executable from your ISO, run the analyzer and recompiler |
| `runtime/` | Our runtime code: memory map, syscalls, IOP HLE, GS/VU, audio, input |
| `docs/` | Notes and roadmap |
| `game/` | Your extracted disc files (ignored by git) |
| `generated/` | Recompiler output (ignored by git) |

## Getting started (Windows)

Needs Git, CMake, Python 3 and Visual Studio (or Build Tools) with the
"Desktop development with C++" workload, all on PATH.

```powershell
git clone --recurse-submodules https://github.com/steviebunn08-sudo/doc-recomp.git
cd doc-recomp
powershell -ExecutionPolicy Bypass -File scripts\setup_windows.ps1 -Iso "C:\path\to\Dirge of Cerberus - Final Fantasy VII (USA).iso"
```

`setup_windows.ps1` patches PS2Recomp (see below), builds the recompiler,
copies the executable out of your ISO into `game/`, recompiles it into
`generated/`, recompiles the code overlays on the disc into `generated_overlays/`,
and builds `doc_recomp.exe`. It is safe to run again.

## Running

Point the program at your disc image. It reads the game straight from the ISO,
so nothing needs extracting except the boot executable, which it copies into a
`cache` folder on first run. Saves live next to it, in `out\game\Release\cache\mc0`.
Empty that folder to get the game's first-run flow again (create save data, then the
Config window): the game only shows it when the card has no save.

```powershell
out\game\Release\doc_recomp.exe "C:\path\to\Dirge of Cerberus - Final Fantasy VII (USA).iso"
```

A good place for your ISO is `game\` in this repo: it's git-ignored, so the
image can't be committed by accident. (A launcher that finds the ISO by itself
is on the roadmap.)

### Debug switches

Set these environment variables before running (all are off by default):

| Variable | What it does |
|---|---|
| `PS2TK_TRACE_CALLS=24fc40,444f40` | Log every call/jump to these guest addresses with caller, return address, `a0`–`a3` and `sp` |
| `PS2TK_TRACE_LIMIT=200` | Max lines per traced address (default 200) |
| `PS2TK_TRACE_IOP_IMPORTS=3000` | Log the first N IOP import calls with arguments and return address |
| `PS2TK_DUMP_IRX=C:\some\dir` | Save every IOP module the game loads from IOP RAM, and every block an IOP module pulls from EE memory |
| `PS2TK_WATCH_WORD=4faf50` | Log each change of one guest word, with the branches around it (finds who writes a value) |
| `PS2TK_GS_THREADS=8` | Worker threads for large sprite and triangle draws (0 = draw serially) |
| `PS2TK_GS_THREAD=0` | Draw on the game thread instead of the GS thread (for comparison) |
| `PS2TK_GS=soft` | Draw with the runtime's software GS instead of PCSX2's hardware GS (which is the default whenever `pcsx2gs.dll` sits next to the exe) |
| `PS2TK_GS_SCALE=4` | PCSX2 GS internal resolution, 1-8 (default 4) |
| `PS2TK_GS_VSYNC=1` | PCSX2 GS vsync: 0 off, 1 on (default), 2 mailbox |
| `PS2TK_GS_TEXTURES=<folder>` | PCSX2 GS: load an HD texture pack in PCSX2's layout (e.g. `...\SLUS-21419`) |
| `PS2TK_GS_BUILTIN=1` | Keep the software GS drawing alongside PCSX2's (slow; for comparisons) |
| `PS2TK_GS_SNAPSHOT=30,60` | Save PCSX2's picture as `gs_<s>.bmp` at those seconds after start |
| `PS2TK_AUDIO=off` | No sound through the speakers (for scripted tests); sound is on otherwise. The SPU2 still runs, so timing is unchanged |
| `PS2TK_AUDIO_DUMP=<file>` | Also write the SPU2's output as raw 48 kHz 16-bit stereo PCM (for tests) |
| `PS2TK_AUDIO_MUTE=1`, `PS2TK_AUDIO_SPK_DUMP=<file>`, `PS2TK_AUDIO_LOG=1` | Test the speaker path silently: volume 0, write what the speakers get as raw PCM, report gaps and stretching every 5 s. The dumps cost about 5 fields/s in a heavy scene |
| `PS2TK_VU1=builtin` / `PS2TK_VU0=builtin` | Use PS2Recomp's VU interpreter instead of PCSX2's microVU (slow; for comparisons) |
| `PS2TK_IOP_IDLE_FASTPATH=0` | Turn off the IOP idle fast path (for comparisons) |
| `PS2TK_EE_PACING=now` | Old EE pacing (alarms, DelayThread and timer waits from "now") instead of one timeline (for comparisons) |
| `PS2TK_VIF_FASTPATH=0` / `=verify` | VIF1 UNPACK without the fast path / with both paths compared on every UNPACK (tests) |
| `PS2TK_GS_STATS=1` | Every 5 s: presents/s, where the game thread waited (GS worker, EE pacing, EE idle, own GS sync), VBlank lateness, readbacks |
| `PS2TK_PAD_SCRIPT=200:down,203:cross,210:ly-:3` | Press pad buttons that many seconds after start (each held 0.15 s, or the third field's seconds); sticks: `lx-` `lx+` `ly-` `ly+` `rx-` `rx+` `ry-` `ry+` push one fully (`ly-` = left stick up) |
| `PS2TK_MC_LOG=1` | Print every memory card call (caller, path, result) to stderr |
| `PS2TK_COVERAGE=1` / `PS2TK_COVERAGE_AT=60,70` | Count guest call targets; F9 writes the counts to `coverage_<n>.txt`, F10 writes guest RAM to `ram_<n>.bin`, and `PS2TK_COVERAGE_AT` takes both at those seconds after the first guest call, so a minimised run needs no key presses |
| `PS2TK_PROFILE=200,30` | Sample the game thread from 200 s for 30 s into `profile.txt`; name the hot functions with `python -I tools/profile_report.py profile.txt doc_recomp.map`. `PS2TK_PROFILE_THREAD=PCSX2GS` samples the PCSX2 GS worker instead |

PS2Recomp's very verbose per-call logs are compiled out by default (they cost the
menu ~60% of its time). Configure with `-DDOC_VERBOSE_LOGS=ON` to get them back.

The stall watchdog is always on: if no EE thread is runnable for 5 s it prints
every thread's state to stderr. How to read all this is in
[ps2-recomp-toolkit's docs/debugging.md](https://github.com/steviebunn08-sudo/ps2-recomp-toolkit/blob/main/docs/debugging.md).

### Screenshots and dumps stay local

Screenshots, dumped modules and logs contain Square Enix's game data and art.
Keep them in `out\` (git-ignored) and never commit or share them.

## Changes to PS2Recomp

PS2Recomp is used unmodified except for the patches in `patches/ps2recomp/`,
which CMake applies to the submodule at configure time:

- `0001-read-disc-directly-from-iso.patch`: serve `cdrom0:` file opens and
  `sceCdSearchFile`/`sceCdRead` from the ISO (real sector numbers), and accept
  an `.iso` path on the command line. The ISO reader itself is `runtime/iso9660.cpp`.
- `0002-delaythread-runtime-sleep.patch`: sleep `DelayThread` callers on the
  scheduler's clock (the SDK's Timer 1 alarm never fires under PS2Recomp).
- `0004-load-module-buffer-from-iop-ram.patch`: `sceSifLoadModuleBuffer` reads
  the IRX from IOP RAM (where the game DMAs it), falling back to EE memory.
  Found independently upstream too: PRs #355 (lfsayrn), #407 (0xLeathery) and
  #359 (AlenDavid).
- `0005-fileio-without-iop-server.patch`: runtime handlers for the fileio
  calls PS2Recomp doesn't implement (`sceDevctl`, `_sceCallCode`, `sceMount`,
  `sceGetstat`, ...). They answer `-ENODEV`, as a console without that device
  (the game probes `hdd0:` and `pfs*:`) would, and log each call.
- `0006-guest-call-trace.patch`: set `PS2TK_TRACE_CALLS=24fc40,444f40,...` to log
  every call/jump to those guest addresses (caller, return, `a0`–`a3`);
  `PS2TK_TRACE_LIMIT` caps lines per address (default 200).
- `0007-setupthread-boot-args.patch`: `SetupThread` fills crt0's `_args` with
  `argc=1, argv[0]="cdrom0:\SLUS_214.19;1"`, as the PS2 kernel does. Without it
  the game treats the run as a devkit boot and loads from the host device.
- `0008-iop-module-loader-support.patch`: what the game's own IOP module loader
  (PlayOnline memory manager) needs: modload `StartModule`, `LoadModuleBuffer`,
  `AllocLoadMemory`, `FreeLoadMemory`, `LoadModuleBufferAddress`, and a real
  `sceSifGetOtherData`. Still carries debug logging of IOP module/file/RPC
  calls; `PS2TK_TRACE_IOP_IMPORTS=<n>` traces IOP imports and
  `PS2TK_DUMP_IRX=<dir>` saves loaded modules and transferred blocks.
- `0009-iop-shared-arena-and-clock.patch`: one IOP arena (`0x10000`–`0x1F0000`)
  for module images and `AllocSysMemory`, as on hardware, and `sceCdReadClock`
  from the PC's clock. The arena design is from upstream
  [PR #342](https://github.com/ran-j/PS2Recomp/pull/342) by abilliontokens.
- `0010-upstream-pr372-dmac-mfifo.patch`: upstream
  [PR #372](https://github.com/ran-j/PS2Recomp/pull/372) by **Lautreck**
  (written for Tekken 4), carried unchanged until it's merged: DMAC MFIFO
  (fromSPR ring drained by VIF1/GIF) and `D_ENABLER` readback.
- `0011-upstream-pr413-ee-stacks-kernel-area.patch`: upstream
  [PR #413](https://github.com/ran-j/PS2Recomp/pull/413) by **0xLeathery**,
  carried unchanged: interrupt/callback stacks move from the top of EE RAM
  (where they can overwrite the main thread's stack, upstream issue #258) to
  the kernel area. A precaution; it wasn't the cause of boot stop 18.
- `0012-call-trace-timestamps.patch`: `t=<ms>` on each call-trace line.
- `0013-gs-direct-texture-reads-parallel-sprites.patch`: the CPU GS reads
  textures straight from VRAM (as PCSX2 does) instead of through a one-page
  cache, and draws large sprites on worker threads (`PS2TK_GS_THREADS=<n>`,
  0 = serial). Boot stop 19: 4.8 s → 0.21 s per main-loop iteration.
- `0014-upstream-pr311-gs-load-image-packets.patch`: upstream
  [PR #311](https://github.com/ran-j/PS2Recomp/pull/311) by **yanm1103**,
  carried unchanged: `sceGsSetDefLoadImage` writes the real SDK packet, which
  DoC sends through its own DMA chain. Boot stop 20: the title screen draws.
- `0015-guest-word-watch.patch`: `PS2TK_WATCH_WORD=<hex address>` logs every
  change of one guest word with the branches around it; call-trace lines show
  `sp`.
- `0016-upstream-pr270-unwind-on-yield.patch`: upstream
  [PR #270](https://github.com/ran-j/PS2Recomp/pull/270) by **drakolordx7**,
  carried unchanged: the dispatcher no longer mistakes a paused recursive call
  for a return. Boot stop 21: the whole title sequence plays.
- `0017-sony-alarm-syscall-numbers.patch`: accepts Sony's numbers for the
  alarm syscalls (0xFD, -0xFE) besides ps2sdk's. Boot stop 22: the game
  reaches its main menu.
- `0018-upstream-pr336-libgraph-dispenv-dbuff.patch`: upstream
  [PR #336](https://github.com/ran-j/PS2Recomp/pull/336) (stacked on
  [PR #331](https://github.com/ran-j/PS2Recomp/pull/331)) by
  **abilliontokens**, carried unchanged: display and double-buffer setup laid
  out like Sony's libgraph. Boot stop 23: no more wrapped, ghosted picture.
- `0019-upstream-pr344-interlaced-presentation.patch`: upstream
  [PR #344](https://github.com/ran-j/PS2Recomp/pull/344) by
  **abilliontokens**, carried unchanged: interlaced field-mode frames shown
  whole, as PCSX2 does. Fixes the up/down jitter.
- `0020-gs-filter-rounding-parallel-triangles.patch`: bilinear filtering
  rounds without a C runtime call; large triangles are drawn on the worker
  threads like sprites. Menu 20 → 22 fps.
- `0021-gs-thread.patch`: the GS runs on its own thread, so drawing overlaps
  the game's work, as in PCSX2. It never falls more than about a frame
  behind (synced at each vblank). Menu 22 → 41 fps.
- `0022-scripted-pad-input.patch`: `PS2TK_PAD_SCRIPT="200:down,203:cross"`
  presses buttons at set times, so input-driven bugs can be reproduced
  without a player.
- `0023-upstream-pr377-drawsprite-uv.patch`: upstream
  [PR #377](https://github.com/ran-j/PS2Recomp/pull/377) by **Lautreck**,
  ported onto patch 0013: sprite edges and texture coordinates as on the GS.
- `0024-upstream-pr373-path2-split-packets.patch`: upstream
  [PR #373](https://github.com/ran-j/PS2Recomp/pull/373) by **Lautreck**,
  merged onto our tree: graphics packets split across two VIF commands are
  stitched back together, so image uploads are no longer dropped.
- `0025-load-image-host-staging.patch`: the image-upload helper
  (`sceGsExecLoadImage`) dropped large and 4-bit images, which is where the
  game's font comes from. Fixed, so text is drawn.
- `0026-upstream-pr363-vu0-mulmatrix-order.patch`: upstream
  [PR #363](https://github.com/ran-j/PS2Recomp/pull/363) by **danfreitas97**:
  a matrix helper multiplied in the wrong order, which collapsed most 3D
  geometry to single points. With it, 3D scenes render.
- `0027-upstream-pr320-vu0-vf0-hardwired.patch` and
  `0028-upstream-pr292-vu0-mac-flags-vf0.patch`: upstream
  [PR #320](https://github.com/ran-j/PS2Recomp/pull/320) by **abilliontokens**
  and [PR #292](https://github.com/ran-j/PS2Recomp/pull/292) by
  **VariableDeclared**: a vector register that must always hold (0,0,0,1)
  didn't, and comparison flags were never set. That broke the game's
  animation and lighting maths. With them the Game Start prologue plays.
  They change the recompiler, so run `scripts/recomp.ps1` again.
- `0029-upstream-pr306-vu1-commit-skip.patch`: upstream
  [PR #306](https://github.com/ran-j/PS2Recomp/pull/306) by
  **VariableDeclared**: the VU1 emulator skips bookkeeping on cycles where
  nothing is due. About 14% less VU1 time in the prologue.
- `0030-vif-unpack-cl-zero.patch`: ours. A rarely used data-upload setting
  (write cycle CL = 0) was handled wrongly, so the stream of 3D data went
  out of step and corrupted the geometry processor's memory. This was the
  "rainbow mess" and the frozen prologue.
- `0031`, `0032`, `0033`: fixes found by surveying other PS2 ports
  (`docs/other-recomps.md` in the toolkit): upstream
  [PR #316](https://github.com/ran-j/PS2Recomp/pull/316) by **abilliontokens**
  (float-to-integer conversion truncates), upstream
  [PR #293](https://github.com/ran-j/PS2Recomp/pull/293) by
  **VariableDeclared** (clip tests), and four fixes from
  [gta-vcs-recomp](https://github.com/gothamor/gta-vcs-recomp) by **gothamor**
  (64-bit branch compares, a VU0 call address, a colour format, a draw-list
  limit). They change the recompiler: run `scripts/recomp.ps1` again.
- `0034-vu1-install-hook.patch` (ours) plus `runtime/kzvu_vu1.cpp` and
  `external/kzvu`: VU1 now runs on **PCSX2's microVU** through kzvu (from
  KillzoneRecomp, as packaged and wired in
  [PS2Recomp-Fixer](https://github.com/w1284603830/PS2Recomp-Fixer) by
  **She39**). Run `scripts/fetch_pcsx2.ps1` once: it fetches PCSX2's source at
  a pinned commit and builds kzvu; without it the port keeps the old VU1
  interpreter. `PS2TK_VU1=builtin` switches back for comparison.
- `0055-movies-ipu-iop-modules.patch` (ours, carrying upstream PR #411 by
  0xLeathery) plus `runtime/kzipu_ipu.cpp` and `external/kzipu`: **movies**, on
  PCSX2's IPU through kzipu (KillzoneRecomp by drakolordx7). `scripts/fetch_pcsx2.ps1`
  builds it too; without `out/kzipu/Release/kzipu.lib` the port has no movies.
- `0056-swapdbuff-clear-game-fixes-hook.patch` (ours): `sceGsSwapDBuff` sends the
  clear packet it was skipping, and the runner calls the port's
  `ps2tkGameFixesInstall` (`runtime/game_fixes.cpp`, the boot logo).
- `0057-mmi-hilo-variable-shifts.patch` (ours, after PCSX2's `MMI.cpp`): the recompiler's MMI
  HI/LO and variable-shift instructions were wrong, which turned the game's ATRAC3 music into
  noise. Upstream PRs #322 (abilliontokens) and #397 (dean-k-pearce) describe the same defects.
- `0058-audio-time-stretch-default-on.patch` (ours): the speaker stream stretches at the same
  pitch when the game runs below full speed, and sound is on by default.

The numbering follows `ps2-recomp-toolkit`, whose 0003 is the stall watchdog;
here the watchdog lives in `runtime/` instead.

## Credits

Built on [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j and
contributors. Patch 0010 is Lautreck's upstream PR #372, patch 0011 is
0xLeathery's PR #413, patch 0014 is yanm1103's PR #311, patch 0016 is drakolordx7's PR #270, patches 0018 and 0019 are abilliontokens' PRs #336/#331 and #344, patches 0023 and 0024 are Lautreck's PRs #377 and #373, patch 0026 is danfreitas97's PR #363, patch 0027 is abilliontokens' PR #320, patches 0028, 0029 and 0032 are VariableDeclared's PRs #292, #306 and #293, patch 0031 is abilliontokens' PR #316, patch 0033 carries fixes from gothamor's gta-vcs-recomp, VU1 runs PCSX2's microVU through kzvu (KillzoneRecomp) as wired in She39's PS2Recomp-Fixer, and patch 0009 follows abilliontokens' PR #342; other upstream contributors found some of the same
bugs independently. The full list of projects, people and documentation this
port draws on, and how each is used, is in
[ps2-recomp-toolkit's CREDITS.md](https://github.com/steviebunn08-sudo/ps2-recomp-toolkit/blob/main/CREDITS.md).

## Roadmap

See [docs/roadmap.md](docs/roadmap.md).

## Licensing

GPL-3.0 (see [LICENSE](LICENSE)). The port builds on PS2Recomp's runtime, which is GPL-3.0, so this project uses the same licence. The licence covers this repo's tooling, config and runtime code only. It grants nothing over the game itself, its executable or its assets, and none of those may be added here.

# doc-recomp

A work-in-progress static recompilation of **Dirge of Cerberus: Final Fantasy VII** (PS2, NTSC-U) aiming at a native PC build.

The game's main CPU (R5900 / Emotion Engine) code is translated ahead of time into C++ by [PS2Recomp](https://github.com/ran-j/PS2Recomp), then compiled together with a runtime that stands in for the rest of the console.

**Status:** pre-alpha. Nothing is playable.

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
`generated/`, and builds `doc_recomp.exe`. It is safe to run again.

## Running

Point the program at your disc image. It reads the game straight from the ISO,
so nothing needs extracting except the boot executable, which it copies into a
`cache` folder on first run.

```powershell
doc_recomp.exe "C:\path\to\Dirge of Cerberus - Final Fantasy VII (USA).iso"
```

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
  for module images and `AllocSysMemory`, as on hardware (cf. upstream PR #342),
  and `sceCdReadClock` from the PC's clock.

The numbering follows `ps2-recomp-toolkit`, whose 0003 is the stall watchdog;
here the watchdog lives in `runtime/` instead.

## Roadmap

See [docs/roadmap.md](docs/roadmap.md).

## Licensing

GPL-3.0 (see [LICENSE](LICENSE)). The port builds on PS2Recomp's runtime, which is GPL-3.0, so this project uses the same licence. The licence covers this repo's tooling, config and runtime code only. It grants nothing over the game itself, its executable or its assets, and none of those may be added here.

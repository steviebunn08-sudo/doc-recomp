# Plan: discs from other regions

Asked by Armored Wheels, 2026-12-14: support the other releases "at some point". Early planning: nothing here is urgent,
and 0.1.x stays US-only until a region has been played through its first level.

Why now: a 0.1.3 player tried a Japanese disc whose boot program is `SLPM_666.29`. The launcher refused it, as designed
(step 1, `stepDisc` in `launcher/doc_launcher.cpp`: the boot program must be `SLUS_214.19` with one known SHA-256).

## Status after stop 84 (2026-12-17, stop 85 2026-12-20)

Steps 2 to 4 are done for PAL. Nothing is released; the launcher refuses the PAL disc unless `DOC_ALLOW_REGIONS=1`.

- **Builds and runs:** boot, opening movie, title, new game, the first movie and the first level (pause menu and HUD
  seen in German), in automatic runs of up to 5 minutes without a crash or stall.
- **50 or 60 Hz: 50 only.** The game sets its PAL option from its own disc ID ("SLES", function 0x242650 at 0x24271C)
  and offers no 60 Hz choice. The port now paces 50 fields a second when the game sets a PAL video mode (patch 0078),
  and the log shows 50 fields and 50 game frames a second in the movie.
- **Language:** the game reads the console's language setting, which is now Windows' language (patch 0078,
  `PS2TK_LANGUAGE=en|fr|de|es|it` overrides). Seen: English, French, German and Spanish.
- **IOP binds** (patch 0077): PAL needed the IOP to run before a bind is answered.
- **Fixed (stop 85, 2026-12-20, patch 0079): the fade after the difficulty menu.** While the menu faded before the
  first movie (New Game, Normal), its picture was drawn only down to about row 225 of 512; below it, old picture memory
  showed. The game reads the menu screen back into EE memory, darkens it there and sends it back each field through
  `sceGsSetDefLoadImage` (0x441278, called from its TIM2 code at 0x412770) in two parts, 448x200 and 448x312, 24-bit.
  Our stand-in counted 24-bit pixels as 4 bytes, so the second part's IMAGE size, 0x8880 qwords, ran past the 15-bit
  NLOOP into the EOP bit: 0x0880 qwords, about 26 rows, reached the GS. Counted at 3 bytes (as the GS does), it is 0x6660.
  The US game's second part is 448x248 (0x6C80 at 4 bytes, under the limit), which is why the US build looked clean.
  Found with the port's per-draw GS dump (`PS2TK_GS_OPTIONS=dump_dir=...;dump_field=<n>;dump_info=1`), a guest RAM dump
  (`PS2TK_COVERAGE_AT`) and a search of it for the uploaded rows. Checked: the PAL fade now matches PCSX2 2.8.2's, the
  first movie follows; the US fade and first movie unchanged, no errors in either log.
- **Not tried on PAL:** sound by ear, widescreen and FOV by eye in a level, keyboard and mouse, the Controls tab's
  mirroring, bosses, saving and loading, HD movies, the US texture pack. `DOC_GC_CONFIG_BLOCK` is unknown for PAL (0).
- **US build:** `generated/` is identical and, before patches 0077 and 0078, the exe differed only in linker timestamps.
  The overlays differ in one header word that never runs (+0x40, now blanked). The exe is no longer identical on
  purpose: the two patches and the translated menus are in it.

## The releases

Serials from PSX Data Center and the PCSX2 wiki (2026-12-14). Armored Wheels' own PAL and first-release Japanese images
are on this PC since 2026-12-14 (outside the repo, `C:\dev\doc-discs\`); no International image yet.

| Release | Serial (boot program) | Notes |
|---|---|---|
| North America | SLUS-21419 (`SLUS_214.19`) | the port today |
| Japan, first release (2006-01-26) | SLPM-66271 (`SLPM_662.71`) | Japanese text and voices; the original game, before the changes made for the West. `SYSTEM.CNF` `VER = 1.01`, `HDDUNITPOWER = NICHDD` (it has the online mode, HDD) |
| Japan, **International** (Ultimate Hits, 2008-09-04) | SLPM-66629 (`SLPM_666.29`) | **the player's disc**. Built from the Western version (to check: how much of the US code it shares) |
| Europe (PAL) | SLES-54185 (`SLES_541.85`) | English, French, German, Spanish, Italian on one disc; `SYSTEM.CNF` says `VMODE = PAL` (to check: a 60 Hz choice) |
| Asia | SCAJ-20169 (`SCAJ_201.69`) | probably the Japanese build; last |

"Lost Episode" was a mobile game, not a disc: nothing to do for it.

**First target: PAL (SLES-54185)** (decided by Armored Wheels 2026-12-14, after the comparison below): its executable is almost the
US one moved by a few KB, every address the port hooks has a match in it, and the disc is here. Then the first Japanese
release (SLPM-66271, disc here, about two thirds of the code shared), then International (SLPM-66629, the player's disc;
needs an image) and Asia.

## First comparison (2026-12-14)

Made with scratch scripts (`disc_info.py`, `match.py`, `make_toml.py`; to become `tools/match_functions.py`). Addresses
and sizes only.

| | US `SLUS_214.19` | PAL `SLES_541.85` | Japan `SLPM_662.71` |
|---|---|---|---|
| Size, `.text` | 4,733,144 B, 0x35F914 | 4,759,880 B, 0x360714 (+0x800 code) | 5,128,776 B, 0x3C0394 |
| `.data` / `.bss` | 0x46A280 / 0x4B0C00 | 0x46B080 / 0x4B1B00 | 0x4CAD00 / 0x535800 |
| `.kel_us_overwrap_extended_program_section` | 0x516B40, 0x3110 | 0x5183C0, 0x79C0 | none |
| `.kel_title` / `.kel_net` | 0xAA0000 / 0xBBFF00 | 0xAA0000 / 0xBBFF00 | 0xAA0000 / 0xBC7F00 |
| `KEL.DAT` code image version words | 0x44991BB4 (18, the ones the port uses), 0x44991BC9 (29), older | 0x44FC0270 (18), 0x44FC02A0 (29), same older | 0x439940B3 (16), two older |
| `find_functions.py` | 14,125 | 14,088 | 15,151 |
| US functions matched (masked hash, then neighbours) | - | 13,992 (99.1%) | 9,690 (68.6%) |
| The 24 US functions the runtime hooks | - | all 24 | 15 (none for the camera path 0x3299C8, the FOV write 0x40C6A0, the controls save/load 0x255F08..0x256358, the Config screen 0x5281E8 / 0x528218, the input set-up 0x2541E0 / 0x254388, the keyboard read 0x428340) |
| `doc.toml` stubs (387) found | - | all | all but `DelayThread`, `sceSifRebootIop` |
| `ps2_recomp` with that config (MMIO and jump tables left out) | - | exit 0, 14,092 files, 16 s | exit 0, 15,155 files, 15 s |

So both discs recompile. Not tried yet: compiling and linking (the runtime still names US addresses, step 3), the
overlays (`recomp_overlays.py` writes into the repo's `game\overlays` and `generated_overlays`, so it needs a per-region
output folder first), and `overlay_calls.txt` for each region.

Both the US and PAL discs hold two sets of overlay images built from their own executable (18 and 29): the 29-image set
is not used by the port today (check what loads it: the `.kel_us_overwrap` section is the candidate).

## What is tied to the US executable today

A survey of the repo on 2026-12-14. Everything below names US addresses or the US serial.

| Area | Where | What changes per region |
|---|---|---|
| Disc check | `launcher/doc_launcher.cpp` `kBootElf`, `kBootElfSha256`, `stepDisc`; the file dialog's title | a table of known boot programs, each with its SHA-256 and its config folder |
| Function map | `config/functions.csv` (14,126 functions), written by `tools/find_functions.py` | regenerated from that region's ELF; the tool is not tied to one game build |
| Recompiler config | `config/doc.toml`: `input = "game/SLUS_214.19"`, 387 `name@0xADDRESS` stubs (libgraph, libkernel, libc, gcc), 16 MMIO sites, jump tables | stubs found again by name/pattern in the new ELF; MMIO and jump tables come from ElfAnalyzer again |
| Overlays (boss AI, title, movie player) | `tools/recomp_overlays.py` `GAME_VERSION = 0x44991BB4` (word +0x40 of each code image in `KEL.DAT`), `BASE`/`END`; `config/overlay_calls.txt` (542 addresses); `runtime/overlay_swap.cpp` `kTitleEntries` | the region's version word; its own overlay_calls; title entry addresses. The US `KEL.DAT` already holds images "built against other executables": they may be another region's (check) |
| Widescreen and FOV | `runtime/widescreen.cpp` (~25 addresses: the view at 0x4FAF50, 0x40C570 and its two `lui` constants, camera paths 0x3ED7D0 / 0x3299C8 / 0x3EDE60, 0x40C058) | addresses; the values (73.5, 1.18, 1.0) should be the same game data |
| Game's controls tables | `runtime/game_controls.cpp` (~14: tables at 0x4DF840.., save routine 0x256358, Config screen 0x5281E8..) | addresses; the Japanese builds may swap circle and cross for confirm/back, which changes the default tables |
| USB keyboard and mouse | `runtime/usb_hid.cpp` (~7: SIF wrapper 0x427B04, reply buffers 0x48B100 / 0x48AEB0) | addresses; keyboard layout (the US game already looks for a JIS keymap, toolkit note) |
| Boot logo fix | `runtime/game_fixes.cpp` `kDrawLogoSprite = 0x2437E0` | address |
| Patches | `patches/ps2recomp/`: generic runtime fixes, no DoC addresses found (the hex in 0009, 0057 are comments/physical addresses); `patches/pcsx2gs/`: draw signatures and texture hashes | the texture hashes in `runtime/pcsx2gs/button_prompts.cpp` (prompt pictures) and patches 0009 / 0011 (prompt cells per texture hash) match US textures; the menu look patches (0005, 0007, 0008, 0018) need checking. Japanese text means other textures |
| Serial as a folder name | `runtime/launcher.cpp` (texture pack folder `SLUS-21419`), `runtime/pcsx2gs/pcsx2gs_glue.cpp` (`textures\SLUS-21419`, GameIndex settings, capture title) | the region's serial; HD texture packs are made for one region |
| Scripts | `scripts/build_from_payload.ps1` (refuses anything but `SLUS_214.19`), `make_payload.ps1` / `make_zip.ps1` (exclude `SLUS_*` only) | take the boot name from `SYSTEM.CNF`; exclude every boot program (`SL??_*`, `SCAJ_*`) |
| Saves | the memory card folder name (`BASLUS-21419...`) | per region; saves are not shared between regions |
| Movies | HD movies by movie number (`movies_hd\movie_NN`), subtitles (stop 41) | numbers and timings may differ; PAL movies may be 25 pictures/s |

## How a region is chosen

The build happens on the player's PC from their own disc, so the region can be fixed **at build time**; the game exe
does not need to switch at run time.

1. `stepDisc` reads the boot program's name from `SYSTEM.CNF` (it does already), looks it up in a table
   `{ boot name, SHA-256, serial, config folder, supported }`, and refuses with a clear text if the hash is unknown
   or the region not supported yet ("This is the Japanese International disc; it is planned, see ...").
2. Config moves to one folder per region: `config/SLUS-21419/` (today's files, moved with `git mv`),
   `config/SLPM-66629/`, ... Each holds `doc.toml`, `functions.csv`, `overlay_calls.txt` and a new `region.toml`
   (overlay version word, title entries).
3. The launcher passes the folder to each build step (`find_functions.py`, `ps2_recomp`, `recomp_overlays.py`) and
   `-DDOC_REGION=SLPM_66629` to CMake.
4. `runtime/doc_region.h` (new) holds one struct of addresses per region, picked by `DOC_REGION`:
   `widescreen.cpp`, `game_controls.cpp`, `usb_hid.cpp`, `game_fixes.cpp`, `overlay_swap.cpp` read their addresses
   from it instead of literals. The generated function names (`sub_0040C570_0x40c570`) used by `widescreen.cpp`
   become macros in the same header. A region without an address for a feature turns that feature off (and the
   settings window greys it out) instead of failing to build.
5. The runtime takes the serial from the build (`DOC_SERIAL`) for the texture folder, saves and the capture title.

The US build must come out byte-for-byte the same after steps 2 to 5 (compare `doc_recomp.exe` before and after,
except the version stamp): that is the test that the move broke nothing.

## Finding the US addresses in another ELF

A new `tools/match_functions.py <us.elf> <us functions.csv> <other.elf> <other functions.csv>`: hash each function
with the parts that move between builds masked out (`jal` targets, `lui`/`addiu`/`lw` address halves, branch
offsets stay), match by unique hash, then grow matches through callers and callees. Output: a US→region address map,
with "no match" listed. Only addresses go into the repo (the map), never code. Data addresses (the view at 0x4FAF50,
the controls tables) come from the `lui`/`addiu` pairs inside matched functions.

The per-region header is then filled from that map and checked by hand for each feature (widescreen in a level, the
controls tables at the title, the boss overlay in Dragonfly GL).

## PAL timing

PS2 PAL games usually run at 50 Hz, and many slow down by 5/6. Check on the disc (in PCSX2) whether DoC PAL has a
60 Hz choice. The port's pacing (patch 0047, `ee-timeline-pacing`), the IOP clock (0009), vsync count and the movie
rate (29.97 in `PS2TK_HD_MOVIE_DUMP`) assume NTSC: either force the game's 60 Hz mode, if it has one, or pace at
50 fields a second from the game's own video mode (`sceGsResetGraph`'s mode argument, PAL = 3).

## Texture packs (asked 2026-12-14)

No conversion tool. PCSX2-style packs name each texture by a hash of its pixels and palette, not by the disc, so a
texture that is the same on two discs has the same file name and the US pack applies as it is. The ones that differ are
mostly textures with words on them, which a converter could not turn into the other language anyway; and the pack the
playtester uses is paid work, so no converted copies (see the respect-creators rule). Instead: in any region the port
also looks in the `SLUS-21419` pack folder, and one scene's texture dump on both discs shows how much of the pack
matches. Players can make their own textures for the rest.

## Text and fonts

The game draws its own text with its own fonts from the disc, so Japanese and European text needs nothing from the
port. What does: texture hashes the port matches (button prompts, menu look), the HD texture pack folder, and the
port's own menus (in Windows' language since stop 84: English, French, German, Spanish, Italian; Japanese needs a font
and another column).

## Order of work

| Step | What | Done when |
|---|---|---|
| 0 | Disc images on this PC, outside the repo | PAL and SLPM-66271 done 2026-12-14; SLPM-66629 still needed |
| 1 | Compare each ELF with the US one | done for PAL and SLPM-66271 (above) |
| 2 | Recompile it alone: `config/<serial>/doc.toml` from the US one through the address map, `ps2_recomp` runs, the build links with region features off | done for PAL (stop 84); Japan: `ps2_recomp` only |
| 3 | Config per region and the launcher's table (sections "How a region is chosen" 1 to 3) | US build unchanged byte-for-byte; the launcher accepts the new region behind a "not supported yet" switch (`DOC_ALLOW_REGIONS=1`): done, stop 84 |
| 4 | `tools/match_functions.py` (from the scratch `match.py`), then `doc_region.h` and the five runtime files | addresses done, stop 84; widescreen, controls, keyboard and mouse, boss overlays still to be tried on PAL |
| 5 | Playtest level 1 and the Dragonfly GL fight on PAL (and its 50/60 Hz) | then the launcher accepts it without the switch, in a release with the owner's yes |
| 6 | SLPM-66271 (its missing hooks found by hand), then SLPM-66629, then SCAJ-20169 | each through steps 1 to 5 |

Also: the undub patch (Japanese voices on the US disc, roadmap) changes data, maybe not the executable: if its
`SLUS_214.19` has the US hash, it already works; otherwise it is one more row in the table.

## Not decided (for Armored Wheels)

- Whether region builds are announced as "experimental" in a release or kept behind the switch until a full playthrough.
- Whether the player's Japanese disc owner can be asked for logs from a build behind the switch (they would need the
  launcher's log choice on).

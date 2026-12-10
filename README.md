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

*Updated at each milestone. Last update: 2026-12-10 (stop 77: the installer, `DoC-Recomp-Setup-0.1.0.exe` (Inno Setup 6.7.3, about 46 MB): a dark setup wizard in the port's colours with the revolver on its pages (welcome, licence, folder, your disc, Start menu / desktop / Add to Steam, a hardware-check page with a tick or cross for each part of the PC), then the launcher builds the game in about 2.5 minutes in its own window, now dark like the wizard, and starts it; installing a newer setup over a built game warns that it will be rebuilt, rebuilds, and keeps your saves and settings; uninstalling asks whether to keep saves and settings; "Add to Steam" (a button in the settings window and an option in the installer) puts the game in your Steam library with its own cover, banner and logo, and the uninstaller takes it out again; every pop-up of the launcher and the settings window is in the same dark style; the playtester installed, played to a save, upgraded and uninstalled; next, the weight trim, then the pre-alpha release page; stop 76: `DoC Recomp.exe`, the launcher: on the first start it checks the PC (Windows 10 or 11, a processor with AVX, a Direct3D 11 graphics card, room for the build) and builds the game from your disc in its own window, with the step, a progress bar and the log's last lines: it checks the disc, downloads the free build tools (checked by SHA-256), recompiles and compiles, in about 2 to 5 minutes; a stopped or failed build carries on from the step it reached, and a newer version installed over it rebuilds and keeps your saves and settings; every later start goes straight to the game, which now has its icon and no console window; `DoC Recomp.exe --check` runs the hardware check alone; the playtester played part of level 1 from a launcher-built copy; next, the installer itself; stop 75: the installer's first piece: `scripts\make_payload.ps1` gathers everything the installer will copy (the prebuilt PCSX2 GS, the kzbridge DLL, the recompiler, Microsoft's C++ runtime DLLs, the build files and library sources, the licences) into `installer\payload`, with nothing from the game; a copy of it built the game with the free clang compiler alone, no Visual Studio, no git and no downloads, in under 2.5 minutes, and that exe reached the title; next, the launcher's build window; stop 74: the game builds without Visual Studio: the free llvm-mingw compiler (clang) builds it in 106 s instead of about 25 minutes, and the playtester found it plays the same in Kalm and a heavy fight; kzvu and kzipu are reached through a small MSVC-built `kzbridge.dll`; next, the installer's payload script; stop 73: the sound loop after a Phoenix Down revive in the chapter 1 boss fight is parked as an intermittent known issue: PCSX2 is fine there, the loop came once more in three tries (the music, and it recovered), and two new logs, `PS2TK_SPU2_VOICE_LOG` and `PS2TK_SPU2_STREAM_LOG`, are ready to show the cause next time; stop 72: a saved bug report can be sent: "Report on GitHub" in the Report tab opens a new issue on this repo in your browser, filled in with your words and `report.txt`, and opens the report's folder with `_report.zip` selected to drag in; "Copy the pictures zip" puts the private zip on the clipboard to send privately to the developer, never in the issue; nothing is uploaded by the game; an issue template for reports written by hand; stop 71: the bug report tried on real glitches; the Report tab's text box now takes speech-to-text and pasted text (every typed character and a quick Ctrl+V reach it), and a right-click in it gives Cut, Copy, Paste and Select all; found on the way: the sound loops after a Phoenix Down revive in the chapter 1 boss fight, and a short blend of two shots at the cut into that fight's intro; stop 70: a Report tab in the Insert menu: type what went wrong in its text box, keep or leave out each replay and screenshot of this run (with no replay yet, the 5 seconds before the menu opened are saved), and "Save the report" writes `reports\DoC_<date>_<time>` with `report.txt` (the build, Windows, CPU, memory, graphics card and driver, screens, the switches set), `settings.ini`, the log and two zips: `_report.zip` to attach to a public issue and `_pictures_private.zip` to send privately; then a note and an "Open the reports folder" button; stop 69: the SQUARE ENIX logos at the start no longer jump a line now and then; PCSX2's GS now waits for the graphics card after each picture, `PS2TK_GPU_SYNC=off` goes back; stop 68: the port keeps the last 5 seconds of small pictures in memory for bug reports; F7 or the Insert menu's "Save the last 5 seconds" writes them, and the 2 seconds after, into `reports` next to the game; on by default, a switch in Insert > Interface; stop 67: the Field of view setting now works with widescreen on, and aiming, the sniper scope and in-engine cutscenes keep their own zoom with widescreen on (each angle the game sets is widened for 16:9 instead of every view being drawn at 90 degrees); stop 66, options compared with Rogue Galaxy Recompiled: a Vertical sync choice (Off / On / Fast) and a volume with mute (a new Sound tab), in the settings window and live in the Insert menu; Alt+Enter switches between fullscreen and a window while playing (remembered for the next start, and the Insert menu's Display now switches at once); F10 or the Insert menu's "Take a screenshot" saves a screenshot into `screenshots`; options that do nothing as things stand are shown greyed with the reason; the log goes to `last-run.log` next to the game (the run before kept); stop 65: "Save textures" saves every texture the game draws, in PCSX2's names, to make HD textures with a free upscaler (see "HD textures"), in the settings window and live in the Insert menu's Graphics tab; stop 64: "Depth of field" (Original / Off / Custom with a strength for the blur in play) and Glow as its own switch replace "Remove blur"; a field of view slider for the normal camera, 59-103 degrees (the game's own 73.5 marked), in the settings window and live in the Insert menu's Graphics tab; aiming, the sniper scope and in-engine cutscenes keep the game's own view (cutscenes can follow it with a switch); stop 63: anti-aliasing (FXAA, supersampling 2x, or both) and AMD CAS sharpening in the settings window and the Insert menu's Graphics tab, changed at once; stop 62: the game's own Options > Config and the Insert menu's Controls tab now show each other's changes, also with the Insert menu opened over the Config screen; the tab names the actions as the game does and has "Previous shortcut item"; the Config's glyphs show each button (or its key) as bound; stop 61: the "skip" prompt over the original story movies shows your controller's or keyboard's button too, and follows a switch of device during the movie; stop 60: with an HD texture pack the gold menu pointer and the HUD icons no longer have a faint box around them; stop 59: a dead zone slider for each stick in the Insert menu's Controls tab; stop 58: the opening movie no longer bounces or flickers in some boots; after a graphics hitch the game now catches up instead of staying a few fields behind; stop 57: the game's own button prompts (tutorials, "skip", the item icons) show the glyphs of the controller or keyboard and mouse you used last, for the buttons and keys you bound, with the DualSense / DualShock 4 touchpad for Select; stop 56: every key, mouse button and controller button in the Insert menu's Controls tab can be picked to change what it does, straight in the game's own settings, with layout presets, swapped sticks and Zoom held instead of toggled; stop 55: with Keyboard and mouse Off the keyboard can walk and aim as a PS2 controller, W A S D the left stick and the arrows the right stick; stop 54: a controller's Home button opens the menu, the shoulder buttons switch its tabs, the Controls tab's controller shows its own shoulder glyphs; stop 53: the Insert menu's Controls tab shows a keyboard, the mouse and a controller with what each key and button does in the game; stop 52: keyboard and mouse through the game's own USB keyboard and mouse support, found by itself; stop 51: "Remove blur", the game's depth-of-field blur and glow can be turned off; before that, stop 50: movie upscaler and whole subtitles over movies; stop 49: in-game menu on Insert, stats banner on F1).*

**Early but playable: chapters 1 and 2 play through**, with picture, sound, subtitles, controls and saves, on the
playtester's PC (chapter 2 since 2026-11-11). The hang after a movie (no menu or no level) is fixed since 2026-11-13:
the IOP's memory now reuses freed space (patch 0062). Movies show their subtitles and the pause screen since
2026-11-13 (patch 0063), and their sound no longer repeats words since 2026-11-16 (patch 0064). The thin strip at the bottom of story movies is
gone since 2026-11-17 (a fix to PCSX2's GS, `patches/pcsx2gs/`), and since stop 44 the same day movies no longer
shake: each picture's two half-pictures are woven back into one whole picture (`patches/pcsx2gs/0002`). The chapter 2
vehicle jitter (stop 45) turned out to be in the original game as well (the playtester's PCSX2 recording: "about the
same"); on the way, the sound chip's read position now moves smoothly as on a PS2 (patch 0066). Open: the chapter 1
cutscene shake (not checked against the original yet). **Since stop 46 (2026-11-18): HD movies.** The port saves
each movie it plays from your disc (picture and sound, `PS2TK_HD_MOVIE_DUMP`), you upscale the file with any video
upscaler, and the port plays it in place of the original, frame for frame, with the game's own sound, subtitles, pause
screen and skip (see "HD movies" below). **An HD texture pack in PCSX2's format loads** (`PS2TK_GS_TEXTURES`; tested
with 1vierock's 4K pack, which you buy from its creator; the port ships none). Original movies now show each picture
whole instead of mixing two on every other field. **Since stop 50 (2026-11-19):** subtitles in movies are whole
again (no stripes, no rows missing from the letters), movies can be saved as they play and upscaled from the
settings window with Video2X (see "HD movies"). **Since stop 47 (2026-11-18): true 16:9 widescreen** (`PS2TK_WIDESCREEN=on`):
the 3D world shows more at the sides instead of being stretched, the HUD is widened like with PCSX2's widescreen patch
(right places, a third wider), movies stay 4:3 between black bars; the playtester: "pretty much right". Window sizes
1080p / 1440p / 4K and borderless or exclusive fullscreen are switches too (see "Widescreen and display" below). Off by
default until stop 48. **Since stop 48 (2026-11-18): widescreen and borderless fullscreen are the defaults**
(the playtester's choice; `PS2TK_WIDESCREEN=off`, `PS2TK_DISPLAY=window` go back). Also the seam that flickered at the right edge of
movie pictures is gone (playtester: "Gone"), and borderless / exclusive fullscreen now show the picture while the game
has focus (it was black with debug text); 4K runs at 60 fields/s. **A settings window ("DoC Recomp") opens before
the game:** screen (any monitor or TV), resolution, display, disc, HD texture pack, widescreen, stats box (see "The
settings window" below). **Since stop 49 (2026-11-18): an in-game menu on Insert** (the game freezes while it is
open; display, graphics, interface and controls tabs; full screen with help beside each option, or a compact side
panel; restart and quit; see "The in-game menu" below), and **F1 shows the stats as a thin banner across the top**
(compact or detailed). Playtester: "Everything looks good". Nothing past
chapter 2 has been tried yet. Playtest tools: F1 (or `PS2TK_OSD=1` / `2`) shows the stats banner, `scripts\record_game.ps1` records
the game window (do not use it for now: it made the game crawl in stop 40) and `tools\video_tools.py` reads the recording. The build has
only ever been set up on that one PC (see "Getting started").

| Area | State |
|---|---|
| Boot | Boots from the ISO through the disc, the game's own I/O-processor modules (sound driver, memory card) and into the game's main loop. The game's USB keyboard and mouse drivers load and register their services, but have no USB stack to find a device with (the log shows `unhandled import usbd:4` twice at each boot); since stop 52 the port answers their calls with the PC's keyboard and mouse (see below) |
| Graphics | Drawn by **PCSX2's own hardware GS** (DX11, 4x resolution by default, `PS2TK_GS_SCALE=1..8`), the default renderer since 2026-11-04, through the bridge from PS2Recomp-Fixer by She39. Title sequence, main menu (right position and backdrop), font text, 3D scenes, cutscenes with subtitles and gameplay with HUD all draw. The old software GS (`PS2TK_GS=soft`) is kept for comparisons; with it the menu is offset and its backdrop is missing |
| Speed | **A steady 60 fields/s through menus, movies, cutscenes and ordinary gameplay.** Heavy fights too since stop 39: with the IOP and SPU2 on their own thread (now the default) the chapter 1 final boss runs at a median of 60.0 fields/s (lowest about 59; about 56 without it, `PS2TK_IOP_THREAD=off`). Below 60 the game and its sound slow down together instead of stuttering. VU1 and VU0 run on PCSX2's microVU (kzvu), the IOP skips its idle scans (0041), EE timers / IOP get time in batches (0044), VIF1 UNPACK has a verified fast path (0046), and every EE wait is paced on one timeline so overruns are made up (0047). PCSX2's shader cache survives rebuilds (fewer first-time hitches at scene changes) |
| Audio | **Menu music, movies, cutscenes, dialogue and gameplay sound all sound right** (playtester, 2026-11-06, stop 35). **Sound is on by default** (`PS2TK_AUDIO=off` silences it). The SPU2 is emulated (upstream PR #308 by VariableDeclared, patch 0038) with PS2Recomp-Fixer's AutoDMA streaming, reverb and interpolation (She39, patch 0040). Music is ATRAC3, decoded by the game's own code on the EE, which needed correct MMI instructions (patch 0057). When the game runs below full speed the sound slows with it at the same pitch instead of breaking up (patch 0058). The SPU2 keeps time with the EE, so sound stays in step with the picture: before patch 0064 it ran 1.4 % fast in movies and repeated short stretches of speech (playtester confirmed the fix 2026-11-16) |
| Input | A controller drives the menus and **gameplay**: Vincent runs with the left stick, the right stick turns the camera and aim, R1 fires and R2 reloads. The playtester has played the whole of chapter 1 with it (only an Xbox controller tried so far). The broken controls were a recompiler bug: `sqrt.s` read register $f0 instead of its operand, so all 357 square roots in the game (vector lengths, normalisation) were wrong; fixed with PS2Recomp-Fixer's FPU/VU0/MMI fixes (patch 0048). LT/RT reach the game as L2/R2 (patch 0045). No keyboard or mouse yet |
| Movies | **HD movies (stop 46):** each movie can be saved from your disc and replaced by your own upscaled file, shown frame for frame at the upscale with the game's own sound, subtitles, pause screen and skip (tested with a 4x test file of the opening and the prologue: every frame on time, playtester confirmed). Original movies show each picture whole (no combing on motion). **The opening movie plays with its sound** (2026-11-06, playtester confirmed): the game's own player runs as recompiled code on PCSX2's IPU (kzipu, from KillzoneRecomp). Start skips it, it returns to the logo and menu, and the menu's idle replay works. `PS2TK_MOVIES=off` skips it entirely. The prologue movie (Game Start, Midgar) plays with its subtitles, and Start pauses it with the pause screen and its skip option (patch 0063, playtester confirmed 2026-11-13). Other movies later in the game are not all checked yet. The SQUARE ENIX logo before it shows too (`runtime/game_fixes.cpp`; playtester confirmed 2026-11-07) |
| Saves | **The first-run flow works** (2026-11-05): a new game on an empty card asks to create save data, shows the autosave notice and the Config window, then starts the game; later launches show the Load screen and skip Config. Save files have the same names and sizes as on PCSX2's card. **Autosaves work** (stop 31): the first in-level autosave writes `scene000` and the level carries on. Loading works too: the playtester loaded the autosave and a temporary save made later |
| Bosses | The chapter 1 mid-boss (Dragonfly) and final boss (Dragonfly GL) both fight and can be beaten. The final boss's AI is a code overlay the game loads from the disc; 18 such overlays are recompiled and swapped in (stop 33), and two of them have run so far (the movie player and that boss) |
| Open | The cause of one hang seen once with the IOP thread (stop 39); chapters 2 onward, later movies, Training Mode and the Tutorial not rechecked; USB keyboard and mouse; a setup on another PC (only ever tried on the playtester's). The full list is in [docs/roadmap.md](docs/roadmap.md) |

Milestones so far: main loop reached (boot stop 18), first image (stop 18),
playable speed on the first screen (stop 19), title screen (stop 20), full
title sequence without crashes (stop 21), main menu with working controller
input (stop 22), font text and the Tutorial Menu (stop 24), 3D scenes in Training Mode (stop 25), the Game Start
prologue (stop 26), first gameplay with PCSX2's GS (stop 27), working gameplay controls (stop 28), ladder climbing:
VIF0 collision data reaches VU0 (stop 29), soldiers in their real colours (stop 30), autosave and loading (stop 31),
the first-run Config window (stop 32), the chapter 1 final boss fights and can be beaten (stop 33), the opening movie
with sound (stop 34), and sound right in menus and gameplay (stop 35). Every
stop and its fix is recorded in
[ps2-recomp-toolkit's game note](https://github.com/steviebunn08-sudo/ps2-recomp-toolkit/blob/main/games/SLUS-21419.md).

## HD movies

The game's movies are 640x448. The port can show your own upscaled versions instead; it never ships any.

1. **Save the movies from your disc.** Run with `PS2TK_HD_MOVIE_DUMP=<folder>` and watch the movies (each one is
   saved the first time it plays to its end or is skipped): `movie_02_original.mkv` is the opening, `movie_11` the
   prologue. The files are lossless and large (the 7-minute prologue is 2.7 GB).
2. **Upscale them** with any video upscaler (free: Video2X with Real-ESRGAN; paid: Topaz Video AI), for example 4x to
   2560x1792. Keep every frame: no frame interpolation or frame-rate change.
3. **Put the result in `movies_hd`** next to the exe as `movie_NN.mkv` (or `.mp4`, ...), the number without
   `_original`.

The game still plays its own movie underneath (its sound, timing, subtitles, pause screen and skip are unchanged);
the port draws the HD picture over each of its pictures at the upscale, before the subtitles. Pictures larger than
the upscale (640x448 x `PS2TK_GS_SCALE`) are scaled down to it. How it works: `runtime/pcsx2gs/hd_movies.cpp` and
`patches/pcsx2gs/0003`.

**Since stop 50 (2026-11-19):**

- **Save movies as they play:** a box in the settings window and in the in-game menu (Insert > Graphics; it shows how
  many are saved and how many have an HD file), `save_movies` in `settings.ini`, `PS2TK_SAVE_MOVIES=on`. Movies go
  to `movies_original` next to the exe. A skipped movie is saved up to the skip; a later, longer play replaces it.
- **Upscale button** (settings window, "HD movies" row, with an "Upscaler" choice: Fast, the default, or Detailed): upscales every
  saved movie that has no HD file yet with [Video2X](https://github.com/k4yt3x/video2x) (k4yt3x, AGPL, not shipped:
  download it yourself; the port looks for a `video2x` folder next to the exe or its parent, or asks). It runs in
  its own console window. Detailed (Real-ESRGAN plus) took 44 min for the 2-minute opening on an RTX 4070 SUPER;
  Fast (realesr-animevideov3) about 25 frames a second. Side by side in game (opening movie, 2026-11-19) the playtester saw no difference, so Fast is the default. Output is about 115 MB a minute. Video2X 6.4.0 crashes as
  it exits after writing the whole file; the port keeps the file (frame counts checked).
- **Subtitles over movies:** the game draws each subtitle into both halves of its split-field picture, each half with
  its own rows of the font. The port now gives each half back its own subtitle when that half gets its new picture
  (`PS2TK_MOVIE_SUBS=off` for the old behaviour). Subtitles stay at the PS2's resolution.

## HD textures

The port can show sharper textures in place of the game's. It never ships any: you make them from your own disc,
or use a pack someone made for PCSX2 (they are the same format, see below).

**Use a pack:** put a PCSX2-format pack for SLUS-21419 in a `textures` folder next to the exe (or pick it in the
settings window). The port loads it itself; nothing is put into an emulator. Packs only share PCSX2's file names
and folders, so a pack for PCSX2 works here and one made here works in PCSX2.

**Make your own:**

1. **Save the game's textures.** Turn on "Save textures" (settings window, or live in Insert > Graphics;
   `texture_dump=1` in `settings.ini`, `PS2TK_GS_TEXTURE_DUMP=1`) and play. Every texture the game draws is saved
   once, at its original size, as a PNG in `textures\SLUS-21419\dumps` next to the exe (with an HD texture pack in
   use: in the pack's own folder, and only the textures the pack lacks). Only what you see is saved, so play through
   the parts you want sharper. The Insert menu shows the folder and how many are in it. Movies are not saved.
2. **Upscale them** with a free tool:
   - [Upscayl](https://github.com/upscayl/upscayl): the simplest. Choose the `dumps` folder, a model and 4x.
   - [chaiNNer](https://github.com/chaiNNer-org/chaiNNer): more control, for example one model for the HUD and
     another for scenery.
   - [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN): a command-line tool for any graphics card.
   Good models: **4x-UltraSharp** for the HUD, menus and text, **4x Remacri** for scenery and characters
   ([OpenModelDB](https://openmodeldb.info) has more). Paid: Topaz Gigapixel.
3. **Put the results in** the `replacements` folder beside `dumps`, keeping every file name as it is (the name is
   how the port finds the texture). With HD textures on, they show from the next start.

Tips: keep the transparency (save as PNG with alpha, or DDS); 2x to 4x is enough; check the HUD and the button
prompts after upscaling, where faint edges show first. Share what you made only as your own work: the textures are
from Square Enix's game, so share the pack the way PCSX2 pack makers do, at your own risk, never through this
project.

- How it works (stop 65): PCSX2's own texture dump in `pcsx2gs.dll`, so the files have PCSX2's names and a saved
  texture put in `replacements` replaces itself (checked: inverted copies of the title's textures showed inverted).
  The PNGs are written on PCSX2's worker thread. `patches/pcsx2gs/0014` switches it while the game runs and adds
  `texture_load=0` (the folder only for saving, with HD textures off). An empty `replacements` folder is not taken
  for a pack.

## The settings window (launcher)

Since stop 48 a small window, titled **DoC Recomp**, opens before the game: display (borderless fullscreen or a
window), **screen** (every monitor by the name Windows gives it, so the game can go on a TV), resolution (fit the
screen, 1080p, 1440p, 4K, or the PS2's native 640x448 scaled up), the **game disc** and an **HD texture pack**
(each with Browse; the pack also has Clear), widescreen, the stats box, "remove the game's blur" (since stop 51) and "show this window at every start". Play (Enter) starts, Quit (Esc) leaves. Its colours follow the game's
menus; it uses Windows' own fonts and no game art. `runtime/launcher.cpp`.

- The choices are kept in `settings.ini` next to the exe. A `PS2TK_*` setting already in the environment always wins.
- Turned off, the window comes back while Shift is held at start (or with `PS2TK_LAUNCHER=on`); scripted runs use
  `PS2TK_LAUNCHER=off`.
- **Found by itself:** the disc image given on the command line, else the last one chosen, else the only `.iso` next
  to the exe (or in `game\` beside it); an HD texture pack in a `textures` folder next to the exe, then next to the
  disc image (the pack's `replacements` folder directly inside, or in `SLUS-21419` inside, as PCSX2 lays it out). The
  port ships no texture pack.
- `PS2TK_MONITOR=<n>` (1 = the main screen, then left to right, as the window lists them) or a Windows device name
  (`\\.\DISPLAY2`) picks the screen without the window.

## Remove blur (stop 51)

The game draws two full-screen effects over its 3D picture: a **depth-of-field blur** (the picture copied into a
quarter-size buffer and blended back, in gameplay over the far pixels by a depth test, in cutscenes by a focus amount
per pixel; this is the soft, slightly blocky look of distant things) and a **glow** (bright pixels copied, spread and
added back). "Remove blur" skips them in PCSX2's GS (`patches/pcsx2gs/0006`): the settings window's box removes both (the
playtester's choice); Insert > Graphics > Remove blur picks off, depth blur, or depth blur and glow, and changes at once.
`settings.ini` `remove_blur=0/1/2`, `PS2TK_REMOVE_BLUR=off|on|all`. Off by default: the blur also hid some of the
PS2's rough edges in the distance. Approved by the playtester in game (gameplay and Reeve's cutscene), 2026-11-19.

**Since stop 64 (2026-11-25)** "Remove blur" is two settings, in the settings window and Insert > Graphics (changed
at once there): **Depth of field**, Original (the game's), Off, or Custom, and **Glow**, on or off. Custom plays the
blur in gameplay at a **Blur strength** of 0-100 % of the game's (Insert menu slider; 25 / 50 / 75 % in the settings
window): that pass blends by one alpha for the whole draw (the vertex alpha, 32 of 128 in play), so the GS draws it
with that alpha as a fixed factor times the strength (`patches/pcsx2gs/0013`); 100 % leaves the draw as it is. The
cutscene blur is set per pixel by the frame's alpha, which the GS blend cannot scale, so Custom keeps it as the
game's (Off removes it). `settings.ini` `dof=original|off|custom`, `dof_strength=0..100`, `glow=0/1`; an old
`remove_blur=1` becomes `dof=off` and `2` also `glow=0`. `PS2TK_DOF`, `PS2TK_DOF_STRENGTH`, `PS2TK_GLOW=off`;
`PS2TK_REMOVE_BLUR` still works. Approved by the playtester in game, 2026-11-25.
The GS logs each kind of blur-like pass once (`[doc-blur]` lines) so a scene that stays soft can be traced.

## Anti-aliasing and sharpening (stop 63)

Both are PCSX2's own passes in its GS. **Anti-aliasing**: Off, FXAA (a filter over the finished picture, a little
soft), Supersampling 2x (the GS draws at twice the internal scale the screen needs, at most 8x, and the present
shrinks it), or both. **Sharpening**: AMD FidelityFX CAS (in PCSX2), Off / 25 / 50 / 75 / 100 %. There is no FSR: PCSX2's
GS has none, FSR's gain is speed, and CAS is the sharpening FSR builds on (the playtester's choice). Both are in the
settings window and in Insert > Graphics, where they change at once (`patches/pcsx2gs/0012`: the GS applies the change
at its next vsync). `settings.ini` `anti_aliasing=off|fxaa|ss2|ss2_fxaa`, `sharpening=0..100`; `PS2TK_AA`,
`PS2TK_SHARPEN`. Off by default. At 1440p with supersampling and FXAA (GS scale 8) the playtester's RTX 4070 SUPER
held 60 fps. Approved by the playtester in game, 2026-11-21.

## Field of view (stop 64)

The game's camera sets its field of view (in degrees) every frame through one small function, 0x40C6A0, which the
port replaces (`runtime/widescreen.cpp`). The normal camera asks for 73.5 degrees, the closer aiming views 57, 52 and
45, the sniper scope 37 and 25 (logged in play). **Field of view** (59-103 degrees, the game's own 73.5 marked as
default) replaces only that 73.5, so aiming and the scope keep the game's own zoom. In gameplay two camera routines
ask for 73.5 each frame, 0x3ED7D0 and then 0x3299C8 (whose angle is the one drawn); in an in-engine cutscene only
0x3ED7D0 does, and the cutscene's own shots set other angles. So the new angle goes to 0x3299C8, and cutscenes keep
the game's view unless **Field of view in cutscenes** is on (then their 73.5 shots widen too; shots with their own
angle never change). It works with widescreen on or off. In the settings window and in Insert > Graphics (a slider
and the switch, changed at once); `settings.ini` `fov=<degrees>` and `fov_cutscenes=0/1`, `PS2TK_FOV`,
`PS2TK_FOV_CUTSCENES`; `PS2TK_FOV_LOG=1` logs each angle the game asks for and which routines asked for 73.5.
Approved by the playtester in game, 2026-11-25. The idea of changing only the game's default angle comes from the
Rogue Galaxy recompilation (victor-takai); no code from it is used.

## Keyboard and mouse (stop 52)

The US game supports a **USB keyboard and mouse** itself: its Options have a keyboard set-up and a mouse sensitivity,
and its own drivers (Square's, on the disc) run in the port. They had no USB device to find; now the port answers the
game's calls to them as a USB keyboard and mouse would, from the PC's (`runtime/usb_hid.cpp`, `runtime/usb_hid_host.cpp`).
So the keys and the mouse are the game's own controls, set in its **Options > Config**; a controller keeps working.

- **Found by itself:** the game sees them from the first key press or click in the game window. Then the Windows
  pointer is hidden and kept in the window while the game is in front (the game draws its own gold pointer in menus);
  Alt+Tab or the Insert menu gives it back.
- **Mouse side buttons:** the game's mouse has only left, right, middle and the wheel, so Back and Forward reach it as
  **F11** and **F12**; map them in the game's controls by pressing them.
- Insert, F1 and F8 stay the port's own keys. While the game has the keyboard, it no longer also works as a PS2
  controller (PS2Recomp patch 0068).
- **Off:** Insert > Controls > Keyboard and mouse: Off (the keyboard then works as a PS2 controller when no controller
  is plugged in: stop 55, W A S D left stick (walk), arrows right stick (camera / aim), I J K L the D-pad (I map,
  J / L items), F L3 (reset camera), R R3 (zoom), X / Space cross, C / Esc circle, Z square, V triangle, Q / E L1 / R1,
  Left / Right Shift L2 / R2, Enter Start, Tab Select. A stick key pushes the stick all the way. Any of them can be
  changed with a `settings.ini` line `key_<button>=<key>[,<key>]`, buttons `up down left right cross circle square
  triangle l1 r1 l2 r2 start select l3 r3 lstick_up ... rstick_right`, keys by name (`W`, `Space`, `Up`, `LShift`,
  `F5`, `KP0`, `none`, ...); `runtime/pad_keys.cpp`, PS2Recomp patch 0069; names as in PS2Recomp-Fixer's `dod.ini`). `settings.ini` `kbm=auto|off|on`, `PS2TK_KBM=auto|off|on`; `PS2TK_KBM_MOUSE_SPEED=<x>` multiplies
  the mouse movement on top of the game's sensitivity.
- Approved by the playtester in game, 2026-11-20. With 1vierock's HD texture pack the gold pointer had a faint box
  around it (from the pack's image); since stop 60 (2026-11-21) the port clears it at load (`patches/pcsx2gs/0010`).

## The in-game menu (Insert)

Since stop 49, **Insert** opens a menu over the game, in the settings window's look (maroon, coral, a gold frame on
the option in hand, Windows' Segoe UI, no game art). **The game freezes while it is open:** the picture holds, the
sound pauses, and nothing you press reaches the game; Insert or Esc (or Back to the game) closes it and the game goes
on where it stopped. It also works during movies. `runtime/pcsx2gs/ingame_menu.cpp`, drawn with `pcsx2gs.dll`'s ImGui
(`patches/pcsx2gs/0005`).

- **Tabs** (Q / E, Page Up / Page Down, or LB / RB): **Display** (fullscreen or window and **Vertical sync**, both
  changed at once since stop 66, screen, resolution), **Graphics** (widescreen, HD textures, save movies, **Depth of field** (Original, Off, or Custom with a blur strength) and **Glow**, changed at once, **Anti-aliasing**, **Sharpening** and **Field of view**, changed at once), **Sound** (stop 66: Volume 0-100 % and Mute; the sound
  pauses while the menu is open, so you hear it on closing), **Interface** (stats, compact mode, menu opacity), **Controls** (Keyboard and mouse: Auto / Off, and pictures of the controls, below).
- **Changes at once:** display, vertical sync, volume, widescreen 16:9 / 4:3, the stats, compact mode, menu opacity.
  **At the next start:** screen, resolution, HD textures (marked "restart to apply"). **Greyed with the reason**
  (stop 66, as Rogue Galaxy Recompiled does): Blur strength until Depth of field is Custom, Field of view in cutscenes
  at the game's own 73.5 degrees, Volume while muted. Everything is saved in `settings.ini`, as the settings
  window saves it.
- **Two layouts** (Compact mode): full screen, with a help box beside the options that explains the one in hand; or a
  panel at the left, so the game stays visible, with the help as a tooltip next to the option. The help follows the
  mouse while you use the mouse, and the keyboard / controller focus while you use those.
- **Menu opacity:** 20-100 % (65 % at first; 100 % is solid). Only the backgrounds fade; the text stays solid.
- **Restart the game** (starts it again with the saved settings, straight into the game) and **Quit the game**: each
  needs a second press.
- **Keys:** arrows move, Left / Right change, Enter / Space choose, Q / E switch tabs, mouse too. **Controller:** the
  **Home button** (PS, Xbox or Home; the game never reads it) opens and closes it (stop 54), D-pad or left stick,
  A / cross, the shoulder buttons (LB / RB, L1 / R1, L / R) switch tabs, B / circle or Start closes. The hint line at
  the top names the shoulder buttons of the controller in use. Xbox pads hide the Xbox button from the controller
  library the game uses, so the port also asks XInput for it (`XInputGetStateEx`, as SDL does); if it opens the
  Windows Game Bar too, that is Windows' "Open Game Bar using the Xbox button" setting.
- Esc no longer closes the whole game (raylib's default quit key; Esc is also Circle on the keyboard).
- **Keys outside the menu (stop 66):** **Alt+Enter** switches between borderless fullscreen and a window (kept in
  `settings.ini`; Enter does not reach the game while Alt is held, patch 0072), **F10** (or **Take a screenshot** in
  this menu) saves the picture as a PNG in `screenshots` next to the exe (a note shows for 2 s); the keyboard's F10
  no longer reaches the game's own keyboard. F11 and F12 stay the game's (the mouse's side buttons send them, stop
  52). No separate pause key: the playtester left pausing to the game.
- `PS2TK_MENU=off`: no menu.

**The Controls tab (stop 53)** shows the controls as pictures, each key and button labelled with what it does in the
game: with Keyboard and mouse on **Auto**, a whole keyboard with the game's default keys (W A S D move, Space jump,
Enter shoot, F magic, R reload, 1-4 weapons, ...) and the mouse beside it (left shoot, right melee, wheel switch
weapon, press the wheel for the main menu, side buttons F11 / F12 unset); with it **Off**, the keyboard as a PS2
controller; always, the controller plugged in (R1 shoot, L1 magic, cross jump, ...). The controller picture follows
the one plugged in: Xbox, PlayStation (DualShock 4), DualSense, Nintendo Switch Pro, or the PS2 pad when none is in
(found by raylib's name for it), each drawn from **Kenney's Input Prompts** silhouette with Kenney's button glyphs on
it and beside each action (the mouse's labels too). The port's own keys (Insert, F1, F8 when
F8 capture is on) are coral; keys the game does not use are faded. The pictures show the game's defaults, not keys
changed in its Options > Config. They are drawn with new drawing calls in the menu's UI table (version 5: shapes,
text, key caps, PNG images and filled polygons; `patches/pcsx2gs/0007`, `runtime/pcsx2gs/controls_diagram.cpp`); an
older `pcsx2gs.dll` shows the old text list. Stop 54: the controller's
shoulder buttons are its own Kenney glyphs (LB / LT, L1 / L2, L / ZL), fitted to the silhouette's size above its top
corners, each trigger upside down above its bumper (flat edge towards it) with Kenney's letters upright again
(`tools/kenney_flip_triggers.py` makes the six `*_flipped.png`); with Keyboard and mouse on Auto the tab suggests
setting Reload and Melee to F11 and F12 (the mouse's side buttons) in the game's Options > Config. The glyphs are in `assets/input-prompts/` (copied next to the exe as
`resources\input-prompts`); the silhouettes are point lists made from Kenney's SVGs by
`tools/kenney_controller_shapes.py` (`runtime/pcsx2gs/controller_shapes.h`).
The tab takes the whole width (no help box). With Keyboard and mouse **Off** it shows the keyboard-as-controller keys
of stop 55 (W A S D walk, arrows aim, I J K L the D-pad).
Approved by the playtester in game, 2026-11-20.

**Changing the controls (stop 56):** in the Controls tab, hover a key, a mouse button or a controller button (the
mouse, the arrow keys or the D-pad; a gold frame, and a gold ring on the controller's button), then click it or press
Enter / A: a drop-down lists what it can do. The choice goes straight into **the game's own settings** (its Options >
Config shows it, it goes onto the memory card when the game saves its settings, and a change made in the game's
Config shows in the tab). The game keeps them in three tables in its memory (controller 0x4DF840, keyboard 0x4DFA70,
mouse 0x4DFA08, found with a RAM dump and diff, `runtime/ram_dump.cpp`, `PS2TK_RAM_DUMP=<dir>` then Ctrl+F9) and in a
settings block it applies when, for example, a save is loaded; the port writes both (`runtime/game_controls.cpp`).
Rows above the pictures: **Controller layout** (Default, Modern shooter: R2 shoot, L2 zoom, R1 switch weapon, square
reload, circle crouch, R3 melee; Southpaw: the sticks swapped; Swap shoot and reload), **Keyboard and mouse layout**
(Default, Modern shooter: right mouse zoom, mouse Back melee, mouse Forward reload (R and F free), C crouch, G magic, Tab
main menu; Left-handed: I J K L move; Side buttons: Melee on mouse Back, Reload on Forward), **Sticks** (normal /
swapped) and **Zoom / scope** (toggle as the game does, or hold: letting go sends the game a second press). With
Keyboard and mouse Off the keys are the keyboard-as-controller's (kept in `settings.ini` `key_*` lines). This port's
own options (`runtime/pad_options.cpp`, `settings.ini` `pad_sticks=swapped`, `pad_zoom=hold`, PS2Recomp patch 0070):
the sticks, the zoom hold, and a DualSense's or DualShock 4's touchpad click as Select. Stop 59 added a round dead
zone for each stick (0-50 %, `pad_deadzone_left=N` / `pad_deadzone_right=N`; `PS2TK_DEADZONE_LOG=1` logs it). The hotspots and drop-down
are UI table version 6 (`patches/pcsx2gs/0008`). Approved by the playtester in game, 2026-11-20 ("our new control
scheme works"; Zoom held, the mouse wheel and the touchpad confirmed too). The save files carry their own copy of
the settings, so the newest layout (picked in the tab, or stored by the game's Config) is also kept in `settings.ini`
(`pad_game_tables=`, `pad_pending_*`) and put back whenever the game applies its settings; with the menu opened
during boot the tab edits a stand-in (the game's defaults or that layout) that goes in when the game has its
settings. The DualSense / DualShock 4 Select row shows the touchpad, drawn white from the silhouette's own touchpad
hole.

**The game's button prompts (stop 57):** every prompt the game draws (tutorial text, "skip", the item and map
icons, R1 / L1, START / SELECT, the sticks) is a cell of one HUD texture, and the game always draws the default
button (its tutorials say so). The port reads each cell as "the action this button does by default" and shows the
button, key or mouse button the player has for that action now, in the glyphs of the device used last: Kenney's
Xbox, PlayStation (DualShock 4 / DualSense) or Switch Pro glyphs, the drawn touchpad for Select on a DualSense or
DualShock 4, and for the keyboard and mouse Kenney's mouse glyphs or white key caps (W A S D for moving, the mouse
for aiming). The cells are drawn with GDI+ (`runtime/pcsx2gs/button_prompts.cpp`) into an overlay at 8 x the
texture's size and pasted by PCSX2's GS into the texture it uses, the game's own or an HD pack's
(`patches/pcsx2gs/0009`). The game itself has no keyboard glyphs, even with its USB keyboard. `PS2TK_PROMPTS=off`
keeps the game's own glyphs. A second button given to an action in the tab gets an entry of its own (the game reads
both; its Config shows the first instead of a blank), and leaving the game's Options > Config now keeps its layout
instead of the tab's older one. Approved by the playtester in game ("99% of the time"). Since stop 61 (2026-11-21, approved
in game) the "skip" prompt over the original story movies (IPU) does too: it comes from the movie player's own
texture ("circle skip" / "cross skip"), whose balls are redrawn the same way (`patches/pcsx2gs/0011`: one overlay per
texture), and during a movie the prompts follow a key or button press (the controller's name is not asked then, see
stop 58). Since stop 62 (2026-11-21, approved in game) the game's Config screen and the Controls tab mirror each
other both ways: the Config edits its own working copy of the settings (applied when it is left), and in the game's
menus the game hides most of its tables, so the tab now works on that copy while the Config is open and on the
hidden tables in menus. While the Config is open its glyphs show each button as itself (with the keyboard: the key of
the action that button is bound to; the page arrows Shift+Tab / Tab), and each action keeps its buttons in its first
entries, as the Config shows only those. Known: the opening movie bounces and flickers in about a third of runs or more
(playtest 2, and the playtester saw it in the test runs too), new to the playtester this stop; it also came with
the prompts off and with the GS DLL built without 0009, but the rest of this stop's port changes were not ruled
out (next session).

**Stats (F1):** F1 goes off -> compact -> detailed -> off (also in the menu, and `PS2TK_OSD=1` / `2`). Compact is a
thin dark banner centred across the top, in the layout of Steam's performance overlay: frames per second, frame time,
CPU use and sound gaps, values in bright green (amber when low). Detailed adds a second row (time played, GS wait,
VBlank lateness, readbacks, EE pacing and idle, syncV). A `pcsx2gs.dll` without patch 0005 falls back to the old box.

## Widescreen and display

**Defaults since stop 48 (the playtester's choice): widescreen on, borderless fullscreen at the main screen's size.**
Switches, until the settings GUI exists:

- `PS2TK_WIDESCREEN=on` (default; `off` for the original 4:3): true 16:9. The 3D view is widened (more at the left and right, nothing stretched) with the
  values of Gabominated's PCSX2 widescreen patch for this game, and the picture is shown at 16:9. The HUD and menus are
  drawn by the game for 4:3, so they come out a third wider, in the right places (as with PCSX2's patch). Movies stay
  4:3 with black bars at the sides: they are 4:3 pictures, so filling 16:9 would mean stretching or cropping.
- `PS2TK_RESOLUTION=1080p` / `1440p` / `4k` / `<width>x<height>`: the size of the picture (1920x1080, 2560x1440,
  3840x2160 with widescreen; 1440x1080, 1920x1440, 2880x2160 without) and, unless `PS2TK_GS_SCALE` is set, the GS
  scale that draws that much detail: 3 for 1080p, 4 for 1440p, 6 for 4K at 16:9 (5 at 4:3). A window larger than the
  screen is shrunk to fit; use fullscreen for it (4K on a 1440p screen = drawn at 4K detail, shown at 1440p).
  Fullscreen without it draws for the main screen's height (2560x1440 = GS scale 4).
- `PS2TK_DISPLAY=borderless` (default) / `window` / `exclusive`: fullscreen on the window's monitor (one line taller
  than the screen, so the driver does not flip the game's own OpenGL window over the picture: stop 48). `exclusive`
  asks for DXGI exclusive fullscreen (PS2Recomp-Fixer's option), but Windows refuses it for the GS's child window, so
  it ends up the same as borderless. Tried in stop 48: borderless 1440p and 4K (GS scale 6, 60 fields/s), switching
  away and back.

**HD movies and widescreen:** a movie is drawn into the game's 640x448 picture at the GS scale and shown 4:3 inside
the 16:9 screen, so it fills the screen's height. Upscale movies to the GS scale's size: 1920x1344 for 1080p (scale 3),
2560x1792 for 1440p (scale 4), 3840x2688 for 4K (scale 6). Larger files are scaled down to that size.

How it works: `runtime/widescreen.cpp` (writes the patch's 1.5733 at every vertical blank, as PCSX2's patch engine
does; since stop 67 the angle is not forced to 90 but each angle the game sets is widened for 16:9 as the patch
widens 73.5 into 90, so the Field of view setting, aiming and the scope keep working; and puts a copy of the game function at 0x40C570 with its two changed instructions in the function
table), `runtime/pcsx2gs/` (`PS2TK_RESOLUTION`, `PS2TK_DISPLAY`, the picture's 4:3/16:9 shape in step with the frames).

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
| `runtime/` | Our C++ glue between PS2Recomp's runtime and the PCSX2 parts (VU, GS, IPU), plus the ISO reader, code-overlay swapping, game fixes, profiler and stall watchdog. Most runtime changes are patches to PS2Recomp instead (`patches/ps2recomp/`) |
| `external/kzvu/`, `external/kzipu/` | PCSX2's VU and IPU code packaged as libraries (from KillzoneRecomp), built by `scripts/fetch_pcsx2.ps1` |
| `patches/ps2recomp/` | Our changes to PS2Recomp, applied in order at configure time |
| `patches/pcsx2gs/` | Our fixes to PCSX2's GS (from PS2Recomp-Fixer), applied by `scripts/fetch_pcsx2gs.ps1` |
| `assets/input-prompts/` | Kenney's Input Prompts glyphs (CC0) for the in-game menu's Controls tab, copied next to the exe |
| `installer/` | The installer script (Inno Setup 6: `iscc installer\doc-recomp.iss` makes `out\installer\DoC-Recomp-Setup-<version>.exe`), its licence page and `THIRD_PARTY.txt`; `scripts/make_payload.ps1` fills `installer/payload/` (git-ignored) with what it installs, `scripts/build_from_payload.ps1` checks a payload by building from it with llvm-mingw |
| `docs/` | Notes and roadmap |
| `game/` | Your extracted disc files (ignored by git) |
| `generated/` | Recompiler output (ignored by git) |

## Installing (players)

Run `DoC-Recomp-Setup-<version>.exe` (from the release page once there is one; for now the playtester builds it:
`scripts\make_payload.ps1`, then `iscc installer\doc-recomp.iss`). It installs for your user only, into
`%LOCALAPPDATA%\Programs\DoC Recomp` by default, with no admin rights; the setup is not signed, so Windows
SmartScreen may warn ("More info", then "Run anyway"). Pick your disc image on its page; at the end the launcher builds
the game from it (a few minutes, the build tools are downloaded) and starts it. Saves (`cache\mc0`), `settings.ini`,
texture packs and HD movies live in that folder; a newer setup installed over it rebuilds the game and keeps them, and
the uninstaller asks before deleting them. `DoC Recomp.exe --add-to-steam` / `--remove-from-steam` add or remove the
Steam shortcut (Steam is closed and started again if it is open).

## Getting started (Windows)

Needs Git, CMake, Python 3 and Visual Studio (or Build Tools) with the
"Desktop development with C++" workload, all on PATH.

```powershell
git clone --recurse-submodules https://github.com/steviebunn08-sudo/doc-recomp.git
cd doc-recomp
powershell -ExecutionPolicy Bypass -File scripts\setup_windows.ps1 -Iso "C:\path\to\Dirge of Cerberus - Final Fantasy VII (USA).iso"
```

`setup_windows.ps1` does everything, in seven steps:

1. checks for Git, CMake, Python and the Visual Studio C++ tools;
2. fetches PS2Recomp at its pinned commit and applies our patches (see below);
3. fetches and builds the three PCSX2 parts the game uses by default:
   - `scripts/fetch_pcsx2.ps1`: PCSX2's source at commit `646df006a4`, built into kzvu (VU0/VU1 on PCSX2's
     microVU, checked by its own test) and kzipu (the movie decoder);
   - `scripts/fetch_pcsx2gs.ps1`: [PS2Recomp-Fixer](https://github.com/w1284603830/PS2Recomp-Fixer) at commit
     `cc3b5e1`, whose subset of PCSX2 is built into `pcsx2gs.dll` (PCSX2's hardware GS, the renderer) with our fixes from `patches/pcsx2gs/` applied;
4. builds the recompiler;
5. copies the executable out of your ISO into `game/`;
6. recompiles it into `generated/` and the code overlays on the disc into `generated_overlays/`;
7. builds `doc_recomp.exe` and puts `pcsx2gs.dll` and the DLLs it needs next to it.

It is safe to run again. Everything it downloads goes into git-ignored folders (`external/PS2Recomp`, `out\`), and
nothing from your disc leaves your PC. A finished install takes about 3 GB besides your ISO.

Tested from a fresh clone in a new folder on 2026-11-07 (the playtester's PC, Windows 11, Visual Studio 2026 Build
Tools): all seven steps ran unattended in about 30 minutes, and the game reached its title menu on PCSX2's GS. It
has not yet been tried on another PC. kzipu is built for CPUs with AVX2
(most PCs from 2013 on).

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

Set these environment variables before running. Unset, each one leaves the game as it normally runs; the rows
say what the default is where there is one.

| Variable | What it does |
|---|---|
| `PS2TK_TRACE_CALLS=24fc40,444f40` | Log every call/jump to these guest addresses with caller, return address, `a0`–`a3` and `sp` |
| `PS2TK_TRACE_LIMIT=200` | Max lines per traced address (default 200) |
| `PS2TK_TRACE_FROM=<hex call sites>` | Log every call made from those addresses with its target (for `jalr` through vtables); shares `PS2TK_TRACE_LIMIT` |
| `PS2TK_TRACE_PEEK=78>30:4f,4:1x` | With `PS2TK_TRACE_CALLS`: also print guest memory reached from `a0` (offsets joined by `>` are followed as pointers, then `<count>f` floats or `<count>x` hex words) |
| `PS2TK_TRACE_IOP_IMPORTS=3000` | Log the first N IOP import calls with arguments and return address |
| `PS2TK_TRACE_IOP_FILTER=<library>` | With `PS2TK_TRACE_IOP_IMPORTS`: only that library's calls (e.g. `modload`), so tracing doesn't slow the game |
| `PS2TK_DUMP_IRX=C:\some\dir` | Save every IOP module the game loads from IOP RAM, and every block an IOP module pulls from EE memory |
| `PS2TK_THREAD_DUMP=10` | Print every game thread's state every 10 s, stalled or not (the stall watchdog alone stays silent while a thread spins). `PS2TK_THREAD_DUMP_PEEK=ac0090:12/ac1b40:9` adds guest memory words (hex address:count) to each dump |
| `PS2TK_WATCH_WORD=4faf50` | Log each change of one guest word, with the branches around it (finds who writes a value) |
| `PS2TK_GS=soft` | Draw with the runtime's software GS instead of PCSX2's hardware GS (which is the default whenever `pcsx2gs.dll` sits next to the exe) |
| `PS2TK_GS_THREADS=8` | Software GS only: worker threads for large sprite and triangle draws (0 = draw serially) |
| `PS2TK_GS_THREAD=0` | Software GS only: draw on the game thread instead of its own thread (for comparison) |
| `PS2TK_GS_SCALE=4` | PCSX2 GS internal resolution, 1-8 (default 4, or what `PS2TK_RESOLUTION` asks for) |
| `PS2TK_WIDESCREEN=off` | Original 4:3 picture; true 16:9 is the default since stop 48 (see "Widescreen and display") |
| `PS2TK_RESOLUTION=1080p` | Picture size `1080p` / `1440p` / `4k` / `<w>x<h>`, and the GS scale to match (stop 47) |
| `PS2TK_LAUNCHER=off` | No settings window before the game (scripted runs); `on` shows it even when turned off |
| `PS2TK_MENU=off` | No in-game menu on Insert (stop 49) |
| `PS2TK_OSD=1` | Stats banner at start: `1` compact, `2` detailed (F1 switches while playing) |
| `PS2TK_MONITOR=2` | The screen to play on (as the settings window lists them, or `\\.\DISPLAYn`) |
| `PS2TK_DISPLAY=window` | `borderless` fullscreen (default since stop 48), `window` or `exclusive` (= borderless) |
| `PS2TK_GS_VSYNC=1` | PCSX2 GS vsync: 0 off, 1 on (default), 2 mailbox ("Fast"). Stop 66: `settings.ini` `vsync=off\|on\|fast`, the settings window and Insert > Display (live, patch `pcsx2gs/0015`) |
| `PS2TK_VOLUME=100` | Stop 66: the game's volume, 0-100 % (squared, so 50 % is about -12 dB); `PS2TK_MUTE=1` mutes. `settings.ini` `volume=`, `mute=`; the settings window's Sound row and Insert > Sound (live) |
| `PS2TK_KEY_LOG=1` | Stop 66 (tests): logs the key code of each key that goes down while the game window is in front (only then), to see what a keyboard really sends |
| `PS2TK_LAST_RUN_LOG=off` | Stop 66: don't write `last-run.log` (and keep the one before as `last-run.prev.log`) next to the exe. It is only written when stderr is not already a file or pipe (the test scripts keep their own logs) |
| `PS2TK_REPLAY=off` | Stop 68: don't keep the bug-report replay (the last 5 s of small pictures in memory; settings.ini `replay=0`, Insert > Interface "Keep a replay for bug reports"). On by default: F7 or Insert > "Save the last 5 seconds" writes them into `reports\DoC_<date>_<time>\capture` |
| `PS2TK_REPLAY_TEST_SAVE=<field>` | Stop 68 (tests): saves the replay at that field, as F7 would |
| `PS2TK_GPU_SYNC=off` | Stop 69: PCSX2's GS no longer waits for the graphics card after each picture (patch 0017); the boot logos can then jump a line now and then |
| `PS2TK_GS_TEXTURE_DUMP=1` | Stop 65: save every texture drawn (PCSX2's texture dump) into `<the pack's folder, or textures\SLUS-21419 next to the exe>\dumps` (`texture_dump` in `settings.ini`; see "HD textures") |
| `PS2TK_GS_TEXTURES=<folder>` | PCSX2 GS: load an HD texture pack in PCSX2's layout (the pack's `SLUS-21419` folder, e.g. PCSX2's `Documents\PCSX2\textures\SLUS-21419`). Tested in stop 46 with 1vierock's 4K pack: loads, 60 fields/s. The whole pack is read into memory at start (about 4.5 GB for that pack) |
| `PS2TK_PACK_ALPHA_FIX=0` | PCSX2 GS: keep an HD pack's faint alpha in the two UI atlases (gold menu pointer, HUD icons). By default it is cleared at load (stop 60), which removes the faint box around them; the pack's files are never changed |
| `PS2TK_HD_MOVIE_DUMP=<folder>` | Save every movie that plays (picture and sound) as `<folder>\movie_NN_original.mkv` (lossless FFV1, 640x448 shown 4:3, 29.97 pictures/s, 48 kHz PCM; about 400 MB a minute). A movie cut short by closing the game stays `.part`. Subtitles are not in the file |
| `PS2TK_MOVIE_SUBS=off` | Subtitles over movies as before stop 50 (each half's own subtitle is not drawn again with its new picture). |
| `PS2TK_HD_MOVIE_LOG=1/2`, `PS2TK_HD_MOVIE_HEX=<n>` | Tests: log what each movie field holds; `2` also dumps overlay packets in hex, up to `<n>` per movie (default 6; a large dump slows the game). |
| `PS2TK_HD_MOVIES=<folder>` | Where HD movies are looked for (default `movies_hd` next to the exe): `movie_NN.mkv/.mp4/.mov/.webm/.avi` replaces movie NN. `off` = never. Without a file nothing changes |
| `PS2TK_MOVIE_WHOLE=off` | Original movies: weave two pictures together on every other field again, as before stop 46 (comparisons) |
| `PS2TK_HD_MOVIE_LOG=1` | One line per field while a movie plays: what the movie player draws (tests) |
| `PS2TK_GS_BUILTIN=1` | Keep the software GS drawing alongside PCSX2's (slow; for comparisons) |
| `PS2TK_GS_SNAPSHOT=30,60` | Save PCSX2's picture as `gs_<s>.bmp` at those seconds after start (taken from the game's main loop, so none are taken while a movie plays) |
| `PS2TK_GS_OPTIONS=<key=value;...>` | Extra settings for PCSX2's GS, added after the port's own (tests), e.g. its draw dumps: `dump_dir=<folder>;dump_field=<n>;dump_info=1` |
| `PS2TK_GS_SNAPSHOT_EVERY=<folder>:<n>` | Save PCSX2's picture as `<folder>/f_<field>.bmp` every n fields, movies included (tests; use with `PS2TK_GS_SCALE=1` to keep the files small) |
| `PS2TK_GS_LINECAP=<s>:<folder>` | Once, at that second: the bridge's line capture into the folder (30 fields of snapshots, the draw table and PCSX2's dump of the draws) |
| `PS2TK_MOVIES=off` | Skip the movies (the game's movie call runs the title's code instead). Scripted runs use it for the old timing, title at about 28 s. Only tried at the opening movie |
| `PS2TK_IPU=off` | Don't attach PCSX2's IPU (kzipu): no movie decoding (for comparisons) |
| `PS2TK_LOGO_FIX=off` | Leave out the boot-logo fix in `runtime/game_fixes.cpp` (the SQUARE ENIX logo then stays black) |
| `PS2TK_AUDIO=off` | No sound through the speakers (for scripted tests); sound is on otherwise. The SPU2 still runs, so timing is unchanged |
| `PS2TK_AUDIO_DUMP=<file>` | Also write the SPU2's output as raw 48 kHz 16-bit stereo PCM (for tests) |
| `PS2TK_SPU2_VOICE_LOG=1` | Log every SPU2 key on (registers; end flags 1 = the sample stops, 3 = it repeats) and key off, and each voice that keeps repeating since its key on (patch 0073; for a sound that loops) |
| `PS2TK_SPU2_STREAM_LOG=1` | Once a second per SPU2 core: how much of the AutoDMA stream (music, movie sound) replays sound already played and how far back (under ~64 pulls: the ring buffer came round, the feeder fell behind; long: the same song again), and the blocks the driver queued (patch 0073) |
| `PS2TK_AUDIO_MUTE=1`, `PS2TK_AUDIO_SPK_DUMP=<file>`, `PS2TK_AUDIO_LOG=1` | Test the speaker path silently: volume 0, write what the speakers get as raw PCM, report gaps and stretching every 5 s. The dumps cost about 5 fields/s in a heavy scene |
| `PS2TK_IOP_CLOCK=delta` | The SPU2 follows the IOP's own time again, as before patch 0064 (comparisons; movie sound then repeats words). `PS2TK_IOP_CLOCK_LOG=1` reports every 10 s how far the IOP's time is ahead of the EE's |
| `PS2TK_MOVIE_AUDIO_LOG=1` | Log each time the movie player hands sound to the IOP (`runtime/movie_audio_diag.cpp`); `tools/audio_repeats.cpp` finds repeated sound in a `PS2TK_AUDIO_DUMP` file |
| `PS2TK_VU1=builtin` / `PS2TK_VU0=builtin` | Use PS2Recomp's VU interpreter instead of PCSX2's microVU (slow; for comparisons) |
| `PS2TK_VU1_TRACE=<file>:<s>:<n>` | From that second, record the next n VU1 runs (code once, VU1 memory before each run, XGKICK packets) |
| `PS2TK_VIF1_LOG=<file>:<s>:<n>` | From that second, write the next n VIF1 codes as text, with the registers an UNPACK reads and its first source bytes |
| `PS2TK_IOP_IDLE_FASTPATH=0` | Turn off the IOP idle fast path (for comparisons) |
| `PS2TK_EE_BATCH=2048` | EE cycles handed to the EE timers and the IOP at a time (default 2048; for tests) |
| `PS2TK_IOP_THREAD=off` | Run the IOP and SPU2 on the game thread again, as before stop 38. Since stop 39 (patch 0060, the playtester's choice) they run on their own thread by default (patch 0059), which takes heavy fights to 60 fields/s. Known: on 2026-11-07 one run with the thread did not load the menu after the opening movie; it never happened again and the cause is not known. If it does, this switch is the way back. `PS2TK_IOP_THREAD_STATS=1` prints the thread's statistics |
| `PS2TK_EE_PACING=now` | Old EE pacing (alarms, DelayThread and timer waits from "now") instead of one timeline (for comparisons) |
| `PS2TK_VIF_FASTPATH=0` / `=verify` | VIF1 UNPACK without the fast path / with both paths compared on every UNPACK (tests) |
| `PS2TK_GS_STATS=1` | Every 5 s: presents/s, where the game thread waited (GS worker, EE pacing, EE idle, own GS sync), VBlank lateness, readbacks |
| `PS2TK_PAD_SCRIPT=200:down,203:cross,210:ly-:3` | Press pad buttons that many seconds after start (each held 0.15 s, or the third field's seconds); sticks: `lx-` `lx+` `ly-` `ly+` `rx-` `rx+` `ry-` `ry+` push one fully (`ly-` = left stick up) |
| `PS2TK_PAD_LOG=1` | Once a second, list every gamepad the PC sees with its name, axes and pressed buttons (#0 is the one the game gets) |
| `PS2TK_MC_LOG=1` | Print every memory card call (caller, path, result) to stderr |
| `PS2TK_COVERAGE=1` / `PS2TK_COVERAGE_AT=60,70` | Count guest call targets; F9 writes the counts to `coverage_<n>.txt`, F10 writes guest RAM to `ram_<n>.bin`, and `PS2TK_COVERAGE_AT` takes both at those seconds after the first guest call, so a minimised run needs no key presses |
| `PS2TK_PROFILE=200,30` | Sample the game thread from 200 s for 30 s into `profile.txt`; name the hot functions with `python -I tools/profile_report.py profile.txt doc_recomp.map`. `PS2TK_PROFILE_THREAD=PCSX2GS` samples the PCSX2 GS worker instead |

**`DOD_*` switches.** These come with code carried from
[PS2Recomp-Fixer](https://github.com/w1284603830/PS2Recomp-Fixer): the PCSX2 GS bridge in `runtime/pcsx2gs` and the
SPU2 core in patch 0040. **"DoD" there is Fixer's own reference game, *Shin Onimusha: Dawn of Dreams*, not Dirge of
Cerberus**; the names were kept so the code stays easy to compare with Fixer's. The field-offset fix is off by
default since stop 37; the story-movie cadence is still on by default: see the notes under the table.

| Variable | What it does |
|---|---|
| `DOD_FPS=1` | Every 300 fields: fields/s, and the game's frame rate counted as display-buffer flips. The frame-rate figures in the notes come from it. In gameplay the flip count reads 0.0, because the game doesn't flip display buffers there; the "EE clock" figure always reads 0.0 here (this port doesn't feed Fixer's counter) |
| `DOD_GS_FIELD_OFFSET=fix` | Turn **on** the field-offset fix, which is **off by default** since stop 37 (`keep`, the default, sends the stream as it is): it takes a half-line offset out of every second field's 3D in the copy of the stream PCSX2's GS gets (written for Dawn of Dreams; see the note below) |
| `DOD_GS_FIELD_LOG=<n>` | Log the first n offsets the field-offset fix changes (only with `DOD_GS_FIELD_OFFSET=fix`) |
| `DOD_GS_FIELD_INVERT=1` | Give PCSX2's GS the other field than the game sees (to check field order) |
| `DOD_CG_CADENCE=keep` | Turn off Fixer's story-movie frame cadence (on by default; its trigger is never called in this port) |
| `DOD_CG_GS_TRACE=<field>:<count>` | Trace that cadence code's uploads |
| `DOD_GS_THREAD=0` | Run PCSX2's GS on the game thread instead of its own (for comparisons) |
| `DOD_GS_CACHE_DIR=<folder>` | Use another shader cache folder (so test runs side by side don't share one) |
| `DOD_GS_CAPTURE=<file>:<field>:<fields>` | Record everything the GS gets for those fields (path, bytes, data) |
| `DOD_PCSX2_FIELDS=<dir>:<field>:<count>` | Save each of those fields as a BMP, with its display registers on stderr |
| `DOD_PCSX2_REGLOG=1` | Every 120 fields: the display registers |
| `DOD_PERF=1` | Log every GS operation that takes 10 ms or more |
| `DOD_PARTICLE_EDGES=0` | Only labels line-capture output here; nothing in this port reads it otherwise |
| `DOD_IPU_REPORT=1` | Does nothing in this port: it calls Fixer's IPU report, which this port stubs (movies use kzipu, with `PS2TK_IPU`) |
| `DOD_SPU2_REVERB=0` | SPU2 without reverb (on by default; for A/B tests) |
| `DOD_SPU2_STEMS=<file>` | Write the SPU2 output split into stems (raw 6-channel 16-bit 48 kHz); found stop 35's noise |
| `DOD_SPU2_REVERB_STEMS=<file>`, `DOD_SPU2_REVERB_CORE=0` | Write one core's reverb input and return (raw 4-channel 16-bit 48 kHz), core 1 by default or core 0 |
| `DOD_SPU2_TRACE=1` | Print the first AutoDMA and routing events |
| `DOD_ADMA_WATCH=1`, `DOD_ADMA_WATCH_PC=<lo>:<hi>` | Track which code last wrote each sound-buffer halfword before AutoDMA pulled it (slow) |
| `DOD_IO_CENSUS=<name>` | Count IOP hardware register accesses and write them to `<name>.iop.csv` |

The **field-offset fix** is **off by default since stop 37** (2026-11-07, with the playtester's OK). Fixer wrote it
for Dawn of Dreams, whose fields are rendered half a line apart. **Dirge does not draw its fields that way**: from
boot to the end of the chapter 1 final boss it never changed a single command (`DOD_GS_FIELD_LOG=40` logged none,
stop 36), but it still read every packet on the game thread. With it off, the Dragonfly GL fight's median went from
54.5-54.7 to 55.4-56.5 fields/s (two scripted runs each). Fixer's code is still in the file; `DOD_GS_FIELD_OFFSET=fix`
turns it back on. Open item: the **story-movie cadence** code still runs its stream scan on every packet, though only
Dawn of Dreams' movie hook starts it.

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
  `sceSifGetOtherData`. It logs one line per module it loads or starts, and
  failures; the always-on traces of the first modload/ioman/sysmem/RPC calls
  were taken out on 2026-11-07. `PS2TK_TRACE_IOP_IMPORTS=<n>` traces IOP
  imports and `PS2TK_DUMP_IRX=<dir>` saves loaded modules and transferred blocks.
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
  **She39**). `scripts/fetch_pcsx2.ps1` (run by the setup) fetches PCSX2's source at
  a pinned commit and builds kzvu; without it the port keeps the old VU1
  interpreter. `PS2TK_VU1=builtin` switches back for comparison.
- `0035-external-gs-hooks.patch`, `0036-external-gs-picture.patch`, `0037-external-gs-exclusive.patch`
  plus `runtime/pcsx2gs`: **PCSX2's hardware GS**, the default renderer. 0035 (ours) lets the port hand the raw
  graphics stream, vsync and GS reset to another GS; 0036 sends the display-library register writes there too
  (SMODE1 values from PS2Recomp-Fixer by **She39**), which made the picture appear; 0037 stops our software GS
  drawing while PCSX2's presents (after Fixer's design; menu 8-18 to 38-54 fields/s at the time). The bridge in
  `runtime/pcsx2gs` is copied from PS2Recomp-Fixer, which adapted it from
  [urban-reign-recomp](https://github.com/thiagordsfx/urban-reign-recomp) by **thiagordsfx**; `pcsx2gs.dll` is
  built from Fixer's subset of PCSX2 (commit `2954ebe`).
- `0038-upstream-pr308-spu2.patch`: upstream
  [PR #308](https://github.com/ran-j/PS2Recomp/pull/308) by **VariableDeclared**, carried: the SPU2 sound chip
  emulated in the IOP (voices, sound RAM, DMA, interrupts), 48 kHz output.
- `0039-audio-dump.patch` (ours): `PS2TK_AUDIO_DUMP=<file>` writes the SPU2 output as raw PCM for tests.
- `0040-spu2-autodma-fixer.patch`: PS2Recomp-Fixer's SPU2 core by **She39** on top of #308 (reverb and resampling
  after PCSX2's SPU2): AutoDMA streaming, reverb, Gaussian interpolation, voice-end fixes. The game's music and
  movie sound stream through AutoDMA.
- `0041-iop-idle-fastpath.patch` (after Fixer's `idleUntil`): while every IOP thread sleeps, the IOP just counts
  cycles instead of rescanning its threads (IOP idle loop ~34% to ~7% of the game thread).
- `0042-vu0-micro-hook.patch` (ours): VU0 micro programs run on PCSX2's microVU0 through kzvu.
- `0043-audio-speakers-opt-in.patch` (ours): speakers off unless asked; reversed by 0058.
- `0044-ee-cycle-batching.patch` (ours): EE timers and the IOP get elapsed cycles in batches
  (`PS2TK_EE_BATCH`), never past the next timer interrupt.
- `0045-pad-triggers-and-log.patch` (ours): analog LT/RT count as L2/R2, sticks rounded so rest reads centre,
  `PS2TK_PAD_LOG=1`.
- `0046-vif-unpack-fastpath.patch` (ours): a verified fast path for the common VIF1 UNPACK cases
  (`PS2TK_VIF_FASTPATH`).
- `0047-ee-timeline-pacing.patch` (ours): every EE wait is paced on one timeline, so overruns are made up (the
  steady 60).
- `0048-fpu-vu0-mmi-semantics.patch`: PS2Recomp-Fixer's FPU / VU0 / MMI maths fixes by **She39**, which carry
  upstream PRs [#318](https://github.com/ran-j/PS2Recomp/pull/318) and
  [#321](https://github.com/ran-j/PS2Recomp/pull/321) by **abilliontokens**,
  [#357](https://github.com/ran-j/PS2Recomp/pull/357) by **kswilliames** and two KillzoneRecomp fixes. Among them
  the `sqrt.s` operand fix that made the gameplay controls work. Changes the recompiler.
- `0049-pad-script-sticks.patch` (ours): hold times and stick directions for `PS2TK_PAD_SCRIPT`.
- `0050-vif0-unpack-mscal-diagnostics.patch` (ours): VIF0 UNPACK handles every format and no longer ends packets
  at MSCAL/MSCNT, so the game's collision data reaches VU0 (ladders, stop 29); adds `PS2TK_COVERAGE`,
  `PS2TK_TRACE_PEEK`, `PS2TK_TRACE_FROM`.
- `0051-vif1-unpack-cl0-fill.patch` (ours): VIF1 UNPACK with CL=0 still writes its fill values (rainbow
  soldiers, stop 30); adds `PS2TK_VIF1_LOG`.
- `0052-memory-card-trace-create-mode.patch`: `PS2TK_MC_LOG=1` (ours, idea from Fixer's card trace) and
  Fixer's fix that makes create-only card opens writable.
- `0053-coverage-timed-dumps.patch` (ours): `PS2TK_COVERAGE_AT` takes the call-count and RAM dumps at set
  seconds.
- `0054-guest-entry-hook.patch` (ours): calls the port when guest code branches to a chosen address; the port
  swaps in the recompiled code overlays with it (`runtime/overlay_swap.cpp`, the final boss, stop 33).
- `0055-movies-ipu-iop-modules.patch` (ours, carrying upstream PR #411 by
  0xLeathery) plus `runtime/kzipu_ipu.cpp` and `external/kzipu`: **movies**, on
  PCSX2's IPU through kzipu (KillzoneRecomp by drakolordx7). `scripts/fetch_pcsx2.ps1`
  builds it too; without `out/kzipu/Release/kzipu.lib` the port has no movies.
- `0056-swapdbuff-clear-game-fixes-hook.patch` (ours): `sceGsSwapDBuff` sends the
  clear packet it was skipping, and the runner calls the port's
  `ps2tkGameFixesInstall` (`runtime/game_fixes.cpp`, the boot logo).
- `0057-mmi-hilo-variable-shifts.patch` (ours, after PCSX2's `MMI.cpp`): the recompiler's MMI
  HI/LO and variable-shift instructions were wrong, which turned the game's ATRAC3 music into
  noise. Upstream [PR #322](https://github.com/ran-j/PS2Recomp/pull/322) (abilliontokens) and
  [issue #397](https://github.com/ran-j/PS2Recomp/issues/397) (dean-k-pearce) describe the same defects.
- `0058-audio-time-stretch-default-on.patch` (ours): the speaker stream stretches at the same
  pitch when the game runs below full speed, and sound is on by default. The method (WSOLA) is
  SoundTouch's, which PCSX2 uses; no code was taken from it.
- `0059-iop-thread.patch` (from PS2Recomp-Fixer by She39, which credits KillzoneRecomp patch
  0015 by drakolordx7; the catch-up is ours): the IOP and SPU2 on their own host thread.
- `0060-iop-thread-default-on.patch` (ours): that thread on by default; `PS2TK_IOP_THREAD=off`
  turns it off.
- `0061-osd-frame-counters.patch` (ours): counters for the stats box.
- `0062-iop-heap-reuse-freed.patch` (ours): the IOP heap reuses freed memory (no hang after a movie).
- `0063-gs-resetgraph-resets-gs.patch` (ours): `sceGsResetGraph(0, ...)` resets the GS as on a PS2, so the movie
  player's subtitles and pause screen are drawn on screen; it also stops writing the display registers to the wrong
  GS registers.
- `0064-spu2-follows-ee-clock.patch` (ours): the SPU2 plays at the EE's clock instead of the IOP's own time, which
  gains on the EE's during movies; movie sound no longer runs dry and repeats words.
- `0065-clock-diagnostics.patch` (ours, stop 45): diagnostics only, nothing changes by default. Per-field clock counters
  and an EE RPC log for the F8 capture (`PS2TK_FIELD_KEY`), and the test switch `PS2TK_IOP_VBLANK_SYNC=on` (the IOP
  catches up with the EE at each VBlank).
- `0066-adma-madr-moves.patch` (ours, stop 45): the IOP's sound DMA address moves while the SPU2 reads a streamed-sound
  block, as on hardware, so the game feeds its sound stream evenly (it fed eight 4 KB chunks at once every ~10 frames).
  `PS2TK_ADMA_MADR=off` = old behaviour. Also logs RPC replies in the F8 capture.
- `0067-spu2-output-tap.patch` (ours, stop 46): a hook on the SPU2's output (`g_ps2tkPcmTap`), null by default; HD
  movies use it to save each movie's sound with its pictures.
- `0068-pad-keyboard-off.patch` (ours, stop 52): `g_ps2PadKeyboardOff`, so the keyboard is not also the PS2
  controller while the game has it as its own USB keyboard.
- `0069-pad-keyboard-map.patch` (ours, stop 55): the keyboard-as-controller keys become a table the port sets
  (`ps2PadSetKeyboardMap`), with L3 / R3 and keys for both sticks (full push while held, opposite keys cancel); the
  defaults are the old layout without stick keys. Stick keys idea from PS2Recomp-Fixer by **She39** (`key_lstick_*`).
- `0070-pad-filter.patch` (ours, stop 56): `ps2PadSetFilter`, a port's last word on each pad read (buttons and
  sticks); DoC uses it for swapped sticks, the touchpad as Select and Zoom held instead of toggled.
- `0071-ee-present-backlog.patch` (ours, stop 58): after a GS hitch the EE caught up with fields back to back, filled
  the GS queues and stayed 10-90 ms behind its timeline at the display's rate (the opening movie bounced). Per
  60-field window, fields late while waiting on full GS queues at full rate make the timeline wait the lag out once.
  `PS2TK_EE_BACKLOG=off` turns it off, `PS2TK_EE_BACKLOG_LOG=1` logs each window.
- `0072-pad-alt-enter.patch` (ours, stop 66): in the pad's keyboard map Enter is not a game key while Alt is held, so
  Alt+Enter (the port's fullscreen switch) does not also press Start.
- `0073-spu2-loop-logs.patch` (ours, stop 73): `PS2TK_SPU2_VOICE_LOG` and `PS2TK_SPU2_STREAM_LOG`, SPU2 logs for
  sound that loops (key on / off per voice; replays in the AutoDMA stream). Off by default.
- `0074-ffmpeg-local-package.patch` (ours, stop 75): `-DFFMPEG_PREBUILT_URL=<local .zip>` replaces the FFmpeg
  package download, so the release payload builds without the network. Unset, nothing changes.

The numbering follows `ps2-recomp-toolkit`, whose 0003 is the stall watchdog;
here the watchdog lives in `runtime/` instead.

## Credits

Built on [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j and
contributors. Patch 0010 is Lautreck's upstream PR #372, patch 0011 is
0xLeathery's PR #413, patch 0014 is yanm1103's PR #311, patch 0016 is drakolordx7's PR #270, patches 0018 and 0019 are abilliontokens' PRs #336/#331 and #344, patches 0023 and 0024 are Lautreck's PRs #377 and #373, patch 0026 is danfreitas97's PR #363, patch 0027 is abilliontokens' PR #320, patches 0028, 0029 and 0032 are VariableDeclared's PRs #292, #306 and #293, patch 0031 is abilliontokens' PR #316, patch 0033 carries fixes from gothamor's gta-vcs-recomp, VU1 runs PCSX2's microVU through kzvu (KillzoneRecomp) as wired in She39's PS2Recomp-Fixer, and patch 0009 follows abilliontokens' PR #342; other upstream contributors found some of the same
bugs independently.

From patch 0035 on: the PCSX2 GS bridge (`runtime/pcsx2gs`, patches 0035-0037) is She39's from PS2Recomp-Fixer,
adapted there from thiagordsfx's urban-reign-recomp, and `pcsx2gs.dll` is built from Fixer's subset of PCSX2 commit
`2954ebe`; patch 0038 is VariableDeclared's PR #308; patch 0040's SPU2 core, patch 0041's idea, patch 0048's maths
fixes and patch 0052's card fix are She39's from PS2Recomp-Fixer (0048 carries abilliontokens' PRs #318 and #321,
kswilliames' PR #357 and two KillzoneRecomp fixes); movies run on PCSX2's IPU through kzipu by drakolordx7
(KillzoneRecomp), and patch 0055 carries 0xLeathery's PR #411; patch 0057 follows PCSX2's `MMI.cpp`; patch 0058 uses
SoundTouch's time-stretch method (no code). PCSX2 is by the PCSX2 team. HD movies (stop 46) follow the idea of
She39's HD CG replacement in PS2Recomp-Fixer (replace the picture before the subtitles are drawn) and save and play
movies with FFmpeg's libraries (FFV1, Matroska). The HD texture pack tested is 1vierock's "Dirge of Cerberus HD"
([creator's page](https://sites.google.com/view/vierockretrohd/ps2/ff7-dirge)); it is not part of this port.
Widescreen (stop 47) uses the values of Gabominated's PCSX2 widescreen patch for SLUS-21419, shipped in PCSX2's patch
collection ([PCSX2/pcsx2_patches](https://github.com/PCSX2/pcsx2_patches), `patches/SLUS-21419_44A5FA15.pnach`);
exclusive fullscreen is PS2Recomp-Fixer's option in `pcsx2gs.dll`. Anti-aliasing and sharpening (stop 63) are PCSX2's FXAA
(Timothy Lottes' FXAA 3.11, as shipped in PCSX2) and AMD FidelityFX CAS (MIT, as shipped in PCSX2), unchanged. The in-game menu (stop 49) builds on
PS2Recomp-Fixer's in-game menu interface in `pcsx2gs.dll` (She39); the stats banner follows the layout of Steam's
performance overlay (no Steam code or art). What the Controls tab (stop 53) says each button does, and the game's
default keyboard and mouse keys, come from StrategyWiki's
[Dirge of Cerberus controls page](https://strategywiki.org/wiki/Dirge_of_Cerberus:_Final_Fantasy_VII/Controls)
(facts only, written in our own words). The controller silhouettes and the button and mouse glyphs on that tab are
from [Kenney](https://www.kenney.nl)'s [Input Prompts](https://kenney.nl/assets/input-prompts) 1.5A (CC0; credit is
not required but given; its licence is in `assets/input-prompts/License.txt`); the six `*_flipped.png` trigger glyphs
are our upside-down copies of Kenney's, with his letters put back upright (stop 54).

The exe is built with libraries from other projects: raylib 5.5 (Ramon Santamaria and contributors, zlib licence),
Dear ImGui (Omar Cornut and contributors, MIT) and rlImGui (zlib), linked in by PS2Recomp. The DLLs next to the exe
come from the FFmpeg 7.1 LGPL build that PS2Recomp downloads
([System233/ffmpeg-msvc-prebuilt](https://github.com/System233/ffmpeg-msvc-prebuilt)): FFmpeg (LGPL-2.1+) and the
libraries it is built with, SDL2 (zlib), OpenEXR and Imath (BSD-3-Clause), libjxl (BSD-3-Clause), libwebp
(BSD-3-Clause), Brotli (MIT), FreeType (FreeType licence), HarfBuzz (MIT-style) and zlib (zlib). `pcsx2gs.dll` also
holds the libraries PCSX2's GS uses (fmt, Dear ImGui, cpuinfo, D3D12 Memory Allocator, xbyak, fast_float, WIL,
xxHash, DirectX-Headers; each under its own licence, listed in PS2Recomp-Fixer's `THIRD_PARTY.md`). A release has to
ship their licence texts.

The full list of projects, people and documentation this
port draws on, and how each is used, is in
[ps2-recomp-toolkit's CREDITS.md](https://github.com/steviebunn08-sudo/ps2-recomp-toolkit/blob/main/CREDITS.md).

## Roadmap

See [docs/roadmap.md](docs/roadmap.md).

## Licensing

GPL-3.0 (see [LICENSE](LICENSE)). The port builds on PS2Recomp's runtime, which is GPL-3.0, so this project uses the same licence. The licence covers this repo's tooling, config and runtime code only. It grants nothing over the game itself, its executable or its assets, and none of those may be added here.

# PCSX2's GS for the DoC port

The default renderer since 2026-11-04. Copied from [PS2Recomp-Fixer](https://github.com/w1284603830/PS2Recomp-Fixer)
by She39 (GPL-3.0) at commit `cc3b5e17f43254db8a06c829172b14b7014e9d52`: `ps2xRuntime/src/lib/gs/dod_pcsx2_gs.{h,cpp}`,
`pcsx2gs_api.h`, `dod_cg_cadence.h` and `ps2xRuntime/include/ps2_gs_pacing.h`, unchanged except a two-line header
comment marked "Ours" and one marked line (a thread name for the profiler). The bridge itself is adapted there from the Urban Reign port
([thiagordsfx/urban-reign-recomp](https://github.com/thiagordsfx/urban-reign-recomp), GPL-3.0). It loads `pcsx2gs.dll`
(PCSX2's GS, built from Fixer's vendored PCSX2 subset, commit 2954ebe, GPL-3.0) from the exe's folder and falls back
to the software GS without it. `pcsx2gs_glue.cpp` (ours) installs it and stubs what belongs to Fixer's other
subsystems. Plan, build steps and hook points: the toolkit's docs/pcsx2gs-plan.md. Our fixes to PCSX2's GS itself are patch files in
`patches/pcsx2gs/` (applied by `scripts/fetch_pcsx2gs.ps1`): 0001 makes upscaled points grow down the screen in DX11
(stop 43, the strip at the bottom of movies); 0002 weaves split-field movie pictures (stop 44); 0003 draws HD movie
pictures (stop 46); 0004 flushes the pending draw at vsync while weaving (stop 48); 0005 is the in-game menu's look,
layouts, help and slider (UI table version 4) and the stats banner `pcsx2gs_doc_osd_banner` (stop 49); 0006 skips the
game's depth-of-field blur and glow on request (`pcsx2gs_doc_post_effects`, stop 51, "Remove blur"); 0010 clears
an HD pack's faint alpha (1..8 of 255) in two UI atlases at load, the box around the gold menu pointer (stop 60,
`PS2TK_PACK_ALPHA_FIX=0` turns it off); 0012 changes FXAA, CAS sharpening and the internal scale while the game runs
(`pcsx2gs_doc_image_options`, stop 63, the Insert menu's Anti-aliasing and Sharpening); 0015 changes vertical sync
while the game runs (`pcsx2gs_doc_vsync`, stop 66).
`ingame_menu.cpp` (ours, stop 49) is the Insert menu; `ingame_menu_pad.cpp` reads the controller for it through
raylib.

**About the names.** `dod_*` files and functions, `DOD_*` switches and `[DoD]` comments are Fixer's names for *its*
reference game, *Shin Onimusha: Dawn of Dreams*, not Dirge of Cerberus. They are kept so these files stay easy to
compare with Fixer's. Comments that describe "DoD" behaviour describe that game. Two such pieces run by default here
and have not been checked against Dirge: the field-offset fix (`fixFieldOffsets`, `DOD_GS_FIELD_OFFSET=keep` turns it
off) and the story-movie cadence (`dod_cg_cadence.h`, `DOD_CG_CADENCE=keep`). The README's debug-switch table lists
every `DOD_*` switch.

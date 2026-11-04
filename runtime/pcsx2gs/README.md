# PCSX2's GS for the DoC port (work in progress)

Copied from [PS2Recomp-Fixer](https://github.com/w1284603830/PS2Recomp-Fixer) by She39 (GPL-3.0) at commit
`cc3b5e17f43254db8a06c829172b14b7014e9d52`: `ps2xRuntime/src/lib/gs/dod_pcsx2_gs.{h,cpp}`, `pcsx2gs_api.h`,
`dod_cg_cadence.h` and `ps2xRuntime/include/ps2_gs_pacing.h`. The bridge itself is adapted there from the Urban Reign
port (thiagordsfx/urban-reign-recomp, GPL-3.0). It loads `pcsx2gs.dll` (PCSX2's GS, built from Fixer's vendored PCSX2
subset, commit 2954ebe, GPL-3.0) from the exe's folder and falls back to the software GS without it.
`pcsx2gs_glue.cpp` (ours) stubs what belongs to Fixer's other subsystems (IPU report, IOP cycle counter).
Plan and hook points: the toolkit's docs/pcsx2gs-plan.md.

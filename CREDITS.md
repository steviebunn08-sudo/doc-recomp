# Credits

DoC Recomp stands on other people's work. Below is everything the port draws on, and how: **code** (carried or
adapted), **design** (their approach, written again by us), **finding** (they found the same problem, independently or
first), or **reference** (documentation we relied on). "Stop" numbers are our development sessions
([docs/roadmap.md](docs/roadmap.md)), patch numbers are the files in `patches/`. The licence of everything the
installer carries is in [installer/THIRD_PARTY.txt](installer/THIRD_PARTY.txt).

## Who makes this

Directed and playtested by **Armored Wheels**; written mostly by AI (Claude,
via Anthropic's Claude Code). See the README's "How this is made".

## PS2Recomp, the base of everything

- **[ran-j/PS2Recomp](https://github.com/ran-j/PS2Recomp)** (GPL-3.0) by ran-j
  and contributors: the static recompiler, the EE runtime and the ps2xIOP IOP
  emulator we build on. Our patches are small changes to it, and are GPL-3.0
  for that reason.

### Upstream pull requests and issues

| Item | Author | How we use it |
|---|---|---|
| [PR #372](https://github.com/ran-j/PS2Recomp/pull/372) DMAC MFIFO (fromSPR ring + VIF1/GIF drain) and D_ENABLER readback | Lautreck | **Code**: carried unchanged as patch 0010 (DoC boot stop 17) |
| [PR #413](https://github.com/ran-j/PS2Recomp/pull/413) EE invocation stacks in the kernel area | 0xLeathery | **Code**: carried unchanged as patch 0011, a precaution against issue #258 (it turned out not to be the cause of DoC stop 18) |
| [PR #342](https://github.com/ran-j/PS2Recomp/pull/342) Place IRX images in the sysmem arena and report total free memory | abilliontokens | **Design**: one IOP memory arena, re-implemented in patch 0009 (DoC stop 15) |
| [PR #355](https://github.com/ran-j/PS2Recomp/pull/355) load IRX module buffers from IOP RAM | lfsayrn | **Finding**: same fix as our patch 0004, found independently |
| [PR #322](https://github.com/ran-j/PS2Recomp/pull/322) MMI HI/LO family, both pipelines' registers | abilliontokens | **Finding**: same defects as our patch 0057, which was written from PCSX2's `MMI.cpp` before this PR was read |
| [Issue #397](https://github.com/ran-j/PS2Recomp/issues/397) PADDUH/PSUBUH, PABSW/PABSH, PSLLVW/PSRLVW/PSRAVW | dean-k-pearce | **Finding**: names the variable-shift defect of our patch 0057 and PABSW/PABSH, which we do not fix because DoC does not use them |
| [PR #407](https://github.com/ran-j/PS2Recomp/pull/407) load IRX modules from IOP RAM through `sceSifLoadModuleBuffer` | 0xLeathery | **Finding**: same fix as patch 0004, found independently |
| [Issue #358](https://github.com/ran-j/PS2Recomp/issues/358) / [PR #359](https://github.com/ran-j/PS2Recomp/pull/359) boot hangs on BIOS LOADFILE/CDVDFSV servers (Mana Khemia) | AlenDavid | **Finding**: confirmed our stop 5 diagnosis; warned us about LOADFILE bind loops |
| [PR #356](https://github.com/ran-j/PS2Recomp/pull/356) `sceSifSearchModuleByName` against loaded modules | lfsayrn | **Finding**: the likely fix if DoC hits the LOADFILE bind loop |
| [PR #338](https://github.com/ran-j/PS2Recomp/pull/338) run RPC servers on their `sceSifRpcLoop` thread | abilliontokens | **Finding**: explains how inline IOP RPC servers misbehave; noted for later |
| [PR #336](https://github.com/ran-j/PS2Recomp/pull/336) (stacked on [PR #331](https://github.com/ran-j/PS2Recomp/pull/331)) libgraph-accurate `sceGsSetDefDispEnv`, `sceGsSetDefDBuff`, `sceGszbufaddr`; GS stub arguments from t0–t2 | abilliontokens | **Code**: carried unchanged as patch 0018 (DoC stop 23: the display stub's zero position wrapped when the game offset circuit 1, giving a shifted, ghosted picture) |
| [PS2Recomp-Fixer](https://github.com/w1284603830/PS2Recomp-Fixer) | She39 / GPL-3.0 | **Code**: DoC's `runtime/kzvu_vu1.cpp` is adapted from its `dod_kzvu.cpp`; kzvu copied from its `third_party/src/kzvu`; DoC's PCSX2 GS bridge (`runtime/pcsx2gs`, copied at commit `cc3b5e1`; patches 0035-0037, SMODE1 values in 0036, exclusive-mode filter in 0037) and SPU2 core with AutoDMA / reverb / Gaussian interpolation (patch 0040) come from it; the IOP idle idea of patch 0041; the card create-mode fix in patch 0052; the EE FPU / VU0 macro / MMI semantics fixes in patch 0048 (incl. the `sqrt.s` operand fix that made DoC's gameplay controls work); the keyboard stick-keys idea and setting names of patch 0069. Its `dod_*` / `DOD_*` names refer to its own reference game, *Shin Onimusha: Dawn of Dreams* |
| [urban-reign-recomp](https://github.com/thiagordsfx/urban-reign-recomp) (Urban Reign, PS2) | thiagordsfx / GPL-3.0 | **Code**: the PCSX2 GS bridge (`gs_pcsx2_backend.cpp`) and the layout of `pcsx2gs.dll`, which PS2Recomp-Fixer adapted and DoC carries in `runtime/pcsx2gs` |
| [PCSX2](https://github.com/PCSX2/pcsx2) GS (commit `2954ebe`) | PCSX2 team / GPL-3.0-or-later | **Code**: the hardware renderer in `pcsx2gs.dll`, built from PS2Recomp-Fixer's vendored subset (with its libraries: fmt, Dear ImGui, cpuinfo, D3D12 Memory Allocator, xbyak, fast_float, WIL, xxHash, and Microsoft's DirectX-Headers; licences in Fixer's `THIRD_PARTY.md`) |
| kzvu (KillzoneRecomp `ext/kzvu`) | KillzoneRecomp authors / GPL-3.0-or-later | **Code**: PCSX2's VU1 (microVU) as a static library, DoC's VU1 since 2026-11-04 and VU0 micro mode since 2026-11-04 (patch 0042); KillzoneRecomp patches 0009 (VDIV/VSQRT/VRSQRT) and 0010 (LQ/SQ alignment) reach us in patch 0048 through PS2Recomp-Fixer |
| kzipu ([KillzoneRecomp](https://github.com/drakolordx7/KillzoneRecomp) `ext/kzipu`) | drakolordx7 / GPL-3.0-or-later | **Code**: PCSX2's IPU as a static library, DoC's movie decoder since 2026-11-06, copied unmodified to `external/kzipu`; `runtime/kzipu_ipu.cpp` follows its `src/kz_ipu.cpp` and the runtime hook follows its `ps2_host_ipu.h` |
| [PS2Recomp PR #411](https://github.com/ran-j/PS2Recomp/pull/411) | 0xLeathery / GPL-3.0 | **Code**: EE GS interrupt on unmasked FINISH and SIGNAL (patch 0055), which the movie player's display needs |
| [PCSX2](https://github.com/PCSX2/pcsx2) IPU (commit 646df006a4) | PCSX2 team / GPL-3.0-or-later | **Code**: built unmodified into kzipu |
| [PCSX2](https://github.com/PCSX2/pcsx2) microVU and VU interpreter (commit 646df006a4) | PCSX2 team / GPL-3.0-or-later | **Code**: built unmodified into kzvu |
| [PCSX2](https://github.com/PCSX2/pcsx2) `MMI.cpp` | PCSX2 team / GPL-3.0-or-later | **Reference**: patch 0057's MMI HI/LO and variable-shift rules are written from it |
| [SoundTouch](https://codeberg.org/soundtouch/soundtouch) (used by PCSX2) | Olli Parviainen / LGPL-2.1 | **Design**: patch 0058's time-stretch uses its method (WSOLA: overlap-add with a best-match search); no code taken |
| [gta-vcs-recomp](https://github.com/gothamor/gta-vcs-recomp) (GTA: Vice City Stories, PS2) | gothamor / GPL-3.0 | **Code**: patch 0033 (64-bit zero-compare branches, VCALLMSR, UNPACK V4-5, DMA tag limit); **Reference**: its PS2Recomp change list, SPU2 and perf work (`docs/other-recomps.md`) |
| [BT3-Recomp](https://github.com/z3xox/BT3-Recomp) (DBZ Budokai Tenkaichi 3) | z3xox and contributors / GPL-3.0 | **Reference**: static VU1 recompiler, paraLLEl-GS integration, PCSX2-compatible texture packs |
| [PR #316](https://github.com/ran-j/PS2Recomp/pull/316) truncate and saturate FPU CVT.W.S | abilliontokens | **Code**: carried as patch 0031 |
| [PR #318](https://github.com/ran-j/PS2Recomp/pull/318) saturate VU0 macro-mode VFTOI conversions by sign | abilliontokens | **Code**: in patch 0048 (through PS2Recomp-Fixer) |
| [PR #321](https://github.com/ran-j/PS2Recomp/pull/321) order PS2 floats as sign-magnitude for compares, MIN/MAX and VU MAX/MINI | abilliontokens | **Code**: in patch 0048 (through PS2Recomp-Fixer) |
| [PR #357](https://github.com/ran-j/PS2Recomp/pull/357) keep zero results of ADD.S/SUB.S/MUL.S on the fast path | kswilliames | **Code**: in patch 0048 (through PS2Recomp-Fixer) |
| [PR #293](https://github.com/ran-j/PS2Recomp/pull/293) VU0 macro VCLIP judgement bits | VariableDeclared | **Code**: carried as patch 0032 |
| [PR #308](https://github.com/ran-j/PS2Recomp/pull/308) ps2xIOP: emulate the SPU2 so a game's own LIBSD.IRX produces sound | VariableDeclared | **Code**: carried as patch 0038 (DoC's first sound; music and movie sound came with patch 0040 on top) |
| [PR #320](https://github.com/ran-j/PS2Recomp/pull/320) keep VU0 vf0 hardwired to (0,0,0,1) | abilliontokens | **Code**: carried as patch 0027 (DoC stop 26: Game Start prologue) |
| [PR #306](https://github.com/ran-j/PS2Recomp/pull/306) VU1: skip commitReadyPipelines until the next entry is due | VariableDeclared | **Code**: carried as patch 0029 (DoC prologue speed: about 14% less VU1 time) |
| [PR #292](https://github.com/ran-j/PS2Recomp/pull/292) VU0 macro-mode MAC flags, vf0 constant | VariableDeclared | **Code**: carried as patch 0028 (DoC stop 26: Game Start prologue, Training Mode red tint) |
| [PR #363](https://github.com/ran-j/PS2Recomp/pull/363) / [#361](https://github.com/ran-j/PS2Recomp/issues/361) `sceVu0MulMatrix` operand order | danfreitas97 | **Code**: carried as patch 0026 (DoC stop 25: 3D geometry collapsed to points) |
| [PR #373](https://github.com/ran-j/PS2Recomp/pull/373) toSPR source chains, data-less DMA chains, PATH2 packets split across DIRECTs | Lautreck | **Code**: merged onto our tree as patch 0024 (DoC stop 24: image uploads were being dropped) |
| [PR #377](https://github.com/ran-j/PS2Recomp/pull/377) DrawSprite: fractional edges, UVs follow their vertex, UV at the pixel | Lautreck | **Code**: ported onto our patch 0013 as patch 0023 (tried for DoC stop 24) |
| [PR #366](https://github.com/ran-j/PS2Recomp/pull/366) / [#365](https://github.com/ran-j/PS2Recomp/issues/365) sub-pixel XYZ/XYOFFSET for sprites and points | danfreitas97 | **Finding**: read for DoC stop 24 |
| [PR #344](https://github.com/ran-j/PS2Recomp/pull/344) present interlaced FRAME-mode fields at half height and FIELD-mode buffers whole | abilliontokens | **Code**: carried unchanged as patch 0019 (DoC: the up/down pixel jitter the playtester saw) |
| [PR #328](https://github.com/ran-j/PS2Recomp/pull/328) batch EE-timer / IOP service into 4096-cycle quanta | abilliontokens | **Finding**: the right target for DoC's IOP scheduling cost (~10% of the menu); carrying it deadlocked DoC's boot, so not used yet |
| [PR #152](https://github.com/ran-j/PS2Recomp/issues/152) display env programs circuit 2 only | smmathews | **Finding**: read for DoC stop 23 (DoC drives both circuits) |
| [PR #270](https://github.com/ran-j/PS2Recomp/pull/270) unwind all callers when guest code yields to the EE scheduler | drakolordx7 | **Code**: carried unchanged as patch 0016 (DoC stop 21: a recursive walk lost its frame when a checkpoint hit its self-call). We had found the same bug independently and dropped our own fix for theirs |
| [PR #216](https://github.com/ran-j/PS2Recomp/pull/216) rest-of-RAM heaps resolve to the main stack base | TheTharin | **Finding**: ruled out as DoC stop 21's cause; noted for Rogue Galaxy, which it gets booting |
| [PR #398](https://github.com/ran-j/PS2Recomp/pull/398) / [issue #259](https://github.com/ran-j/PS2Recomp/issues/259) main-stack placement and stack metadata | LeandroSSB / penpenlovesrei-dotcom | **Finding**: read while checking DoC stop 21's stack layout |
| [PR #311](https://github.com/ran-j/PS2Recomp/pull/311) SDK `sceGsLoadImage`/`sceGsStoreImage` packets in `sceGsSetDef*Image` | yanm1103 | **Code**: carried unchanged as patch 0014 (DoC stop 20: the title screen draws) |
| [PR #244](https://github.com/ran-j/PS2Recomp/pull/244) IOP emulator and GS refactor (merged) | ran-j | **Finding**: added the CPU GS's one-page texture cache, which patch 0013 bypasses (DoC stop 19) |
| [PR #285](https://github.com/ran-j/PS2Recomp/pull/285) GS performance patch 1 (WIP: parallel-gs GPU backend) | ran-j | **Finding**: upstream's direction for GS speed; patch 0013 is a stopgap until it lands |
| [Issue #258](https://github.com/ran-j/PS2Recomp/issues/258) async invocation stacks alias thread stacks (Ridge Racer V) | penpenlovesrei-dotcom | **Finding**: interrupt/callback stacks overlapping thread stacks; fixed by PR #413, which we carry |

## Other PS2 projects

| Project | Author / licence | How we use it |
|---|---|---|
| [Tekken 4 Recomp](https://github.com/PS2recomp-swiss-team/tekken4-recomp) (archived copy: [Lautreck/tekken4-recomp](https://github.com/Lautreck/tekken4-recomp)) | PS2recomp-swiss-team, Lautreck / GPL-3.0 | **Finding/ideas**: the MFIFO work behind PR #372; ideas we noted (finding C++ static constructors and vtable methods, game overrides, debug panel, a running status log) |
| [ProjectCane](https://github.com/theclub654/ProjectCane) (Sly Cooper PC port) | theclub654 / no licence stated | **Ideas only** for the PC side (ISO extractor GUI, settings beside the exe, FFmpeg for movies, packaging). No licence means all rights reserved: we don't copy its code |
| ["Final Fantasy VII Dirge of Cerberus Main Menu Cinematic [PS2]"](https://youtu.be/gxohmxwXH2k) (YouTube) | TVGA The Video Game Archives | **Reference**: boot order and the real main menu (backdrop, three items, copyright line); frames viewed, nothing downloaded |
| ["Dirge of Cerberus Final Fantasy VII HD mobile"](https://youtu.be/l0cbf-DcFYg) (YouTube) | RET Game Hub | **Reference**: the menu running at 60 fps in an Android emulator (our frame-rate target) |
| [PCSX2](https://github.com/PCSX2/pcsx2) 2.8.2 (run locally with the playtester's own BIOS) | PCSX2 team / GPL-3.0 | **Reference**: what the real game shows (Tutorial Menu screens, boot logos), driven via computer use |
| [Play!](https://github.com/jpd002/Play-) (PS2 emulator, `Source/ee/PS2OS.cpp`) | Jean-Philip Desjardins and contributors / BSD-style licence | **Reference**: its EE kernel HLE shows where the kernel puts a thread's initial `sp` (below a 0x2A0-byte context block) and new threads' stacks; used to rule out a stack-layout cause in DoC stop 21. No code copied |
| [PCSX2 patches](https://github.com/PCSX2/pcsx2_patches) (`patches/SLUS-21419_44A5FA15.pnach`, "Widescreen 16:9") | Gabominated (author of the DoC widescreen patch) / no licence file; the collection says patches come from their authors | **Values used** (DoC stop 47): the four widescreen values (two RAM words, two instruction constants), applied by our own code in `runtime/widescreen.cpp`, credited there and in the README |
| [Kenney](https://www.kenney.nl)'s [Input Prompts](https://kenney.nl/assets/input-prompts) 1.5A | Kenney / CC0 (credit not required; given) | **Images used** (DoC stop 53): 67 button, mouse and controller glyphs (PNG) and five controller silhouettes (from its SVGs, turned into point lists) on the in-game menu's Controls tab; in doc-recomp `assets/input-prompts/` with its licence. Stop 54: six trigger glyphs also as our upside-down copies (`*_flipped.png`, letters kept upright) |
| [sly1](https://github.com/TheOnlyZac/sly1) (Sly Cooper decompilation) | TheOnlyZac / CC0-1.0 | **Reference**: background on how a PS2 engine of the era is structured |

## Libraries the build ships with

Not our work and not changed by us, but in or next to the built exe, so a release has to include their licence
texts.

| Library | Author / licence | How it gets in |
|---|---|---|
| [raylib](https://github.com/raysan5/raylib) 5.5 | Ramon Santamaria and contributors / zlib | Window, input, audio stream; linked by PS2Recomp |
| [Dear ImGui](https://github.com/ocornut/imgui) (v1.92.7-docking) and [rlImGui](https://github.com/raylib-extras/rlImGui) | Omar Cornut and contributors / MIT; raylib-extras / zlib | Debug panel; linked by PS2Recomp |
| [FFmpeg](https://ffmpeg.org/) 7.1, LGPL shared build from [System233/ffmpeg-msvc-prebuilt](https://github.com/System233/ffmpeg-msvc-prebuilt) (`n7.1-241205`) | FFmpeg developers / LGPL-2.1-or-later | DLLs next to the exe, downloaded by PS2Recomp's CMake (its MPEG path; DoC's movies use kzipu instead) |
| Libraries in that FFmpeg build: SDL2, OpenEXR and Imath, libjxl, libwebp, Brotli, FreeType, HarfBuzz, zlib | their authors / zlib (SDL2, zlib), BSD-3-Clause (OpenEXR, Imath, libjxl, libwebp), MIT (Brotli), FreeType licence, MIT-style (HarfBuzz) | The other DLLs next to the exe |
| PCSX2's GS and its libraries | see the PCSX2 GS row above | `pcsx2gs.dll` |

## Documentation we relied on

| Source | Used for |
|---|---|
| [ps2dev/ps2sdk](https://github.com/ps2dev/ps2sdk) (AFL / BSD-style licences) | IOP `modload` export numbers and signatures, `sifcmd` behaviour, crt0 `_args` layout, CDVD server ids |
| [ps2tek](https://israpps.github.io/ps2tek/) | SIF and DMA register behaviour |
| [frno7/iopmod](https://github.com/frno7/iopmod) | How IRX import/export tables are laid out |
| [PS2 Dev Wiki](https://playstationdev.wiki/ps2devwiki/) | BIOS module roles (MODLOAD, LOADFILE) |
| [StrategyWiki: Dirge of Cerberus controls](https://strategywiki.org/wiki/Dirge_of_Cerberus:_Final_Fantasy_VII/Controls) (CC BY-SA) | What each button does in the game and its default USB keyboard and mouse keys, written in our own words on the DoC Controls tab (stop 53) |

## HD textures

The HD texture pack the port was tested with is **1vierock's "Dirge of Cerberus HD"**
([creator's page](https://sites.google.com/view/vierockretrohd/ps2/ff7-dirge)). It is the creator's own work, is not part
of the port, and players get it there.

## The installer, the launcher and the build on the player's PC

| Project | Author / licence | How we use it |
|---|---|---|
| [Rogue Galaxy Recompiled](https://github.com/victor-takai/rogue-galaxy-recomp) | victor-takai / GPL-3.0 | **Design and values**: building the game on the player's PC with a portable toolchain, and the exact tool versions with their checksums (`launcher/doc_launcher.cpp`); ideas for settings and the run log |
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) | Martin Storsjo and the LLVM project / Apache-2.0 with LLVM exception and others | The compiler, downloaded by the launcher |
| [CMake](https://cmake.org), [Ninja](https://ninja-build.org), [python-build-standalone](https://github.com/astral-sh/python-build-standalone) | Kitware / BSD-3-Clause; the Ninja authors / Apache-2.0; Astral and the Python Software Foundation | Build tools, downloaded by the launcher |
| [Inno Setup](https://jrsoftware.org/isinfo.php) | Jordan Russell and Martijn Laan / its own licence | Makes the installer |

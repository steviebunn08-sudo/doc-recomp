# Roadmap

Each stage is "done" when it has a checkable result, not just code.

1. **Disc + ELF survey.** Extract `SYSTEM.CNF` and the boot ELF. Record entry point, sections, whether symbols survived, linked SCE library versions, IOP modules (`.IRX`) the game loads, and any overlays.
   *Done when:* `docs/elf-survey.md` exists.
2. **Static recompilation of EE code.** Run `ps2_analyzer`, hand-tune `config/doc.toml` (stubs, skips, function boundaries from Ghidra), run `ps2_recomp`.
   *Done when:* `generated/` compiles with no missing-function errors.
3. **Runtime core.** Memory map (32 MB RDRAM, scratchpad, I/O regs), BIOS syscalls, threads/semaphores, SIF RPC with high-level IOP emulation (CDVD, memory card, pad, sound).
   *Done when:* the game reaches its main loop without crashing.
4. **VU0 / VU1.** VU0 macro mode comes from the recompiler. VU1 microprograms need interpreting or recompiling separately.
5. **Graphics.** GIF/DMA path into a GS backend (Vulkan or D3D12), then native rendering of the 3D where practical.
   *Done when:* the title screen draws.
6. **Audio, FMV, input.** SPU2, IPU (MPEG-2 movies), controller mapping.
   Expect A/V desync: the custom `iopsound.irx` needs high-level emulation of
   its RPC commands, and the EE (paced by the scheduler against host time) and
   audio output run on separate clocks. Plan: audio output as master clock with
   small corrections (resample / drop-repeat samples), FMV synced on IPU
   timestamps, and re-check sync after any frame-rate patch.
7. **Verification.** Trace-compare against PCSX2 for divergence hunting.
8. **Enhancements.** Resolution, frame rate, widescreen, controls. Last.
   Wishlist (2026-10-30), roughly cheapest first:
   - **Portable launcher** (can come early: small, and makes testing easier).
     No argument → use an `.iso` next to the exe (or in `game\`); none or
     several → Windows file picker. Remember the choice in a settings file next
     to the exe (portable; later also holds graphics/input options). Verify the
     disc is SLUS-21419 NTSC-U 1.00 (SYSTEM.CNF + boot ELF checksum) and say
     clearly when it isn't. Point at the ISO, don't copy it.
   - **Auto-update (later; Armored Wheels, 2026-11-04).** The launcher checks
     for a newer release and installs it in place, so players never re-download
     the whole thing: it fetches only our own files (exe, DLLs, patches), keeps
     the user's ISO, settings, saves and texture packs untouched, and can roll
     back. Ships no game data, so updates stay small and legal.
   - **Tutorial / button prompts (later; Armored Wheels, 2026-11-04).** Upscale
     the game's tutorial prompts for HD, and add prompt sets for other
     controllers (Xbox, Switch, generic) and keyboard + mouse, picked from the
     active input device. Original art or art read from the user's ISO at
     runtime, never shipped Square Enix assets.
   - **Movable install.** The finished game will live in the user's `RECOMPS`
     folder, possibly on another drive later. Every runtime path (ISO lookup,
     settings, `cache`, `mc0` saves) must be relative to the exe; nothing
     pointing into `C:\dev`. Add a `package` script that copies just the exe,
     its DLLs and an empty layout into a clean folder (never the ISO or other
     game files).
   - **"Add to Steam" button** in the launcher. Writes a non-Steam shortcut
     (Steam's `shortcuts.vdf`) pointing at the launcher's current location, and
     puts artwork in Steam's `grid` folder under the shortcut's id (cover, wide,
     hero, logo, icon). Steam must be closed while editing; detect and ask.
     Re-running after the folder moves updates the entry instead of adding a
     duplicate. Artwork is never shipped (box art and logos are Square Enix's
     copyright even though they're all over the web): fetch from SteamGridDB
     with the user's own API key, let the user pick image files, or fall back to
     icons/title art read from the user's ISO at runtime.
   - **Icon: the Cerberus charm** from Vincent's gun. The icon embedded in the
     exe ships in the repo, so it must be original art: our own three-headed-dog
     charm (SVG → multi-size `.ico`), not traced from the game. At runtime the
     launcher can use the real charm texture read from the user's ISO for the
     window/taskbar icon and the Steam shortcut icon.
   - **Fullscreen** toggle (raylib window; trivial once playable).
   - **Widescreen / aspect ratio.** Port the community PCSX2 widescreen patch
     (EE memory edits to FOV/aspect) as a startup patch or `[patches]` config;
     check its licence and credit it. HUD un-stretching is the harder follow-up.
   - **Modern gamepad controls (requested 2026-11-05).** Make the default pad layout feel like a current third-person
     shooter, if possible: triggers to aim and fire, sticks for move and camera, with today's PS2 layout (fire R1,
     reload R2) kept as an option. Decide with the playtester; first check what the game's own Config screen can
     already rebind, and whether a remap in the port's pad layer is enough. Prompts must match, see the
     auto-detect item below.
   - **Fully remappable controls (requested 2026-11-05).** Every action rebindable on gamepad and on keyboard + mouse,
     from the settings GUI below. Proper button and glyph detection, so the game's prompts show the right button for
     the controller in use and for the player's own mapping. Keyboard + mouse may be the easier half, since the game
     already has its own path for them.
   - **Sprint for Vincent (optional, requested 2026-11-05).** He has no sprint in the original game. Add one if it
     proves feasible; not yet investigated. Low priority.
   - **Keyboard + mouse.** The PS2 game already supports a USB keyboard and
     mouse, so emulate those IOP USB devices from the PC's real input instead of
     remapping onto the pad: native mouse aim comes for free.
   - **Settings GUI** with the usual PC options (Dear ImGui is already in the
     build for the debug panel). Internal resolution / filtering depend on the
     GS backend from stage 5. Two front ends, one settings file next to the exe:
     the launcher (everything set before the game starts) and an in-game
     overlay on a hotkey (default an F key, rebindable; plus a controller combo
     or guide button). The overlay key is consumed by us, never forwarded to the
     game's emulated USB keyboard. Pause the game while it's open; apply live
     where possible and mark restart-only options. Don't integrate into the
     game's own menus. Style points: theme the overlay and launcher to match
     the game's menus (colours/layout from screenshots; the game's font and UI
     art loaded at runtime from the user's ISO, never shipped).
     **Options to include: "Movies off"** (Armored Wheels, 2026-11-06; for speedruns and anyone else who wants it), in
     both the launcher and the overlay (restart-only). It sets the existing `PS2TK_MOVIES=off`, which works today from
     the environment; neither front end exists yet. Before offering it, check it against the movies later in the game:
     so far it has only been run past the opening, and the game's movie call runs the title's function when it is off.
   - **Resolution and higher frame rates.** Depends on the native renderer
     (stage 5). Higher internal resolution is the main quality option; a PS2
     game renders fast enough at 4K that upscalers aren't needed. DLSS /
     FSR 2+ are dropped unless that turns out wrong (2026-10-30, user's call);
     an FSR 1-style sharpening pass stays an optional extra. Frame rate: target 60. Measure
     DoC's native rate first; if it's 30, 60 means patching its frame timing
     (physics, animation and cutscenes are often tied to it). 120 is a stretch goal and likely
     needs frame interpolation or decoupling game logic from rendering.
   - **Anti-aliasing and modern lighting.** AA: post-process FXAA/SMAA as soon
     as we own the final frame; MSAA or supersampling (high internal
     resolution, scaled down) with the native renderer. Lighting, cheapest
     first: post effects (bloom, colour grading/tone mapping, sharpening);
     depth-based effects (SSAO, depth of field, better fog) once the renderer
     gives us depth; real dynamic lights/shadows/GI only for specific cases,
     since PS2 lighting is mostly baked into vertex colours and there's no
     light model to upgrade. Every effect toggleable, with an "original look"
     preset.
   - **Input auto-detect + matching prompts.** Detect the last-used device and
     swap button glyphs (keyboard / Xbox / PlayStation). Check first whether the
     game already shows keyboard prompts when its USB keyboard is in use.

9. **Public release** (only when Armored Wheels decides to go public). A GitHub
   Releases page plus a clear, step-by-step install guide (many recomps lack
   one). Decide the release model first:
   - *Build it yourself*: repo + one-click setup script from the user's ISO.
     Nothing game-derived is distributed; needs VS Build Tools and ~25 min.
   - *Builds on the user's PC* (preferred): a download with runtime, tools and
     a portable compiler; the launcher generates and compiles from the user's
     ISO on first run. Nothing game-derived is distributed.
   - *Prebuilt exe*: easiest for users, but the exe contains recompiled game
     code (a translation of Square Enix's code). Legal grey area: get advice
     before choosing this.
   **Direction chosen (2026-10-31, Armored Wheels): a zip** with everything
   except Square Enix's material, and a launcher that finds the ISO and takes
   it from there. Since the game's *code* is copyrighted too, not just its
   assets, the launcher builds the game on first run (recompile the disc's
   ELF, then compile with a portable open-source compiler shipped in the zip,
   with a progress bar), then launches straight into it afterwards. MSVC can't
   be redistributed, so the build must work with a bundled Clang/LLVM (see the
   toolkit's GCC/Clang build lessons).
   Guide contents: exact disc requirement (SLUS-21419 NTSC-U 1.00) and how the
   launcher checks it; system requirements and disk space; making an ISO from
   your own disc (no ISO links); install and first run; controls, settings and
   the overlay key; honest known-issues list; troubleshooting in plain language
   and where the logs are; bug-report template; credits and the AI disclosure.
   **Opt-in log reporting (2026-10-31, Armored Wheels).** The launcher asks once
   whether it may send crash and boot logs; nothing is sent unless the player
   says yes, and the choice can be changed in settings. Rules: show what will
   be sent before the first upload; strip user paths and machine names; never
   include game data, screenshots, saves or memory dumps (logs only: stop
   reports, stub/missing-function lines, the run's version and patch list);
   rate-limit and dedupe repeat crashes. Where reports go (a GitHub issue
   template the player submits, or a small endpoint) is decided at release
   time; whoever runs the endpoint must state what's kept and for how long.

## Known issues (what the playtester sees)

- **Fixed 2026-11-05 (patch 0048):** ~~Gameplay controls broken (2026-11-04, playtester).~~ Cause: `sqrt.s` read $f0 instead of its operand (357 sites). Original report: Vincent
- **Fixed 2026-11-05 (function map):** ~~Hangs at the first autosave (stop 31).~~ Cause: `tools/find_functions.py` read a data table inside `.text` (0x2df694..) as `jal` instructions, which cut the save routine at 0x23FFD8 into one-word functions. One sat on a branch delay slot, so the code after it (0x24001c) had no entry and save thread 6 died; thread 10 then polled the save slots forever. The finder now rejects a `jal` whose delay slot does not decode or whose target is the delay slot of a call or conditional branch (12 false starts gone, none added). Playtester: the level carries on past the autosave; the log shows one 14256-byte write to `scene000`, which changed on disk.
- **Fixed 2026-11-06 (code overlays, patch 0054):** ~~First level's final boss does nothing (stop 33).~~ Cause: its AI is in a code overlay the game loads from the disc at runtime, and the recompile only knew the ELF, so the entry ran the title's function. `tools/recomp_overlays.py` now recompiles the overlays and `runtime/overlay_swap.cpp` swaps them in. The playtester beat the boss. Temporary saves made before the fix keep it idle.
- **Boot overlay not run (2026-11-06):** overlay f68b7a81, entered once at boot, stops IOP modules and loads new ones from inside itself. The port's IOP cannot run the second (modload 20/21 are unhandled imports), so it stays left out, as the port has always run. The first level plays to its end without it. To find out: what it should have changed, and whether later levels need it.
- **Other boss overlays untested (2026-11-06):** 17 overlays are swapped in, and only Dragonfly GL's has run. Watch for `[overlay]` and `missing-target` lines when a new boss or scene misbehaves, and record each boss in the toolkit's Boss AI tracker.
- **Map general enemy AI (later, after stop 33; requested 2026-11-05):** record the first level's enemy types and how their AI runs, so they can be worked on if needed. The playtester can replay the level for a capture. Starting point: the object table in the toolkit's stop 33 notes.
- **Saving icon barely visible (2026-11-05, playtester):** the playtester thinks it does appear and the save is just too quick to see. Each save finishes within a frame or so because card calls complete immediately in the port. Polish only: card calls could be made to take a realistic time.
- **Game and Claude desktop closed together during that playtest (2026-11-05, playtester):** the game's log stops mid-play with no error at 18:28:28 after 60 fields/s throughout; Windows has no crash record or GPU reset for it. The game was started from the Claude app, so it most likely went down with the app, but that is not proven. Watch for it in later playtests.
- **Fixed 2026-11-05 (stop 32, no PS2Recomp patch):** ~~No settings window on New Game.~~ Config is a first-run screen, and the port's card already held a save from 2026-11-01, so it was skipped. With an empty card it opened, but OK then froze the title screen: 7 "potential self-modifying code" nops from `ps2_analyzer` in `config/doc.toml` had removed plain stores, and one left a stale pointer that was deleted twice. All 7 removed; the playtester confirmed the fix.
- **Fixed 2026-11-05 (patch 0051):** ~~Rainbow soldiers (stop 30).~~ Cause: VIF1 UNPACK skipped CL=0 fills, which read no source data but write ROW/COL, so the colour slots kept stale skinning normals. Playtester: no rainbow colours from the rooftop to the first autosave.
- **Fixed 2026-11-05 (patch 0050):** ~~Vincent clips through the first ladder (stop 29).~~ Cause: the runtime's VIF0 UNPACK skipped 16/8-bit formats and mask/mode and ended packets at MSCAL/MSCNT, so the game's collision data never reached VU0 and the head-height wall test after each rung found nothing (climb-off after one rung).
  drifts left by himself; the left stick does not move him (Y only starts a
  step animation); shots go straight up whatever the aim; the red reticle
  shows only now and then; camera rotation works. Host pad is fine
  (`PS2TK_PAD_LOG=1`: one "Xbox Controller", sticks rest at 0.00, full
  range) and the bug stays with `PS2TK_VU0=builtin`, so it is in the game's
  input path: next, check what the game reads (scePadRead / scePadInfoMode /
  analog mode and the data layout our HLE pad stubs return) against PCSX2.
- **Fixed:** ~~Red flash for a few frames on scene changes / loads.~~ Gone in the playtest of 2026-11-05, and the playtester confirmed on 2026-11-06 that it is solved. Probably the FPU / VU0 fixes in patch 0048 (not proven).
- **Fixed 2026-11-06 (stop 35, patches 0057, 0058):** ~~screeching and beeping in menu and gameplay sound~~ and the slow,
  crunchy gameplay sound that was left after it. The playtester confirmed that menu music, movies, cutscenes, dialogue and
  gameplay sound are right. Sound is on by default now (`PS2TK_AUDIO=off`).
- **Fights run below 60.** The Dragonfly GL fight runs at 52-57 fields/s, and the playtester's fights at 45-57. In the same
  fight, logs show 55-59 before stop 34 (patch 0055) and 52-56 after it, not traced yet. Below 60 the sound and the game both
  run slow, so this is what is left of the "slow" in gameplay sound.
- **Fixed 2026-11-06 (stop 34, patch 0055):** ~~movies missing~~. The opening movie plays with its sound, can be skipped
  and returns to the game. The SQUARE ENIX logo before it and the static frame after it were fixed the same day (patch 0056).
- **Picture shifted and cropped, ghosting on both edges.** Cause of the
  wrap/ghosting fixed 2026-11-01 (stop 23, patch 0018); layout to confirm.
  Original report (2026-10-31,
  2026-10-31: right side first, then "wrapping over and over" on the left):
  the main menu shows the logo top-right and the menu cut off at the bottom.
  Likely the display region (DISPFB/DISPLAY offset, width, magnification)
  read wrong; the frame is 512 wide, the window shows 640. Stop 23.
- **Input lag** (2026-10-31): pad input moves the menu cursor, but late.
  Measured 2026-11-01: the menu runs 8–15 fps (60 on real hardware).
- **Up/down jitter** (2026-11-01): fixed by patch 0019.
- **Tutorial Menu "hangs"** on an empty window (2026-11-01, stop 24): not a
  hang; font text wasn't drawn. Fixed by patch 0025 (2026-11-01).
- **Training Mode shows a red screen** (2026-11-01, stop 25): a transition;
  after ~110 s of grey the first 3D scene appears. The long load is open.
- **3D a "jagged mess of rainbow colors"** (playtester, 2026-11-02, Game
  Start and Training Mode): most geometry collapsed to points (wrong
  `sceVu0MulMatrix` order). Fixed by patch 0026; Game Start to recheck.
- **Game Start: prologue breaks, then freezes on garbage** (2026-11-02,
  stop 26): fixed by patches 0027/0028 (VU0 vf0 and MAC flags); the
  prologue plays. The smoke is fine once it builds up. Open: the prologue
  runs below real time (VU1 interpreter ~100% of the game thread; patch
  0029 takes ~14% off). The incomplete packets were a VIF stream desync
  (CL=0), fixed by patch 0030: 0 overflows.
- **Rainbow soldiers in the prologue's town scene** (2026-11-02): ~~wrong
  texture/palette or environment map~~ wrong vertex colours, fixed by patch 0051 (stop 30). The flat yellow triangle
  top right reported with them was not looked at on 2026-11-05.
- **Red tint over the first Training Mode corridor shots** (2026-11-02):
  a bug; fixed by patches 0027/0028.
- **Visible interlacing scanlines** (playtester, 2026-11-03): the game renders
  interlaced fields (half the lines per frame). Options: blend the two fields
  (deinterlace in the presenter) or make the game render full frames (a
  "no-interlace" patch, as PCSX2's widescreen/no-interlace patch sets do);
  check how gta-vcs-recomp and BT3-Recomp handle it first.
- **Fixed:** ~~Subtitles missing.~~ The playtester confirmed on 2026-11-06 that they work, and links it to restoring the first-run Config window (stop 32), where the game's Subtitles option is set.
- **HD texture pack** (2026-11-03, for later): a 4K AI-upscaled PCSX2 pack for
  this disc (folder `SLUS-21419`) by 1vierock, now offered through
  [the creator's page](https://sites.google.com/view/vierockretrohd/ps2/ff7-dirge)
  (Ko-fi). Needs PCSX2-style texture hashing and a renderer above native
  resolution; players supply the pack themselves, never bundled.
  **Release plan:** the launcher (or installer) offers an optional "add HD
  texture pack" drop-in step, and links to the creator's page as the place to
  get it, with credit. The port works the same without a pack.
  **Pipeline: generic, not tied to one pack.** Texture replacement uses PCSX2's texture hashing and folder
  layout (a `SLUS-21419` folder of replacement images), so any PCSX2-format pack for this disc works: 1vierock's,
  another creator's, or one players make. The launcher lets players pick their pack folder. **Development and
  testing use 1vierock's "Dirge of Cerberus: Final Fantasy VII HD 4k" (bought by the playtester; never
  committed or shared).**
- **Release: game data stays in the ISO** (agreed 2026-11-04): the launcher finds the ISO (dropped into the
  portable folder, or wherever the player points it, without copying), verifies it by hash as SLUS-21419,
  extracts only what the build needs (the executable and a few system files), and the port reads everything
  else straight from the ISO, as now. No full extraction. A loose-file mod/override folder is low priority (DoC
  has little modding community); texture packs keep their own folder.
  Checked 2026-11-04: no broad mod scene, but an **undub patch** exists (Japanese voices, English text; Surihia,
  Anon, swosho, June 2023) for the US disc and the International version. The launcher should accept a list of
  known-good hashes, including the undubbed US ISO, once we confirm the patch leaves the executable unchanged.
  The International version (Japanese disc, different executable) is a later, separate target.
- **Option: depth of field** (playtester wish, 2026-11-04): a post-processing pass in the GPU renderer (needs
  PCSX2's hardware GS for the depth buffer), tuned once to DoC's depth range, applied before the HUD so
  subtitles / crosshair / menus stay sharp. Optional and off by default, in the settings: an on/off toggle,
  a **strength slider** (how much blur), and modes "cutscenes only" and "always" (focus on what the crosshair
  points at, so aiming isn't hurt). A ReShade route on the DX11 renderer is a
  cheaper first experiment.
- **Option: make HD textures locally** (2026-11-03, potential): ship a tool,
  not a pack. An optional launcher step dumps the textures the game draws
  (from the player's own disc), upscales them on the player's PC with a free
  model (e.g. Real-ESRGAN; check each model's licence), and saves them in the
  PCSX2-style layout the texture loader reads. Nothing derived from the game
  is distributed, as with building from the player's own ISO. Hard parts:
  coverage (only drawn textures get dumped), cleanup (alpha edges, text/HUD,
  tiling seams) and GPU time. Needs texture replacement (PCSX2-style hashing;
  BT3-Recomp has it) and rendering above native resolution first.
- **Speed** (playtester, 2026-11-03): "the speed of everything is atrocious".
  Done 2026-11-04: PCSX2's microVU through kzvu (VU1 went from ~100% of the
  game thread to ~3%; the game thread now waits 75% of the time). Next from Fixer:
  SPU2 (sound), IPU (movies), PCSX2 hardware GS. Earlier candidates (hctp
  compiled VU1, BT3 generator, paraLLEl-GS) stay as fallbacks. See the
  toolkit's docs/other-recomps.md.
- **Missing: opening cinematic, menu backdrop, some menu effects**
  (2026-11-01). The first two are probably video playback (stage 6).
- **Menu offset and missing background** (2026-11-01, against PS2 footage):
  content ~64 px right and ~100 px down; background art and the opening
  movie missing (movies need the IPU MPEG decoder, stage 6). The movie and the backdrop show since 2026-11-06.
- **No audio yet** (2026-10-31): the sound driver runs, but nothing reaches
  the PC's output; stage 6.
- ~~Garbled logo lettering~~: the finished logo (run 87, 120 s) is clean;
  the earlier garbled look was probably the logo mid-animation.

## Decisions

- **Licence: GPL-3.0** (2026-10-30). We build on PS2Recomp's existing runtime instead of writing our own, so the project takes its GPL-3 licence. Code adapted from PCSX2 (also GPL-3) is therefore fine to use.
- **Build:** the repo's `CMakeLists.txt` links PS2Recomp's IOP + runtime libraries with `generated/`, so the PS2Recomp submodule stays unmodified. DoC-specific runtime changes go in `runtime/`.

- **Recomp first, rebuild selectively** (2026-10-31). Considered the
  ProjectCane-style approach (decompile/reverse-engineer and rewrite as C++).
  Staying with static recompilation: playable far sooner, faithful by
  construction, and no game code in the repo. Once it runs, replace individual
  recompiled functions with hand-written C++ via PS2Recomp's game-override
  hooks where features need it (renderer, frame timing, camera, input), using
  the recompiled original as the reference to test each replacement against.

## Open decisions

- **Graphics API.** PS2Recomp's runtime currently draws through raylib/OpenGL. Keep that, or move to Vulkan / D3D12 later.

## Long-term direction (agreed 2026-11-04)

- **Hybrid: recompilation first, targeted decompilation where it pays off.** Reach a playable game and a release with
  the static recompilation. Afterwards, decompile and override only the functions a PC feature needs (true 60 fps:
  timing code; widescreen: camera / HUD; controls: input), through PS2Recomp's function overrides. A full matching
  decompilation is not planned unless a community effort for DoC appears; we would then adopt it piece by piece.
- **Base: possibly PS2Recomp-Fixer later.** Keep taking Fixer's pieces (microVU done; hardware GS, SPU2, IPU next) into
  our tree and testing each on DoC. If we end up carrying most of Fixer, dry-run DoC on Fixer plus our DoC-only fixes
  (alarm syscalls, LoadImage, MulMatrix, CL=0, VCLIP) in a separate folder, compare title / menu / Tutorial /
  prologue with the current build, and switch only if it is at least as good. The toolkit stays documented against
  upstream PS2Recomp.

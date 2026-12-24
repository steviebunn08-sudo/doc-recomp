# Roadmap

Each stage is "done" when it has a checkable result, not just code.

1. **Disc + ELF survey.** Extract `SYSTEM.CNF` and the boot ELF. Record entry point, sections, whether symbols survived, linked SCE library versions, IOP modules (`.IRX`) the game loads, and any overlays.
   *Done when:* `docs/elf-survey.md` exists.
2. **Static recompilation of EE code.** Run `ps2_analyzer`, hand-tune `config/doc.toml` (stubs, skips, function boundaries from Ghidra), run `ps2_recomp`.
   *Done when:* `generated/` compiles with no missing-function errors.
3. **Runtime core.** Memory map (32 MB RDRAM, scratchpad, I/O regs), BIOS syscalls, threads/semaphores, SIF RPC with high-level IOP emulation (CDVD, memory card, pad, sound).
   *Done when:* the game reaches its main loop without crashing.
   *Status (2026-11-07):* stages 1-3 done.
4. **VU0 / VU1.** VU0 macro mode comes from the recompiler. VU1 microprograms need interpreting or recompiling separately.
   *Done (2026-11-04):* VU1 and VU0 micro mode run on PCSX2's microVU through kzvu.
5. **Graphics.** GIF/DMA path into a GS backend (Vulkan or D3D12), then native rendering of the 3D where practical.
   *Done when:* the title screen draws.
   *Done (2026-11-04):* PCSX2's hardware GS (DX11) is the default renderer, so the Vulkan / D3D12 question is moot.
6. **Audio, FMV, input.** SPU2, IPU (MPEG-2 movies), controller mapping.
   *Done for chapter 1 (2026-11-06):* the game's own sound driver (`iopsound.irx`) runs on the emulated SPU2, so no
   high-level emulation of it was needed; the opening movie plays on PCSX2's IPU; a controller works. Below full speed
   the sound is stretched to match the game (patch 0058). Still open: movies after the opening, movie A/V sync (never
   measured), USB keyboard and mouse.
7. **Verification.** Trace-compare against PCSX2 for divergence hunting.
   *Status:* done case by case so far (logs, screenshots, the playtester's PCSX2 runs); no trace-compare tool.
8. **Enhancements.** Resolution, frame rate, widescreen, controls. Last.
   Wishlist (2026-10-30), roughly cheapest first:
   - **Quality control (Armored Wheels, 2026-11-11).** A code-cleaning pass after each chapter's problems are
     cleared; weight trimming (smaller exe and generated code, unused debug paths) only once the whole game is done.
     **The weight trim is the last step before the pre-alpha release** (2026-11-25): after every feature stop, take
     out code that no longer works or is unused and bring the file size down. **Done in stop 78** (2026-12-10):
     installer 47.5 -> 18.4 MB, install folder about 1.9 -> 0.64 GB; see its entry below.
   - **Performance stats box as a setting (Armored Wheels, 2026-11-11).** The corner stats box built for testing
     (`PS2TK_OSD=1`, F9) becomes an option in the settings GUI of the release.
   - **Settings window: started in stop 48** (`runtime/launcher.cpp`, playtester-approved): display, screen
     (multi-monitor, e.g. a TV), resolution (incl. native), disc and HD texture pack (found in the setup folder, or
     Browse), widescreen, stats box, remove blur (stop 51), show at every start (Shift brings it back). Colours
     after the game's menus, no game art. Still to add: the other PC settings as they come (controls,
     audio), checking the disc is SLUS-21419, and a gamepad-driven layout.
   - **In-game menu on Insert: done in stop 49** (Armored Wheels, 2026-11-18; playtester: "Everything looks good").
     The game freezes while it is open; Display / Graphics / Interface / Controls tabs; full screen with a help box,
     or a compact side panel with tooltips; menu opacity slider; restart and quit; stats banner on F1 (compact /
     detailed, Steam's layout). Still to add, from the playtester:
     - **Controls tab pictures: done in stop 53** (2026-11-20, playtester: "good"): the keyboard (the game's own
       keys with Keyboard and mouse on Auto, the PS2-pad keys with it Off), the mouse, and the controller plugged in
       (Xbox, DualShock 4, DualSense, Switch Pro, PS2 when none), drawn from Kenney's CC0 Input Prompts silhouettes
       and glyphs, each button labelled with what it does in the game. **Changing any input and presets: done in
       stop 56** (2026-11-20, playtester: "our new control scheme works"): each key, mouse button and controller
       button can be picked for a drop-down, straight into the game's own settings; controller and keyboard / mouse
       presets, swapped sticks, Zoom toggle / hold, DualSense touchpad as Select. **Stick keys for the keyboard-as-pad: done in stop 55** (2026-11-20, playtester: "It works"):
       W A S D left stick, arrows right stick, I J K L the D-pad, F / R L3 / R3, `settings.ini` `key_*` lines.
     - **Live picture settings in the side panel (later):** upscaler, anti-aliasing, depth of field if we can manage
       it, and lighting that can be changed safely; the side panel is for seeing them change while you set them.
     - **Opening the menu from a controller: done in stop 54** (2026-11-20, playtester: "All good"): the Home
       button (PS / Xbox / Home) opens and closes it; the shoulder buttons switch tabs (since stop 49, now named in
       the hint line); the Controls tab's shoulder buttons are the controller's own glyphs.
     - **Remove blur: done in stop 51** (2026-11-19, playtester-approved): the game's own depth-of-field blur and
       glow, skipped in PCSX2's GS (`patches/pcsx2gs/0006`); PCSX2's patches have no such patch for SLUS-21419 (only
       Gabominated's widescreen one). Later: a strength slider, if wanted.
   - **Download as a small builder (Armored Wheels, 2026-11-18):** like the recent Zelda recomp projects, what
     players download is a small builder that asks where to set the game up and fetches the rest, so the first
     download stays small (with the Quiver Launcher and pre-alpha release items).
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
     charm (SVG → multi-size `.ico`), not traced from the game. **Made 2026-11-25:** `assets/branding/` (three
     snarling heads on a spiked iron medallion, in the game's crimson, black, gunmetal and brass; `app_icon.ico`),
     plus a triple-barrel revolver for the installer's large wizard image. Chosen split: heads = icon, revolver =
     installer art. At runtime the
     launcher can use the real charm texture read from the user's ISO for the
     window/taskbar icon and the Steam shortcut icon.
   - **Fullscreen**: borderless works and is the default since stop 48 (`PS2TK_DISPLAY`, stop 47; black-with-focus
     fixed in stop 48, seen by the playtester). Exclusive cannot be had with the GS in a child window (DXGI refuses it) and falls back to borderless.
     Still to do: a hotkey toggle (Alt+Enter / F11) and the setting in the GUI.
   - **Widescreen / aspect ratio**: done in stop 47, the default since stop 48 (`PS2TK_WIDESCREEN=off` = 4:3; Gabominated's PCSX2 patch values, credited).
     HUD un-stretching is the harder follow-up: the playtester found the widened HUD sized right (2026-11-18) and
     would rather have its text and icons sharper (try the HD texture pack's HUD textures first).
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
   - **Limit Break aims with the camera (optional, requested 2026-11-20).** In Limit Break form the targeting follows
     the way Vincent faces, which has always bugged the playtester. It should follow the aim instead, which is the
     camera: the right stick or the mouse. Not yet investigated; on the fringe, like the sprint.
   - **Keyboard + mouse.** The PS2 game already supports a USB keyboard and
     mouse, so emulate those IOP USB devices from the PC's real input instead of
     remapping onto the pad: native mouse aim comes for free. **Today the USB stack does not run:** the game's
     module loader (its memory manager's RPC, sid 0x800) is cut short on purpose before it finishes unpacking the USB drivers,
     because with them the boot never reached the title (stop 34; `unhandled import usbd:4` at each boot). This item
     starts with running that stack, or emulating `usbd` itself.
   - **Settings GUI** with the usual PC options (Dear ImGui is already in the
     build for the debug panel). Internal resolution and filtering are PCSX2 GS options. Two front ends, one settings file next to the exe:
     the launcher (everything set before the game starts) and an in-game
     overlay on a hotkey (default an F key, rebindable; plus a controller combo
     or guide button). The overlay key is consumed by us, never forwarded to the
     game's emulated USB keyboard. Pause the game while it's open; apply live
     where possible and mark restart-only options. Don't integrate into the
     game's own menus. Style points: theme the overlay and launcher to match
     the game's menus (colours/layout from screenshots; the game's font and UI
     art loaded at runtime from the user's ISO, never shipped).
     **"Remove the game's blur"** (Armored Wheels, 2026-11-18): done in stop 51, the game's own pass (off / depth
     blur / depth blur and glow). **Widescreen, resolution (1080p / 1440p / 4K) and window /
     borderless / exclusive** (stop 47 switches). **Options to include: "Movies off"** (Armored Wheels, 2026-11-06; for speedruns and anyone else who wants it), in
     both the launcher and the overlay (restart-only). It sets the existing `PS2TK_MOVIES=off`, which works today from
     the environment; neither front end exists yet. Before offering it, check it against the movies later in the game:
     so far it has only been run past the opening, and the game's movie call runs the title's function when it is off.
   - **Resolution and higher frame rates.** Internal resolution already works: PCSX2's GS renders at 1-8x
     (`PS2TK_GS_SCALE`, default 4x). Higher internal resolution is the main quality option; a PS2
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
     game already shows keyboard prompts when its USB keyboard is in use. Requested
     again in stop 53 (2026-11-20) as the next stop; the controller detection
     (`ps2tkMenuPadKind`) and Kenney's glyphs (`assets/input-prompts/`) are ready.
     **Done in stop 57 (2026-11-20):** the HUD texture's prompt cells show the last-used device's glyphs for the
     player's own bindings (button_prompts.cpp, patches/pcsx2gs/0009); approved ("99% of the time"). Left: the
     "skip" prompt over the story movies (IPU) keeps the game's glyph; the game's Config and the Controls tab are
     not yet seen to mirror each other in game.
   - **Stick dead zone slider (playtester's ask 2026-11-20). Done in stop 59 (2026-11-21):** one slider per stick
     in the Insert menu's Controls tab, 0-50 %, default 0, round, rest of the travel stretched back; follows the
     physical stick when swapped; settings.ini pad_deadzone_left / pad_deadzone_right (pad_options.cpp). Approved.
   - **Fixed in stop 58 (2026-11-21, PS2Recomp patch 0071):** ~~opening movie bounce and flicker~~. Not new in
     stop 57: logs from stops 40-55 show the same state. After a GS hitch of more than a field the EE caught up with
     fields back to back, filled the GS queues and then ran at the display's rate 10-90 ms behind its timeline for
     the rest of the movie. The EE scheduler now notices that (late fields while waiting on full GS queues at full
     display rate) and waits the lag out once. Playtester approved ("smooth").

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

- **Opening movie shown as two half-height copies (GitHub issue #3, 2026-12-22, a player):** 3440x1440 ultrawide,
  RTX 5090, scale 8 with FXAA, HD pack. The screen showed all 448 rows of the movie's split-field buffer (both halves
  stacked) instead of the woven picture, at the movie's 4:3 width. **Not reproduced here** (2026-12-23: dev build and
  the installed 0.1.4; borderless and windowed; GS pictures at both field parities; a press and a skip mid-movie; the
  keyboard plugged in): every field whole. No code path in patch 0002 or the present shows 448 rows; the game showing
  its buffer in frame mode (SMODE2.FFMD 0) would. The playtester's lead: the earlier short doubling that then settled
  (the stop 58 bounce, the stop 69 late fields), so next try `PS2TK_TEST_GS_STALL=<field>:<ms>` during the movie. An
  F8 capture from the reporter would show SMODE2 and DISPFB per field. Scripts in `out/i3` (local).
- **Fixed 2026-12-24 (stop 87, patch 0082): the music loop** (~~sound loops after a Phoenix Down revive, stop 71; again in
  chapter 3, 2026-12-23~~). A thread of the game's sound driver was interrupted where the driver had switched interrupts
  off; see stop 87 below. The chapter 3 loop is proven from its memory dump. The shorter loop after a revive (stops 71
  and 73, which recovered by itself) was never caught with a dump: probably the same cause, not proven. If any sound
  loops again: F7, and a run with `PS2TK_SPU2_VOICE_LOG=1` and `PS2TK_SPU2_STREAM_LOG=1`.
- **Two shots blended at the cut into the Dragonfly GL intro (stop 71, 2026-11-30, playtester):** like the opening
  movie before stop 44, for a moment. The F7 replay shows a clean cut (every other field, before the present), so
  it is a single field or made in the present. Not yet compared with PCSX2.
- **Fixed 2026-11-05 (patch 0048):** ~~Gameplay controls broken (2026-11-04, playtester).~~ Cause: `sqrt.s` read $f0 instead of its operand (357 sites). Original report: Vincent
  drifts left by himself; the left stick does not move him (Y only starts a
  step animation); shots go straight up whatever the aim; the red reticle
  shows only now and then; camera rotation works. Host pad was fine
  (`PS2TK_PAD_LOG=1`) and the bug stayed with `PS2TK_VU0=builtin`. The playtester has since played the whole of
  chapter 1.
- **Fixed 2026-11-05 (function map):** ~~Hangs at the first autosave (stop 31).~~ Cause: `tools/find_functions.py` read a data table inside `.text` (0x2df694..) as `jal` instructions, which cut the save routine at 0x23FFD8 into one-word functions. One sat on a branch delay slot, so the code after it (0x24001c) had no entry and save thread 6 died; thread 10 then polled the save slots forever. The finder now rejects a `jal` whose delay slot does not decode or whose target is the delay slot of a call or conditional branch (12 false starts gone, none added). Playtester: the level carries on past the autosave; the log shows one 14256-byte write to `scene000`, which changed on disk.
- **Fixed 2026-11-06 (code overlays, patch 0054):** ~~First level's final boss does nothing (stop 33).~~ Cause: its AI is in a code overlay the game loads from the disc at runtime, and the recompile only knew the ELF, so the entry ran the title's function. `tools/recomp_overlays.py` now recompiles the overlays and `runtime/overlay_swap.cpp` swaps them in. The playtester beat the boss. Temporary saves made before the fix keep it idle.
- **Fixed 2026-11-06 (stop 34):** ~~Boot overlay not run.~~ Overlay f68b7a81 is the game's movie player; its
  (2, 1) entry is movie id 2, the opening. Since stop 34 (patch 0055) the port's IOP can stop and load the modules it
  swaps, so it runs like the others (`NO_SWAP` in `tools/recomp_overlays.py` is empty).
- **Other code overlays untested (2026-11-07):** 18 overlays are recompiled and swapped in, and two have run in any
  log: the movie player (f68b7a81) and Dragonfly GL's AI (3a7b196a). Watch for `[overlay]` and `missing-target`
  lines when a new boss or scene misbehaves, and record each boss in the toolkit's Boss AI tracker.
- **Map general enemy AI (later, after stop 33; requested 2026-11-05):** record the first level's enemy types and how their AI runs, so they can be worked on if needed. The playtester can replay the level for a capture. Starting point: the object table in the toolkit's stop 33 notes.
- **Saving icon barely visible (2026-11-05, playtester):** the playtester thinks it does appear and the save is just too quick to see. Each save finishes within a frame or so because card calls complete immediately in the port. Polish only: card calls could be made to take a realistic time.
- **Game and Claude desktop closed together during that playtest (2026-11-05, playtester):** the game's log stops mid-play with no error at 18:28:28 after 60 fields/s throughout; Windows has no crash record or GPU reset for it. The game was started from the Claude app, so it most likely went down with the app, but that is not proven. Watch for it in later playtests. Playtester, 2026-11-07: it has not happened again.
- **Fixed 2026-11-05 (stop 32, no PS2Recomp patch):** ~~No settings window on New Game.~~ Config is a first-run screen, and the port's card already held a save from 2026-11-01, so it was skipped. With an empty card it opened, but OK then froze the title screen: 7 "potential self-modifying code" nops from `ps2_analyzer` in `config/doc.toml` had removed plain stores, and one left a stale pointer that was deleted twice. All 7 removed; the playtester confirmed the fix.
- **Fixed 2026-11-05 (patch 0051):** ~~Rainbow soldiers (stop 30).~~ Cause: VIF1 UNPACK skipped CL=0 fills, which read no source data but write ROW/COL, so the colour slots kept stale skinning normals. Playtester: no rainbow colours from the rooftop to the first autosave.
- **Fixed 2026-11-05 (patch 0050):** ~~Vincent clips through the first ladder (stop 29).~~ Cause: the runtime's VIF0 UNPACK skipped 16/8-bit formats and mask/mode and ended packets at MSCAL/MSCNT, so the game's collision data never reached VU0 and the head-height wall test after each rung found nothing (climb-off after one rung).
- **Fixed:** ~~Red flash for a few frames on scene changes / loads.~~ Gone in the playtest of 2026-11-05, and the playtester confirmed on 2026-11-06 that it is solved. Probably the FPU / VU0 fixes in patch 0048 (not proven).
- **Fixed 2026-11-06 (stop 35, patches 0057, 0058):** ~~screeching and beeping in menu and gameplay sound~~ and the slow,
  crunchy gameplay sound that was left after it. The playtester confirmed that menu music, movies, cutscenes, dialogue and
  gameplay sound are right. Sound is on by default now (`PS2TK_AUDIO=off`).
- **Fights run below 60 (stop 36, measured 2026-11-07).** The Dragonfly GL fight runs at a median of about 55
  fields/s, and the playtester's fights at 45-57. Below 60 the sound and the game both run slow. Like-for-like
  scripted runs on build 9b01edf (8 runs, minimised, sound and movies off; full account in the toolkit's game note,
  stop 36) show:
  - **Stop 34 did not slow fights by 3 fields/s.** At 1x, today's fight medians are 55.0 and 56.4; the same fight
    before stop 34 was 57.0. The gap is at most about 1 field/s, the same as between two identical runs today.
  - **4x resolution costs about 1 field/s** (4x medians 54.5-56.0). The renderer thread is idle about 65% of the
    fight, so lowering the default would gain little.
  - **The field-offset fix does nothing for Dirge and costs about 1.5-2 fields/s.** It never changed a single
    command from boot to the end of the fight: Dirge's fields carry no half-line offset there. With it off
    (`DOD_GS_FIELD_OFFSET=keep`) the fight's medians are 56.6 and 56.9.
    **Done (stop 37, 2026-11-07, with the playtester's OK):** off by default (`DOD_GS_FIELD_OFFSET=fix` turns it on).
    Fight medians 55.4 and 56.5, against 54.5 and 54.7 before: about 1-2 fields/s more.
  - **The game thread is the limit.** It is never idle in the fight. It waits for the renderer 5-7% of the time,
    mostly because the game reads GS memory back 150-220 times a second and each read waits for the renderer
    to catch up. Its own time: recompiled game code 30%, the IOP and SPU2 11%, function lookups (hash maps) 9%, VIF1
    5%.
  - Next, cheapest first: ~~field-offset fix off by default~~ (stop 37), the IOP/SPU2 on its own thread, direct
    lookup tables, fewer readback waits, LTO/PGO on the generated code.
  - **Stop 38 (2026-11-07, patch 0059): the IOP/SPU2 thread works but is off by default.** `PS2TK_IOP_THREAD=on`
    takes the fight from a median of about 56 to 60 fields/s (5 of 5 runs, lowest 58.8). Still open before it can be
    the default: with movies on, the playtester got no menu after the opening movie (scripted runs had movies off).
    Then the playtester's listening test.
  - **Stop 39 (2026-11-11, no patch): that hang could not be made to happen again; cause not found, thread still off.**
    16 scripted boots with the thread on and movies on reached the menu, and so did the playtester's 11-minute run
    (three movie plays, "menu and sound fine", median 60 fields/s). The 2026-11-07 log shows the movie player waiting
    for its last pictures to leave the display queue, which depends on the vblank and GS FINISH interrupts, not on
    the IOP. `PS2TK_THREAD_DUMP` (new) will name the broken link if it comes back. **The playtester chose to make the
    thread the default (patch 0060); `PS2TK_IOP_THREAD=off` is the way back.** Open: the cause of that one hang.
- **Fixed 2026-11-13 (stop 41, patch 0063):** ~~no subtitles in movies, and pausing a movie froze the picture without
  the pause screen~~. The movie player draws both in the GS's second drawing context and relies on
  `sceGsResetGraph` having reset the GS (it never sets that context's screen offset); the port's stub did not reset
  it, so they were drawn off screen. Playtester confirmed on the prologue movie. The thin strip at the bottom edge was fixed in stop 43.
- **Fixed 2026-11-16 (stop 42, patch 0064):** ~~repeated words in movie sound~~. The SPU2 ran on the IOP's own time,
  which gains about 1.4 % on the EE's during movies (the stream module waits inside its RPC handler). Sound outran the
  movie's stream, the player's 1 s sound ring ran dry and the SPU2 replayed a 256 ms stretch. The SPU2 now follows the
  EE's clock. Playtester confirmed on the opening and prologue movies.
- **Fixed 2026-11-17 (stop 43, `patches/pcsx2gs/0001`):** ~~a thin strip at the bottom of story movies, showing the
  colours of the picture's top~~. The movie player draws each picture as single dots. Above 1x, PCSX2's DirectX 11
  shader grew each dot upward, so the whole movie sat one line too high and each field's last line showed the other
  field's first line. The opening movie hid it behind its black bars. One sign changed in PCSX2's shader (upstream
  PCSX2 has the same code). Playtester confirmed on the prologue movie.
- **Fixed 2026-11-17 (stop 44, `patches/pcsx2gs/0002`):** ~~story movies vibrate up and down~~. The movie player keeps
  each (progressive) picture as its two fields one above the other in one buffer and shows them in turn. The port
  never sets SMODE1/SYNCV as the BIOS's SetGsCrt does, so PCSX2's GS took the signal as not interlaced and stretched
  each half over the same lines: the picture hopped half a line every field. PCSX2's GS now weaves both halves into
  one whole picture each field (twice the vertical detail too). Playtester: "No shake now" (first seconds of the
  opening movie). Not yet looked at by the playtester: a whole movie, the prologue's subtitles and pause screen.
  Possible follow-up: set SMODE1/SYNCV like the BIOS (would change how PCSX2 treats every interlaced picture; check
  gameplay and the chapter 1 cutscene shake with it).
- **Closed (stop 45, 2026-11-17, patches 0065-0066):** ~~vehicle jitter in chapter 2 cutscenes~~ (truck before the
  jump): the original game does it too (playtester's PCSX2 recording, measured the same way: uneven truck steps;
  playtester: "about the same"). Found on the way and fixed (0066): the sound DMA address stood still inside each
  streamed-sound block, so the game fed its stream in bursts every ~10 frames. Possible later polish (not the original
  look): smoothing cutscene vehicle motion would need the 60 fps / decomp work.
- **Done 2026-11-18 (stop 46): HD movies.** `PS2TK_HD_MOVIE_DUMP=<folder>` saves each movie that plays from the
  player's own disc (lossless FFV1 + PCM, `movie_NN_original.mkv`); the player upscales it offline; `movies_hd\movie_NN.*`
  next to the exe then replaces movie NN, frame for frame, drawn over the game's own picture at the upscale before its
  subtitles and pause screen (`runtime/pcsx2gs/hd_movies.cpp`, `patches/pcsx2gs/0003`, patch 0067). Verified with 4x
  test files of the opening and the prologue (every frame on time; subtitles, pause and skip in step). Original movies
  now show each picture whole. Putting upscaled movies back into the disc files cannot work (the game's player shows
  at most 640x448; the streams are encrypted and checksummed). Nothing derived from the game is shipped.
  **Release:** the launcher should offer "save movies" (on while playing, or a pass through the Extra Features movie
  list if the game has one) and a `movies_hd` drop-in, with a pointer to free upscalers.
- **Done 2026-11-18 (stop 47): true 16:9 widescreen and the resolution targets.** `PS2TK_WIDESCREEN=on` widens the 3D
  view with Gabominated's PCSX2 patch values (two RAM values rewritten at every vertical blank, two instructions in
  0x40C570 through a second copy of that function in the function table) and shows the picture at 16:9; movies stay
  4:3 between black bars (GS-thread ordered aspect switch). Playtester: "pretty much right", HUD sized correctly.
  `PS2TK_RESOLUTION=1080p|1440p|4k|WxH` sizes the window and picks the GS scale (3 / 4 / 6 at 16:9);
  `PS2TK_DISPLAY=borderless|exclusive` (not yet tried by the playtester). All off by default until the playtester
  chooses the defaults. HD movies land at 640x448 x the GS scale (1920x1344 for 1080p, 2560x1792 for 1440p,
  3840x2688 for 4K), shown 4:3 at full height.
- **Fixed in stop 48 (playtester: "Gone"; `patches/pcsx2gs/0004`):** the seam below was the last batch of a half's
  points (16,384 to a draw) still pending at vsync; PCSX2 skips a pending draw that misses the buffer on DISPFB, but
  the weave (0002) shows the other half too. With the weave on it now always flushes.
- **Was pinned (playtester, 2026-11-18): a seam that flickers at the right edge of movie pictures** at 1080p (GS scale 3,
  widescreen on): in the F8 captures (`out\s47\keys`) a step in brightness on 16-pixel block edges at native columns
  576-624, on some frames and not others. Neither causes it: the 4x capture without widescreen (mD) has the same steps at the same native columns (592,
  624), so it was there before stop 47; compare with the PCSX2 recording next (it may be in the original decode). The A/B
  captures of the opening movie are in `out\s47\ab` (mA wide+3x, mB 3x, mC wide+4x, mD 4x).
- **Next (playtester's order, 2026-11-21, after stop 63; updated 2026-11-24), each in its own fresh session:** ~~FOV~~
  and ~~depth of field~~ (both done in stop 64, below; plan: [plans/fov-and-depth-of-field.md](plans/fov-and-depth-of-field.md));
  then ~~texture dumping~~ (done in stop 65, below); then ~~the Rogue Galaxy settings comparison~~ (done in stop 66,
  below; [plans/rogue-galaxy-comparison.md](plans/rogue-galaxy-comparison.md)); then ~~bug reports~~
  ([plans/bug-reports.md](plans/bug-reports.md), steps 1-5 done in stops 66-72); then **an installer and a proper launcher exe** (below).
- **Planned (Armored Wheels, 2026-11-24), after the Rogue Galaxy comparison: an installer and a proper exe that
  needs no PowerShell.** Today setup and build run through `scripts\setup_windows.ps1` and the other `.ps1` scripts.
  Players should get a normal Windows installer (or the small builder from item 8) and a real `.exe` that does the
  setup itself (find and check the ISO, fetch, recompile, build, launch) with its own window and progress, no
  PowerShell window, execution-policy prompt or script to run by hand. The `.ps1` scripts can stay for development.
  **Plan and a draft Inno Setup script:** [plans/installer-and-launcher.md](plans/installer-and-launcher.md),
  `installer/doc-recomp.iss`. **Art is ready (2026-11-25, `assets/branding/`):** `app_icon.ico` (the three heads) embedded in the exe and the
  installer; the revolver as Inno Setup's `WizardImageFile` (`installer_banner_*`) and the heads as its
  `WizardSmallImageFile` (`installer_small_*`), at 100 % and 250 %. All original art, made for the project.
- **Done 2026-12-24 (stop 87): the music loop (patch 0082, IOP).** Playtester, chapter 3: the music repeated 1-2 tones
  for ever and no new sounds played, while the game ran on at 60 fields/s.
  - **Cause (from the memory dump taken during the loop):** the sound driver queues what it sends to the EE in a
    128-entry ring, with interrupts switched off while it does (CpuSuspendIntr). Our IOP emulator only stored that flag:
    its 256-instruction slices, the SPU2's DMA interrupt and the EE's requests all got in. The sound thread read the
    ring's head, the music stream's interrupt (about 6 a second) queued its two messages at that place, and the thread
    then stored the old head + 1, a filled slot: the driver takes the ring for full from then on and drops every message.
    The EE hears nothing more, uses up its 256 command credits, waits for more while holding its sound lock, and nothing
    feeds the music: the SPU2 replays the last 64 KB (0.34 s).
  - **The Insert menu plays no part in this** (the old lead): it is chance, one interrupt in a window of 14 instructions.
    The menu was not tried for long on the old build; with the fix, four 45 s pauses are fine.
  - **Fix:** nothing runs inside such a section: other threads, DMA interrupts, timed callbacks, hardware timers, the EE's
    requests, module loads. The thread and request part is from PS2Recomp #359 (David Alen), the rest is ours.
  - **Reproduced on demand** with a test build (not kept) that let one interrupt arrive at that instruction in Kalm:
    without the fix the ring was stuck at once, as in the dump, and with shooting the loop started within about 7 s and
    stayed (18,396 pulls in a row, 64 pulls = 0.34 s back). With it, 100 such interrupts and the same shooting: nothing.
  - **Checked with the fix:** four 45 s Insert menu pauses, a death with a Phoenix Down revive and the fight around it
    (Kalm), and the installed copy, rebuilt in place: the music goes on. All six IOP test programs pass; the new one
    (`iop_critical_section_tests`) fails without the fix. Scripted runs, sound recorded and compared, not listened to.
  - Left: the playtester's own play, chapter 3 above all. Not in the 0.1.5 installer made on 2026-12-23.
- **Done 2026-12-23 (stop 86): the two slowdowns in players' 0.1.4 logs measured; supersampling now warns (not
  released yet).** Measured on an i9-12900KF and RTX 4070 SUPER (`out\s86`, scripted, window 1440p). *Supersampling 2x*
  is the GS scale doubled and costs exactly that: in level 1 (prologue cutscene, then a fight) the card is busy 18-19 %
  of the time (90th percentile) at scale 4, 32 % at 6 and 49-53 % at 8, peaks 22 / 38 / 58-67 %; the game thread is
  unchanged (430-480 ms of every second), so this is the graphics card alone. A 4060 or 5060 has roughly 40-50 % of
  that card, which is the 50-55 fields/s and "300-800 ms waited on full GS queues" players logged at scale 8. *The
  opening movie* (id 11) is the CPU: it keeps the game thread 87 % busy (gameplay ~45 %), at 60.0 fields/s whether
  scale 2 or 8 and vsync on, off or fast; held to the CPU's E-cores it drops to 35-37. In the logs every Zen 3 CPU
  (5800X3D, 5950X, 5700X) played it at 53-57 and 13th/14th-gen Intel and Zen 4 at 60, at 120-240 Hz alike.
  **Changed** (the owner's choice of three): the settings window's supersampling labels name the card it needs and 4K
  says it is for 4K screens; the Insert menu's Graphics tab gives the GS scale supersampling draws at and, while the
  card falls behind (5 of the last 10 seconds with 100 ms or more waited on full GS queues and under 58 fields), says
  so; the first time in a run a note names the cure and the log gets a `[gpu]` line. **Left:** the movie on Zen 3, its
  own stop (a build with symbols, then profile; the game thread also spends time in C++ unwinding and VU status
  polling during it); the "Recommended for this PC" button.
- **Done 2026-12-20 (stop 85): the PAL fade after the difficulty menu draws cleanly (not released yet).** The game
  sends its faded menu picture (448x512, 24-bit) back to the GS each field in two parts made by `sceGsSetDefLoadImage`;
  our stand-in counted 24-bit pixels as 4 bytes, and the 448x312 part's IMAGE size overflowed its 15-bit field, so only
  about 26 of its rows arrived. Patch 0079 counts 3 bytes (PSMCT24, PSMZ24), for the Exec load and store calls too.
  **Checked:** PAL fade like PCSX2's and the first movie after it; US fade and first movie unchanged. Details:
  [plans/other-regions.md](plans/other-regions.md).
- **Done 2026-12-17 (stop 84): the European disc runs, and the port's menus speak five languages (not released yet).**
  *PAL* (SLES-54185): one config folder per release, `tools/match_functions.py` (finds the US addresses in another
  executable), `runtime/doc_region.h`, a table of known discs in the launcher, patches 0077 and 0078 (50 fields a
  second, the console's language). It boots, plays its movies and reaches the first level, behind
  `DOC_ALLOW_REGIONS=1`. Results and what is open: [plans/other-regions.md](plans/other-regions.md). *Menus:* the
  settings window and the Insert menu follow Windows' language (English, French, German, Spanish, Italian;
  `PS2TK_LANGUAGE` overrides). Reports and GitHub issues stay in English. Every language was looked at in the settings
  window and, one or two tabs each, in the Insert menu. **Left:** a native speaker's look at the texts; the
  launcher (DoC Recomp.exe) and the installer are still English; the keyboard pictures show the US layout.
- **Done 2026-12-14 (stop 83): a laptop picture in the Controls tab (not released yet).** Asked by the playtester "to be
  thorough" after running the port on an older Ryzen laptop. A "Keyboard picture" choice (Auto, Desktop, Laptop;
  `keyboard_picture=` in settings.ini) shows a laptop keyboard (no number pad or navigation block, a shorter function row
  ending in Insert and Delete, Fn, half-height arrows) and a trackpad in place of the mouse. Auto picks the laptop when
  Windows reports a battery and a HID touch pad (usage page 0x0D, usage 0x05). Keys keep the desktop picture's names, so
  labels and drop-downs work as before; the trackpad's click, two-finger tap and two-finger swipes are mouse rows that can
  be changed. This port's keys also answer to Ctrl+M (the menu, for keyboards without Insert), Ctrl+1 (F1), Ctrl+7 (F7),
  Ctrl+8 (F8) and Ctrl+0 (F10); those keys do not reach the game while Ctrl is held (not with Alt: AltGr). Files:
  `runtime/pcsx2gs/controls_diagram.cpp`, `ingame_menu.cpp`, `pcsx2gs_glue.cpp`, `runtime/usb_hid_host.cpp`,
  `runtime/launcher.cpp`, `runtime/ps2tk_settings.h`. **Checked:** the playtester looked at the laptop picture on the
  desktop PC ("looks good"); on a friend's laptop earlier the trackpad played like a mouse, better with semi-auto aiming.
  **Not checked:** the two-finger swipe as the wheel (raw mouse input may not carry it), the Auto detection on a real
  laptop, the Ctrl keys on a keyboard layout with AltGr, Windows' touchpad-while-typing setting.
- **Open 2026-12-23: the Quiver listing's one review reports performance problems, with both the video (movies) and
  the game.** Quiver had already set up the listing's library art, so our upload of `3a46444`'s art is cancelled. The
  cause is not known yet: the next step is players' logs from the mailbox (fields per second, GS wait, VBlank lateness,
  GPU, resolution, HD movies, texture pack). Tracked in [plans/launcher-submissions.md](plans/launcher-submissions.md),
  "Player feedback on Quiver".
- **Done 2026-12-14: the build-tools step without tar.exe and past a virus scanner (from 0.1.3 player logs; not released
  yet).** Two first builds stopped at "Getting the build tools": a Steam Deck on a trimmed Windows 10 (build 19045) had no
  `System32\tar.exe`, and a laptop got "Could not move llvm-mingw into place: Access is denied" (a scanner or the search
  indexer holding the newly unpacked files; a later Try again worked). Now `launcher/unpack.cpp`: the launcher tries
  Windows' tar, then a bsdtar on PATH (GNU tar, as in Git's `usr\bin`, is skipped: it reads `C:\...` as a remote host),
  then unpacks in-process with miniz 3.0.2 (MIT, `launcher/third_party/miniz`, in `installer/THIRD_PARTY.txt`) and a small
  tar reader for the Python `.tar.gz`; long paths go through `\\?\`. The move retries for about 12 s, then copies and
  deletes what it can (left-over `*.unpack` folders go at the end of the step or a later start), and if a file cannot even
  be read it says a scanner or Windows Search holds the files and to try again or add the folder to the exclusions. The
  build log's tar line kept its `-xf` (the Windows folder is `<windows>` now instead of a `<folder>` that ran on to the next
  quote). `DOC_TEST_NO_TAR=1` skips tar, for tests; `unpack_test.exe` unpacks one archive or moves a folder while it holds
  a file. **Checked:** all four archives unpacked in-process match Windows' tar file for file (8032, 9483, 1 and 3378
  files; 14, 16, 0 and 6 s against 2-4 s for tar); a fresh folder built the game with `DOC_TEST_NO_TAR=1` (tools 29 s,
  built in 2:50); a move with a file held 3 s waited and renamed, held throughout copied (one held file left, deleted
  later), locked against reading failed with the message; `log_report_test` all right. **Not checked:** a real Windows
  without tar, a real scanner.
- **Done 2026-12-14 (stop 82, boot "stall"): no false stall report at the SQUARE ENIX logo (not released yet).** Three of
  four sessions of one player's 0.1.3 logs had `[stall] no runnable EE thread for 5.0s` at boot (threads 1 and 3 in
  `wait=external(rpc/dma)`), right after `[kbm] keyboard and mouse found (a click)`, so a click before the game's USB
  set-up looked to blame. It is not: the playtester's own logs from 2026-12-10 and a run here with no click at all have it
  too, and the game never stops. The logo loop (thread 3, 0x2439B8) draws a pass, sleeps `DelayThread(14400)` and waits
  for VSync, for 480 passes (about 8 s with the fades; state word 0x46A53C goes 1 -> 4, never 3, so it always runs to
  the end); the main thread polls that word with `DelayThread(12800)` (0x2454E8). Pictures every 30 fields show the logo
  fading in, holding and fading out on time, VBlanks and GIF packets go on at 60 a second, and both threads call
  DelayThread dozens of times a second throughout. The watchdog looks every 500 ms and each look found both asleep in a
  delay, so it called the hold a stall; the `[kbm] answering` line simply comes next, when the game sets up its input
  after the logo. **Fix:** `runtime/delay_thread.cpp` counts DelayThread calls and `runtime/stall_watchdog.cpp` takes a
  call since its last look as progress; the label `external(rpc/dma)` is now `external(delay/movie)` (DelayThread and
  MPEG waits are its only users). **Checked:** a boot with no input and one with keyboard and mouse plugged in from the
  start (`PS2TK_KBM=on`, the state a click during the logos makes) log no `[stall]` and reach the opening movie. **Not
  checked:** a real click during the logos (a background click does not reach the port's foreground check), and the
  logo's length in PCSX2 (no recording starts at boot; the loop's 480 passes are the game's own).
- **Done 2026-12-14 (stop 82): the logs players send say more (not released yet).** The first ten player logs (read
  2026-12-14, kept off the repo) left two "closed by force, ended with 1067" logs under "errors" with nothing to go on
  (1067 is not from our code), and a low-end integrated GPU that logged a GS backlog every second with vsync on but not
  with vsync fast/off, with no refresh rate to judge it by. Now every log with PC lines has `display:` (the refresh rate of
  the game's screen), `install:` (installer / RecompLauncher / Quiver Launcher / zip) and `fields per second:` (average,
  worst minute, slowest second, from a new once-a-minute `[fields]` line in `runtime/pcsx2gs/dod_pcsx2_gs.cpp`). "Errors
  only" after a crash, a freeze or a forced close also sends the PC lines and the log's last 40 lines, still cleaned; its
  label lost "no PC details", so a player who chose it before keeps the old log until they choose again
  (`send_logs_wording=2`, kept by the settings window and the Insert menu). Plan note: [plans/log-collector.md](plans/log-collector.md).
  **Checked:** `log_report_test` (new cases for each kind, the old "errors", the tail, the summary), one sample of each kind
  read by eye (`log_report_test --samples`), launcher and the three runtime files compile. **Not checked:** a real game
  session writing `[fields]` lines, the choice window's longer text on screen, and a log through the mailbox.
- **Done 2026-12-11 (stop 81): ready for Quiver Launcher and RecompLauncher; nothing is sent yet.** The rules of both, what
  fits, and the finished text for every field are in [plans/launcher-submissions.md](plans/launcher-submissions.md);
  Armored Wheels sends the forms. Quiver runs our installer as it is, pre-release or not. RecompLauncher never runs
  installers, so it needs the new `scripts/make_zip.ps1` (the installer's files plus `installer/recomplauncher.json`).
  Both skip folders called `cache` when they look for saves, so `cache/mc0` has to be named to them.
  **Fixed in 0.1.3:** the uninstaller asked about the saves even in a silent uninstall, while Quiver was
  throwing the folder away; no update is offered on the start from the setup's last page; the update check is off
  under RecompLauncher too (`RECOMPLAUNCHER=1`).
  **Checked:** old and new uninstaller side by side, the launcher's starts against a local server, and a whole game build from
  the zip. 0.1.3 published 2026-12-11 (installer and zip, checksums in `docs/releases/0.1.3.md`); a silent update from 0.1.2 on a test copy
  rebuilt and started the game, settings kept, nothing sent. **Not checked:** an install through either launcher, and the
  update on the main copy (its log question is still the owner's to answer).
- **Done 2026-12-11 (stop 80): logs from players who choose to send them (0.1.2).** The mailbox is online on the owner's
  Cloudflare account ([mailbox/README.md](../mailbox/README.md)); one real log was sent, read and deleted. Plan: [plans/log-collector.md](plans/log-collector.md); for players: [privacy.md](privacy.md).
  **What it does:** the launcher asks once (nothing / errors only / when it goes wrong / every session) and stays in the
  background while the game runs. When the game ends it looks at how (`runtime/crash_note.cpp` writes crashes into the log,
  the stall watchdog writes freezes: every thread waiting, or nothing drawn, for 20 s), takes names and folders out, and sends plain text. The choice is also in the settings
  window and the Insert menu (Report). A copy of each sent log stays in `sent-logs` for 30 days and can delete the original.
  **Receiving:** `mailbox/worker.js`, a Cloudflare Worker with a D1 database, write-only for players, read with a password,
  limits per sender and per day, all deleted after 30 days.
  **Checked against a local mailbox:** all four choices with a normal end, a crash, a freeze (the game's
  thread stopped on purpose), a forced close and a failed build;
  changing the choice while playing; no internet, a server error, a server that hangs; the exact bytes; deleting; Restart.
  The players' kind of build too (llvm-mingw, 2:29). **Not checked:** a player with only a controller at the question.
- **Done 2026-12-10 (stop 79): the update check, and the port made ready for its public page (0.1.1).**
  **Update check** (`launcher/update_check.*`, `doc_launcher.cpp`): before it starts the game, at most once a day and
  waiting 4 s at most, the launcher asks the GitHub releases API of doc-recomp for a newer version. It shows the
  release's "What is new", warns that the game is rebuilt, and only then downloads the installer, checks its SHA-256
  (the `digest` GitHub gives with the file) and runs it silently over the install; the new launcher then rebuilds the
  game. Settings window: "Look for a newer version once a day" (`update_check=`) and "Check for updates". Off for a copy
  installed by Quiver Launcher, which updates by itself. The version is in the `VERSION` file, and is now in the window
  title, the bug reports and `payload.txt`.
  **Also:** the hardware check requires AVX2 and FMA (kzbridge is built with them; AVX-only processors passed before);
  the licence texts of every library in the installer (`installer/licenses`); a README for players, with the long one
  now [developer-notes.md](developer-notes.md), and `CREDITS.md`; the pictures zip of a bug report is kept until
  the developer asks for it in the issue (no contact details are published).
  **Checked:** 0.1.0 -> 0.1.1 over the main copy (saves, textures and movies unchanged, built in 2:43); the updater
  against a local server with a pretend 0.1.2: no, a wrong checksum, no connection, and the whole update.
  **Not checked by a person:** sound, controls, a fight, HD textures and movies since the weight trim.
  **Rules for a release** (the updater relies on them): tag `v<version>`, marked as a pre-release,
  `DoC-Recomp-Setup-<version>.exe` attached, a "## What is new" heading in its text (kept in `docs/releases/`).
  **Quiver Launcher: parked** (Armored Wheels, 2026-12-10: later; reopened in stop 81). Version 4 installs Inno Setup installers itself, so
  ours should work; it needs the public repo, a release, and a submission on its site by the owner, which asks how much
  of the project is made by AI. Its uninstall deletes the whole folder, saves included (it keeps its own save backups).
- **Done 2026-12-10 (stop 78): the weight trim, the last pass before the pre-alpha.** Nothing new in the game; things only came out. **Dead code:** in `runtime/` (about 1,000 lines) the `DOD_*` rows that did nothing here, Dawn of Dreams' field-offset fix and story-movie cadence (its stream scan ran on every packet), `ram_dump.cpp`, `movie_audio_diag.cpp` and the comparison switches of single stops; in PS2Recomp the same (patch 0076, about 750 lines: its header lists every switch); README rows removed. **Kept:** logs, stats banner, F7 / F8, texture and movie saving, and the old software GS as the safety net when `pcsx2gs.dll` cannot start (the playtester's choice; only its test switches went, `PS2TK_GS=soft` too). **Size:** PS2Recomp's debug panel (ImGui, behind the GS window) is off; the function names go into `doc_recomp.pdb` next to the exe (lld `--pdb`); the FFmpeg package in the payload holds only the 15 DLLs the game loads and 5 import libraries (13 DLLs gone), stored uncompressed so the installer's LZMA gets at it; PS2Recomp's analyzer, tests, studio, recompiler source and Vita parts stay out of the payload; after a build the launcher deletes `build`, `src\generated*`, `src\out`, `src\game`, and it takes the other processors' targets, lldb, clangd, Tcl and help out of the tools. Compiler flags were left alone (`-Os` would save 9 % of the exe but costs speed). **Before -> after:** installer 47.5 -> 18.4 MB; install folder about 1.9 GB -> 0.64 GB (tools 965 -> 432 MB); exe 96.3 -> 90.6 MB; DLLs next to it 33 -> 20; payload 88 -> 62 MB. **Checks:** silent install + build in a fresh folder; unattended runs there: title, the new-game menu, the chapter 1 Kalm save in gameplay and the chapter 2 Wastelands save with its cutscenes, 60 fields/s; the setup over the playtester's install twice: rebuilt in 2:34, 2:59, saves and settings unchanged. The first one brought the 13 old DLLs back out of the old `build` folder, so an upgrade now clears it. The playtester skipped the playtest ("Any issues we encounter, we can fix through an update"), so **not verified by a person:** sound, controls and a fight on the trimmed build. **One main copy (the playtester's ask):** the installed one in `%LOCALAPPDATA%\Programs\DoC Recomp` now has their saves, settings, HD textures, HD and saved movies, reports and screenshots; `out\game` stays for development only. **Private set-up zip (installer plan 3b):** `scripts\make_private_bundle.ps1`. **Next:** the pre-alpha release page (Quiver Launcher) with the launcher's update check.
- **Done 2026-12-10 (stop 77): the installer, `DoC-Recomp-Setup-0.1.0.exe` (installer plan, "steps once decided" 3).** Inno Setup 6.7.3 (winget, user scope; `iscc installer\doc-recomp.iss`, 10 s, about 46 MB). The wizard: welcome, a short licence page (`installer\license_page.txt`; the full GPL-3 is installed as `LICENSE`), folder (always shown: Inno 6 hides it on a reinstall by default, which sent the playtester's first try into a test folder), the disc (filled in from an earlier `settings.ini`), Start menu / desktop / Add to Steam, ready, install, then a **hardware-check page**: `DoC Recomp.exe --check --report <file>` (new `--report`: the text into a UTF-8 file instead of a message box; exit 0 / 1 / 2), shown as RTF with a green tick, amber ! or red cross per item (the playtester's ask; plain text was black on the dark page); a "cannot run" result unticks "Build the game now". `[InstallDelete]` clears `src`, `deps`, `prebuilt`, `licenses` first (CMake globs the runtime folders); a setup run over a built game asks first ("the game has to be rebuilt ... Continue?"). `[UninstallDelete]` adds what the launcher's install step copies and `cache\SLUS_214.19`, keeps `cache\mc0`/`mc1` and `settings.ini` unless the player says Yes to deleting them. `WizardImageFile` with two files works in 6.7.3 (PNGs now, with transparency). **The look** (asked on the way): `WizardStyle=modern dark hidebevels includetitlebar`, the settings window's near-black crimson, a page background with the revolver faint across the lower right (`assets\branding\src\gen_backdrop.py`, rendered with Edge headless by `src\render_svg.ps1`); the launcher's build window in the same colours with a dark title bar and frame (DWM attributes), drawn buttons, a coral progress bar; every pop-up of the launcher, the Steam step and the game's settings window now `themed::box` (`runtime/themed_box.h`, header-only, a drop-in for MessageBoxW). **Add to Steam** (asked on the way): `launcher\steam_shortcut.cpp` reads and writes Steam's binary `shortcuts.vdf` keeping every other entry byte for byte (checked: add then remove gives back the identical file), the account Steam has open / last signed in, closes and restarts Steam if open, and copies our own library art (`steam_cover_600x900`, `_capsule_920x430`, `_hero_1920x620`, `_logo_1280x400`, `assets\branding\src\gen_steam.py`, never the game's logo) into `config\grid` under the shortcut's id, keeping art the player set; a button in the settings window, an installer option, removed by the uninstaller. **Checks:** silent install + launcher build in a folder with spaces; the playtester's runs from the wizard into the default folder: build 2:24, played to a save; a newer setup over it: the warning, rebuild 2:27, save files and `settings.ini` identical (only the game's `cfg000` rewritten when it started); uninstall: everything gone but `settings.ini` when told to keep, Steam's list back to the original. Dev memory card unchanged. Found on the way: `themed_box.h` used `IDC_ARROW`, narrow in the game's non-UNICODE clang build (the MSVC launcher hid it): checked with the payload's clang before shipping since. **Asked on the way:** update warning before a rebuild (done in the installer; the launcher's online update check gets it too, plan step 4, with the release page, the playtester's choice); only the code is rebuilt on an update, not the disc data (each step keyed on its own inputs could skip the recompile on runtime-only updates, a small later gain). **Not verified:** a PC without Visual Studio, a weak PC's warnings, the uninstaller with saves present and Yes. **Next:** the weight trim, then the pre-alpha release page with the launcher's update check.
- **Done 2026-12-10 (stop 76): the launcher, `DoC Recomp.exe` (installer plan, "steps once decided" 2).**
  `launcher\` (native Win32 C++, built with MSVC and the static runtime, the three heads as its icon; `scripts\make_payload.ps1` builds it and puts it at the payload's root). On a start with the game not built it runs a hardware check (hard limits: Windows 10+, SSE4.1 and AVX, a Direct3D 11 card that is not Windows' basic driver, 4 GB free for the first build; warnings only below 8 GB of memory, 4 threads, Direct3D 11.0 or 2 GB of graphics memory, since smaller PCs are untried), asks for the disc if `settings.ini` has none, then builds in a window (the step, a progress bar that follows Ninja's counts while compiling, the time so far, the log's last lines, Open log, Cancel, Retry; the hardware result on a line under the title). The steps are `scripts\build_from_payload.ps1`'s: the disc (`SLUS_214.19` read with `runtime/iso9660.cpp`, checked by its SHA-256), the tools (llvm-mingw, CMake 3.31.12, Ninja 1.13.2, Python 3.12.13, the Rogue Galaxy Recompiled pins, downloaded with WinHTTP into `tools\`, SHA-256 checked, unpacked with Windows' `tar`), find_functions, ps2_recomp, recomp_overlays, configure, build, and copying `doc_recomp.exe`, its DLLs, `resources` and `shadercache_pcsx2` next to the launcher (so `settings.ini`, saves in `cache`, textures and HD movies live in the install folder, as the `.iss` has it). Each tool runs hidden (`CREATE_NO_WINDOW`, in a job that ends with the window), its output into `install.log`; a finished step leaves `build-logs\<step>.done` with the SHA-256 of `payload.txt` (and the disc path), so a stopped build carries on and a newer payload rebuilds. `DOC_TOOLS_DOWNLOADS` takes the archives from a folder and keeps a copy of each one downloaded (developer runs, the test bundle). The game then starts hidden-console, its own settings window first. Found and fixed on the way: **patch 0075** (MinGW hands `main()` the arguments it read before the static constructors, so the disc the settings window put into `__argv` never arrived: a clang build started without the disc on its command line stopped with "Unable to determine executable path"; stops 74 and 75 always passed it); the game exe had no icon (`runtime/doc_recomp.rc`, also GLFW's window icon); the launcher first started the game with a console window. **Check:** a fresh folder with spaces (`out\s76\DoC Recomp dry`): all four tools downloaded and matched, disc 0 s, tools 33 s, functions 5 s, recompile 16 s, overlays 16 s, configure 11 s, build 98 s; a resumed run skipped steps 1-7; a newer payload copied over it rebuilt in 2:10 and kept `settings.ini`; the exe reached the title with no disc argument (60 presents/s). The playtester watched the build window in a second fresh folder (`DoC Recomp play`, built again after the fixes in 2:09) and played part of level 1 from it: "Everything seems to go okay". The dev memory card unchanged. **Asked on the way (in the plan):** the hardware check (done, in the launcher; the installer runs `--check` in step 3), recommended settings (a stop of its own, a button in the settings window), a private test bundle with a clean memory card (step 3b), the update path (an install over the old one, works; the online update check and an automatic-update switch with the release page, step 4). **Not verified:** a PC without Visual Studio (step 3), the hardware check's warnings and failures on a real weak PC, a download that breaks off. **Next:** plan step 3, `iscc installer\doc-recomp.iss` and test installs.
- **Done 2026-12-07 (stop 75): the release payload script (installer plan, "steps once decided" 1).**
  `scripts\make_payload.ps1` fills `installer\payload` (git-ignored; 826 files, 83 MB): `prebuilt\bin`
  (`ps2_recomp.exe`, `kzbridge.dll` + import library, Microsoft's `msvcp140`, `vcruntime140`, `vcruntime140_1` next
  to the exe: the playtester's choice over rebuilding with the static runtime), `prebuilt\pcsx2gs`, `src` (build files;
  PS2Recomp from a clean worktree of the pinned commit with all 73 patches applied, so local edits never ship and the
  build needs no git), `deps` (raylib, Dear ImGui, rlImGui and the FFmpeg package .zip, carried in the installer: the
  playtester's choice over downloading at the first build), `licenses`, `THIRD_PARTY.txt` and `payload.txt`
  (versions, SHA-256). It brings the three MSVC parts up to date first and fails if anything from the disc is in the
  payload. Changes: patch 0074 (`FFMPEG_PREBUILT_URL` can be a local .zip), `find_package(Git)` only when a patch is
  still to apply, `DOC_MSVC_RUNTIME_DIR` (runtime DLLs copied next to the exe). None changes the MSVC build (it
  reconfigures as before). **Check:** `scripts\build_from_payload.ps1`, the launcher's steps as a script, on a copy
  in `out\s75\DoC Recomp test` (spaces in the path) with PATH cut to llvm-mingw, CMake, Ninja, Python and Windows:
  disc 2 s, recompile 36 s, configure 11 s (nothing downloaded), build 98 s. The exe ran to the title unattended
  (`payload_title2`, sound off): 60 presents/s, kzvu, kzipu and pcsx2gs loaded, the same GS traffic at 3600 fields as
  stop 74's clang build. **Left:** licence texts for the libraries in the FFmpeg package (only SDL2's comes with it;
  a to-do in `installer\THIRD_PARTY.txt`); the Python, llvm-mingw, CMake and Ninja downloads (step 2, the launcher);
  a PC without Visual Studio (step 3). **Next:** plan step 2, the launcher's build window.
- **Done 2026-11-30 (stop 74): the llvm-mingw spike (plan step 1, option A) works.** The game builds with
  llvm-mingw 20260616 (clang 22.1.8, the Rogue Galaxy Recompiled pin, SHA-256 checked) and Ninja, no Visual Studio.
  kzvu and kzipu stay MSVC static libraries, reached through `kzbridge.dll` (`runtime/kzbridge/`: a C interface built
  with MSVC; `kzbridge_client.cpp` gives the game kzvu.h's and kzipu.h's functions, so `kzvu_vu1.cpp` and
  `kzipu_ipu.cpp` are unchanged). Fixes for clang, none of which change the MSVC build: no precompiled header for
  `register_functions.cpp` (-O0), `_WIN32_WINNT` 0x0A00, the `#pragma comment(lib)` libraries named in CMake, `-static`
  (libc++ inside the exe), Win32 `ShowCursor` looked up in user32 (raylib has its own), and `init_priority` for the
  settings window's globals (MinGW runs static constructors in the reverse order, so glow, depth of field, AA and
  movie saving read the environment before `settings.ini` was applied). **Measured on the playtester's PC (24
  threads):** clean build 106 s with clang + Ninja against 1476 s with today's MSVC command (Visual Studio generator,
  so part of the gap is the generator, not the compiler); exe 96 MB against 112 MB. Unattended title runs: same log
  lines and settings, EE pacing wait about 215 against 200 ms/s (a little more headroom). Playtests play74_msvc (505 s)
  and play74_clang (135 s), Kalm and a heavy fight: both about 60 presents/s, no crash; the playtester: "felt the
  same". Logs and scripts in `out\s74` (`self74.ps1`, `play74.ps1`). **Next (agreed with the playtester):** plan step
  1, the release payload script (`installer\payload`: prebuilt `pcsx2gs.dll`, `kzbridge.dll`, the recompiler, build
  files, licences) and a clang build from the payload alone. **Not verified:** a whole chapter on the clang build,
  movies with sound end to end on it (kzipu ran in the intro), a PC without Visual Studio.
- **Done 2026-11-25 (stop 64, `runtime/widescreen.cpp`, `runtime/pcsx2gs/ingame_menu.cpp`, `runtime/launcher.cpp`):**
  ~~FOV~~. The camera sets its field of view in degrees each frame with 0x40C6A0 (`swc1 $f12, 0x300($a0)`, view
  0x4FAF50, so the word 0x4FB250), now replaced. Seen in play64_1: 73.5 normal camera, 57 / 52 / 45 aiming views,
  37 / 25 sniper scope, 52 once at start. Field of view 59-103 degrees (the game's 73.5 marked) replaces only the
  73.5, so aiming and the scope stay the game's own (the playtester's choice), as the plan has it. In gameplay
  0x3ED7D0 and then 0x3299C8 both ask for 73.5 each frame and 0x3299C8's is drawn (widening only 0x3ED7D0 changed
  nothing, play64_3); in an in-engine cutscene only 0x3ED7D0 does (play64_6), so the angle goes to 0x3299C8 and
  "Field of view in cutscenes" (off by default) adds 0x3ED7D0. Slider and switch in Insert > Graphics (live), rows
  in the settings window; settings.ini `fov=<degrees>`, `fov_cutscenes`, `PS2TK_FOV`, `PS2TK_FOV_CUTSCENES`,
  `PS2TK_FOV_LOG=1`. Approved in game (walking, aiming, scope, a cutscene; play64_7).
  **And depth of field (phase A of the plan):** "Depth of field" Original / Off / Custom and "Glow" on/off replace
  "Remove blur" (settings window and Insert > Graphics, live). Custom = the gameplay blur at 0-100 % (the
  playtester chose no stronger than the game's): that pass blends by the vertex alpha, 32 of 128, the same for the
  whole draw, so `patches/pcsx2gs/0013` draws it with ALPHA.C = FIX at alpha x strength. The cutscene pass blends by
  the frame's alpha per pixel, which the GS blend cannot scale: Custom keeps it (the plan's fallback). settings.ini
  `dof`, `dof_strength`, `glow`, carried over from `remove_blur`; `PS2TK_DOF`, `PS2TK_DOF_STRENGTH`, `PS2TK_GLOW`.
  Approved in game (play64_8). Phase B (our own pass, "Always" with the focus on the crosshair) stays below.
- **Done 2026-11-21 (stop 63, `runtime/pcsx2gs/pcsx2gs_glue.cpp`, `runtime/pcsx2gs/ingame_menu.cpp`,
  `runtime/launcher.cpp`, `patches/pcsx2gs/0012`):** ~~FSR and anti-aliasing~~. Anti-aliasing (Off / FXAA /
  Supersampling 2x / both) and AMD CAS sharpening (Off / 25-100 %), PCSX2's own passes, in the settings window and
  live in Insert > Graphics. No FSR (PCSX2's GS has none; the playtester chose CAS sharpening only). Approved in game;
  60 fps at 1440p, GS scale 8.
- **Fixed 2026-11-21 (stop 62, `runtime/game_controls.cpp`, `runtime/pcsx2gs/button_prompts.cpp`,
  `runtime/pcsx2gs/controls_diagram.cpp`):** ~~the game's Config and the Controls tab not seen mirroring each other~~
  (both ways failed, with the Insert menu opened over the Config screen). The Config screen (0x5281E8 enter, 0x528218
  leave) reads and edits its working block 0x233208 directly (0x528318 / 0x528458), applied on leaving only if its
  "changed" word (object + 0x1558) is set; and in the game's menus 0x256710 hides the keyboard table (count 0) and all
  but two controller entries, keeping the counts at 0x4DFB74 / 0x4DFB78, so the tab fell back to its stand-in copy.
  The tab now works on the Config's block while it is open (and sets its "changed" word) and on the hidden tables in
  menus. Also: actions named as the Config names them, 0x29 "Previous shortcut item" added; each action's buttons kept
  in its first entries (the Config shows only the first); one-sided D-pad glyphs in the tab
  (`tools/kenney_dpad_sides.py`); while the Config is open the prompt cells show their own button (keyboard: the key
  of the action bound to it, page arrows Shift+Tab / Tab); arrow key caps were mojibake (non-ASCII literals).
- **Done 2026-11-30 (stop 71, `runtime/pcsx2gs/pcsx2gs_glue.cpp`, `runtime/pcsx2gs/ingame_menu.cpp`,
  `patches/pcsx2gs/0019`):** ~~bug reports, step 4: a real glitch reported~~ ([plans/bug-reports.md](plans/bug-reports.md)).
  Playtest play71_1: the playtester dictated with a speech-to-text tool (Wispr Flow) and nothing reached the box, so
  no report was saved (two F7 replays were). Cause: such tools paste with a Ctrl+V sent in microseconds, which fell
  between the menu's once-a-field key reads, or type a sentence at once, past raylib's 16 characters a frame. Fix: a
  `WH_GETMESSAGE` hook on the window's thread takes every `WM_CHAR` (UTF-16 pairs joined) and, on Ctrl+V, reads the
  clipboard at once (a tool may put its old clipboard back right after); at most 128 characters a host frame go to
  `pcsx2gs_doc_menu_chars` (its queue holds 512); the menu no longer passes V to ImGui while the hook is on (no
  double paste). Log: `[menu] typing hook on`. Patch 0019, asked for by the playtester: a right-click menu in the box
  (Cut, Copy, Paste, Select all, Ctrl shortcuts shown); typing comes back after it with the cursor where the edit left
  it. Playtest play71_2: a report dictated with Wispr Flow ("It did work"), 2 replays attached:
  `_report.zip` holds only description.txt, report.txt, settings.ini, last-run.log (no pictures, no user folder);
  `_pictures_private.zip` the 412 pictures; both pass `testzip`. The replays: one shows Vincent at 0 HP, the Phoenix
  Down revive and the fight going on, where **the sound starts looping** (new known issue; the replay has no sound,
  so the description carries it); the other the cut into the Dragonfly GL intro, where the playtester saw **two
  shots blended** for a moment, and the replay's pictures show a clean cut (they are every other field, grabbed
  before the present, as found in stop 68). Card unchanged after both runs. **Not verified:** the right-click menu
  and Ctrl+C / V by the playtester, "Open the reports folder" while fullscreen, controller-only use, leaving items
  out in a real run, non-ASCII / dead keys. Next in bug reports: a way to send the report (GitHub issue + private
  pictures), asked for by the playtester.
- **Done 2026-11-30 (stop 72, `runtime/pcsx2gs/bug_report.cpp`, `runtime/pcsx2gs/ingame_menu.cpp`,
  `.github/ISSUE_TEMPLATE/bug_report.md`):** ~~bug reports, step 5: a way to send the report~~
  ([plans/bug-reports.md](plans/bug-reports.md)). Agreed with the playtester: doc-recomp's own issues (no separate
  repo; private for now, so only the owner and people added can file until it goes public), the pictures sent
  "privately" with no channel named, no automatic upload. After "Save the report", a "Send the report" section:
  **Report on GitHub** opens `<repo>/issues/new` pre-filled (title `[Bug] ` + the description's first line, 80 bytes;
  body the description, report.txt in a `<details>` fold, a line to drag the zip in and the rule about pictures; the
  link kept under 7,500 characters by cutting report.txt first, then the description, each with a note) and opens
  Explorer with `_report.zip` selected; **Copy the pictures zip** puts the zip on the clipboard as a file (CF_HDROP,
  pastes as an attachment) and as its path (text). The repo's address is `kIssueRepo` in `bug_report.cpp`. An issue
  template for hand-written reports. Log: `[report] new GitHub issue opened in the browser (<n>-character link)`,
  `[report] pictures zip copied to the clipboard`. Playtest play72_1: report saved (1 replay, 210 pictures),
  pictures zip copied, the issue page opened (a 2,576-character link) and the playtester submitted the test issue;
  `_report.zip` text only. Card unchanged before the run. **Not verified:** whether the browser comes up over the
  game in fullscreen, a description long enough to be cut, controller-only use of the buttons, the template seen on
  GitHub.
- **Parked 2026-11-30 (stop 73, patch 0073):** the sound loop after a Phoenix Down revive (known issue). PCSX2 is
  fine at the same spot. The playtester first named the revive chime, then in play73_1 heard the music loop for a
  while and recover; play73_2 and play73_3 (revives, no F7) had no loop. Patch 0073 adds two SPU2 logs:
  `PS2TK_SPU2_VOICE_LOG=1` (every key on / off, how the sample ends, voices that keep repeating) and
  `PS2TK_SPU2_STREAM_LOG=1` (once a second per core: how much of the AutoDMA stream replays sound already played and
  how far back). Found: every looping effect keyed on around the revives was keyed off again (or is the level's
  ambience, started with the fight); the music ring (core 1, 32 KB blocks at IOP 0x6B2B0, about 64 KB read) never
  replayed itself; the only replays were the boss song starting again from the top at the revive (lag 166 s), which
  is the game's own. Not ruled out: the original reports both had F7 (and the Insert menu) used in the fight, today's
  runs did not; the playtester chose to park it. Logs `out\s73\play73_*.err.txt` (local).
- **Done 2026-11-26 (stop 70, `runtime/pcsx2gs/bug_report.cpp`, `runtime/pcsx2gs/ingame_menu.cpp`, `patches/pcsx2gs/0018`):**
  ~~bug reports, step 3: the report window~~ ([plans/bug-reports.md](plans/bug-reports.md)). A sixth Insert menu tab,
  **Report**: a 5-row text box for the description (patch 0018: UI table v7 `text_box` with word wrap and a hint; Esc
  or back stops typing without ImGui's revert; the Enter that starts typing gives no newline; while typing, Q / E /
  Esc / back are the box's, not the menu's; the typed characters come from raylib's `GetCharPressed` through
  `pcsx2gs_doc_menu_chars`), the list of every replay and F10 screenshot of this run, each can be left out (with no
  replay yet, the 5 s before the menu opened are saved from the ring), and "Save the report": `reports\DoC_<date>_<time>`
  with `description.txt`, `report.txt` (build = exe time, Windows, CPU, RAM, DXGI GPUs and driver, screens, run time,
  the `PS2TK_` / `DOD_` switches set; the user folder scrubbed), `settings.ini`, `last-run.log` / `.prev.log`, and two
  stored zips (own writer): `_report.zip` (public, no pictures) and `_pictures_private.zip`. Waits up to 15 s for a
  replay still being saved. Then a note and "Open the reports folder". An empty box warns first. Tested by scripted
  key runs (`out\s70\self70.ps1`, SendInput; zips pass Python's `testzip`) and playtest play70_1 (F7 in the menu, 1
  replay attached): "looked and typed fine", folder as expected; card unchanged. **Not verified:** controller-only
  use, mouse clicks in the box, clipboard, non-ASCII / dead keys, compact layout, the "Open the reports folder" button
  and fullscreen focus, long attached lists (more than 6). Next: step 4, a real glitch reported and checked.
- **Done 2026-11-26 (stop 69, `patches/pcsx2gs/0017`): ~~a short flicker in the opening frames~~** (found in stop 68).
  The SQUARE ENIX logos (SMODE2 frame mode; each field the game copies its back buffer at FBP 0xE0 to the displayed one
  at 0x70 with sprites sampling 449 lines into 448) came out of PCSX2's GS one PS2 line lower on some fields (3 px at
  1440p; seen in a 60 fps screen recording, `scripts/record_game.ps1`-style ffmpeg ddagrab, and in replay grabs). Not
  the stop 44 weave (not used for the logos) and not the stop 45 field offset (off by default). The GIF stream was
  byte-identical for good and bad fields (DOD_GS_CAPTURE), and so were PCSX2's merge, every D3D11 draw (constants,
  vertices, viewports, texture sizes) and stretch pass (temporary logs, removed). Bad fields only came while the GPU
  still had the field before queued: any per-field GPU wait (also GS snapshots, which is why `PS2TK_GS_SNAPSHOT_EVERY`
  / `DOD_PCSX2_FIELDS` never showed it) removed them; a CPU sleep, `Flush()`, frame latency 1, waiting one field
  behind, no `DiscardView`, plain vertex stores, CAS / FXAA / texture pack / half-pixel / native-scaling off did not.
  Patch 0017 waits on an event query after each present (`gpu_sync=0` / `PS2TK_GPU_SYNC=off` goes back): replay
  checks 0 shifted fields in 4 runs, against 4 and 11 with it off (1-15 in earlier runs); boot fields/s and waits
  unchanged. PCSX2 itself shows no flicker there (playtester). Playtest play69_1: "good" (logos, opening movie).
  **Not verified:** the exact D3D11 hazard (no debug layer on this PC); the cost in heavy gameplay at GS scale 8
  (play69_1 reached the opening movie only); the movie-start part was never measured, only looked at.
- **Done 2026-11-26 (stop 68, `runtime/pcsx2gs/bug_replay.cpp`, `patches/pcsx2gs/0016`):** ~~bug reports, step 2:
  the rolling replay~~ ([plans/bug-reports.md](plans/bug-reports.md)). The last 5 s are kept in memory: every other
  field at 448 lines, read back one call late through `pcsx2gs_doc_replay_grab` (two GPU read-back textures, so the
  GS never waits: 0.11 ms per grab, also at GS scale 8; fields/s unchanged), JPEG on its own thread (~2 ms each,
  2-10 MB for 150). **F7** (kept from the game's keyboard and the controller keys) or Insert > **"Save the last 5
  seconds"** writes them and 2 s more into `reports\DoC_<date>_<time>\capture` with `replay.txt`; a note shows while
  saving and when saved. Insert > Interface "Keep a replay for bug reports" (`replay=`, `PS2TK_REPLAY=off`), on by
  default (the playtester's choice). Not recorded while the menu holds the game. Tested by scripted boots
  (`PS2TK_REPLAY_TEST_SAVE`), the playtester's menu saves (play68_2, play68_3) and F7 (play68_4, 796x448 at the
  16:9 logo); card unchanged. **Not verified:** a save in a level, turning the replay off live. **Found (fixed in stop 69):** a short flicker in every run, also with the replay off (play68 runs; not from this stop), in the opening frames of the game and sometimes the first frames of the opening movie (playtester); an F7 save over those frames (play68_4) did not show it, so it may be made in the present or the movie weave, or last one field (the replay keeps every other field), after the picture
  the replay copies. To check against PCSX2 and chase on its own. Next: step 3, the report window with a text box in
  the Insert menu (agreed), `report.txt`, the zip.
- **Done 2026-11-25 (stop 67, `runtime/widescreen.cpp`): ~~the Field of view slider does nothing with widescreen
  on~~** (found in stop 66's playtests). Widescreen wrote 90 degrees into the camera's angle word (0x4FB250 = view
  0x4FAF50 + 0x300) at every vblank, and 0x40C058 (once a frame per view: copies 0x300 to 0x2FC, 0x304 = half width /
  tan(angle / 2)) reads it just after the vblank, so 90 was drawn whatever the game set: the setting, and also aiming,
  the scope and the cutscene cameras (play67_1: 45, 50, 35, 19, 65, a zoom 71 -> 8 -> 71). Now 0x40C058 is wrapped for
  the main view: the angle the game set is widened, 2 x atan(tan(a / 2) x 4/3) (73.5 -> 90 as the patch, 59 -> 74,
  103 -> 118, 45 -> 58), and only 0x4FB248 (1.5733) is still written at the vblank. Putting the game's value back
  after the call did not work (the call can unwind and resume: the title widened 52 -> 66 -> 82 ... each frame), so
  the written value is remembered instead. 4:3 unchanged. Playtester (play67_1): "good".
- **Done 2026-11-25 (stop 66, `runtime/pcsx2gs/pcsx2gs_glue.cpp`, `runtime/pcsx2gs/ingame_menu.cpp`,
  `runtime/pcsx2gs/dod_pcsx2_gs.cpp`, `runtime/launcher.cpp`, `runtime/usb_hid_host.cpp`, `patches/pcsx2gs/0015`,
  `patches/ps2recomp/0072`):** ~~the Rogue Galaxy comparison~~, items 1, 2, 5, 7, 10 and 17 of the plan. **Vertical
  sync** Off / On / Fast (PCSX2's mailbox) in the settings window (on the Display row) and live in Insert > Display
  (0015: `pcsx2gs_doc_vsync`, PCSX2's `GSSetVSyncMode` at the next Vsync); `vsync=` in settings.ini. **Volume** 0-100 %
  (squared gain, raylib's master volume) and **Mute**, a new Insert > Sound tab (live) and a Sound row in the settings
  window; `volume=`, `mute=`, `PS2TK_VOLUME`, `PS2TK_MUTE`. **Alt+Enter** switches borderless fullscreen and a
  window while playing (a window goes back where it was; started fullscreen, three quarters of the screen's height),
  saved to settings.ini; Insert > Display switches at once now; Enter is not a game key while Alt is held (0072,
  `usb_hid_host.cpp`). **F10** (and Insert > "Take a screenshot") saves the GS picture as `screenshots\DoC_<date>_<time>.png` with a 2 s note. First on F11 / F12, moved after the first playtest: the game's keyboard has F11 / F12 for the mouse's side buttons (stop 52), and F12 never reached the game on the playtester's PC. The keyboard's F10 no longer reaches the game. **Greyed
  options with the reason:** Blur strength (needs Custom), Field of view in cutscenes (at 73.5), Volume (muted); the
  settings window's cutscenes box too. **`last-run.log`** (and `last-run.prev.log`) next to the exe when stderr is
  not already a file or pipe (`PS2TK_LAST_RUN_LOG=off`). Also: the settings window's Upscale button was drawn as a
  check box. No pause key: the playtester left pausing to the game. Tested with scripted key runs (`out\s66`); not
  yet seen by the playtester. **Deferred, each for later:** 4 camera distance (the camera's distance word not found
  yet; its own stop), 8 integer scaling / Sharp-Smooth filter and 9 borders (changes to the GS present, patch
  work), 11 "a newer version is out" (needs a first release to compare with: with the pre-alpha), 12 skip the
  opening (needs the boot flow traced), 13 undub / other languages (large), 14 per-pack switches and a `packs`
  folder (with a texture-pack follow-up), 15 menu size (needs ImGui scaling in pcsx2gs.dll), 16 remembering the
  window's place across starts (with the installer and launcher stop). 3 (FOV) was done in stop 64; 6 needs nothing.
- **Was to do (playtester, 2026-11-21: after FOV): look at the Rogue Galaxy recompilation's launcher / settings
  for features ours lacks.** The playtester installed it in Quiver Launcher
  (`C:\QuiverLauncher-win-Portable\Apps\RogueGalaxy-RogueGalaxyRecompiled`). Their view: our GUI is more polished,
  but theirs has options ours does not, e.g. **force vsync**. List what it offers against our launcher, settings window
  and Insert menu, and bring over what fits (as our own code; reuse its code only if its licence allows, with
  credit).
  **Bug reports (Armored Wheels, 2026-11-25):** a "Report a problem" item that zips the logs, settings and the last
  5 seconds of pictures (the F8 capture, made a rolling buffer); the pictures are sent privately, never in public
  issues. Plan: [plans/bug-reports.md](plans/bug-reports.md).
- **Fixed 2026-11-21 (stop 61, `patches/pcsx2gs/0011`, `runtime/pcsx2gs/button_prompts.cpp`):** ~~the "skip" prompt
  over the IPU story movies keeps the game's glyph~~ (noted in stop 57). An F8 draw capture over movie 11 showed it is
  drawn from the movie player's own 128x256 PSMT8 texture (TBP 0x1404, PCSX2 hash `a7b3789b10910dda`, no HD pack
  copy), which holds "circle skip" (rows 0-16) and "cross skip" (rows 17-31), not from the HUD texture stop 57
  composes. Patch 0009 now keeps one overlay per texture hash (0011), and the port redraws both balls (cross = Jump /
  action, circle = Melee, as on the HUD), each a texel clear of their shared row (playtest 5 showed a red line of the
  circle cell above the cross prompt). During a movie the prompts now follow the device used (a key pressed with the
  game in front counts; the controller's name is still not asked during movies, stop 58). Approved in game (play7:
  A over the movie, Space after a key, back to A).
- **Fixed 2026-11-21 (stop 60, `patches/pcsx2gs/0010`):** ~~faint box around the gold menu pointer with 1vierock's HD
  pack~~ (noted in stop 52). The pack stores the clear background of two UI atlases (alpha 0 in the game's own
  textures, 35-40 % of the texels) as alpha 1..8 of 255: the button-prompt atlas holding the gold claw pointer
  (`e1cbd3fe1c3c059`) and the HUD icon atlas (`efe94956980ac0c0`). At load that alpha is set back to 0 in their BC3
  blocks (every mip); the pack's files are not touched. `PS2TK_PACK_ALPHA_FIX=0` turns it off. The playtester kept
  the HD pointer (over the original one) and approved it. 28 other pack textures (a 4096x4096 UI atlas and 27 level
  textures in `Zone\`) have the same alpha pattern but were left alone: no original to compare, and faint alpha may be meant there.
- **Was next (playtester's order, 2026-11-18): the rest of the PC upgrades.** Try borderless / exclusive fullscreen and
  1440p / 4K, choose the defaults, then the start of a settings GUI (with the blur option).
- **Fixed 2026-11-19 (stop 50):** ~~subtitles in movies are banded at 4x~~ (playtester, 2026-11-18). The game draws
  each subtitle into the half of the split-field buffer the TV shows, so the half just drawn had none (stripes).
  Moving the packet into that half left rows missing from the letters: a packet dump showed the two halves' packets
  differ in Y and in the font rows (V, one texel). Now each half's own packets are kept and drawn again when the half
  gets its new picture (`hd_movies.cpp`). Playtester: "letters complete". Still open: the text stays at the PS2's
  resolution over an HD movie (sharp 4x text would need the font redrawn).
- **Fixed 2026-11-06 (stop 34, patch 0055):** ~~movies missing~~. The opening movie plays with its sound, can be skipped
  and returns to the game. The SQUARE ENIX logo before it and the static frame after it were fixed the same day (patch 0056).
- **Fixed (stop 23, then PCSX2's GS):** ~~Picture shifted and cropped, ghosting on both edges.~~ The wrap/ghosting was
  fixed 2026-11-01 (patch 0018); the layout is right on PCSX2's GS (default since 2026-11-04).
  Original report (2026-10-31,
  2026-10-31: right side first, then "wrapping over and over" on the left):
  the main menu shows the logo top-right and the menu cut off at the bottom.
  Likely the display region (DISPFB/DISPLAY offset, width, magnification)
  read wrong; the frame is 512 wide, the window shows 640. Stop 23.
- **Fixed (speed work, 2026-11-04/05):** ~~Input lag~~ (2026-10-31): pad input moved the menu cursor late because the
  menu ran 8–15 fps; it runs at 60 now.
- **Fixed:** ~~Up/down jitter~~ (2026-11-01): patch 0019.
- **Fixed:** ~~Tutorial Menu "hangs"~~ on an empty window (2026-11-01, stop 24): not a
  hang; font text wasn't drawn. Fixed by patch 0025 (2026-11-01). Not rechecked since 2026-11-03.
- **Training Mode: red screen, then a ~110 s load** (2026-11-01, stop 25): the red was a transition. The long load
  was measured before the speed work and has **not been rechecked** (Training Mode was last run on 2026-11-03).
- **Fixed:** ~~3D a "jagged mess of rainbow colors"~~ (playtester, 2026-11-02, Game
  Start and Training Mode): most geometry collapsed to points (wrong
  `sceVu0MulMatrix` order). Fixed by patch 0026; Game Start has been played through since.
- **Fixed:** ~~Game Start: prologue breaks, then freezes on garbage~~ (2026-11-02,
  stop 26): fixed by patches 0027/0028 (VU0 vf0 and MAC flags); the
  prologue plays. The incomplete packets were a VIF stream desync
  (CL=0), fixed by patch 0030. The prologue ran below real time then; it runs at 60 since VU1 moved to microVU
  (2026-11-04) and the pacing work (2026-11-05).
- **Fixed:** ~~Rainbow soldiers in the prologue's town scene~~ (2026-11-02): wrong vertex colours, fixed by patch 0051
  (stop 30). The flat yellow triangle top right reported with them: the playtester has not seen it since 2 Nov
  (asked 2026-11-07).
- **Fixed:** ~~Red tint over the first Training Mode corridor shots~~ (2026-11-02): patches 0027/0028.
- **Fixed (PCSX2's GS, 2026-11-04):** ~~Visible interlacing scanlines~~ (playtester, 2026-11-03, on the old software
  renderer). PCSX2's GS shows the fields progressive; the playtester confirmed on 2026-11-07 that the scanlines are gone.
  The field-offset fix had no part in it: it never fires for Dirge (stop 36).
- **Fixed:** ~~Subtitles missing.~~ The playtester confirmed on 2026-11-06 that they work, and links it to restoring the first-run Config window (stop 32), where the game's Subtitles option is set.
- **HD texture pack** (2026-11-03, for later): a 4K AI-upscaled PCSX2 pack for
  this disc (folder `SLUS-21419`) by 1vierock, now offered through
  [the creator's page](https://sites.google.com/view/vierockretrohd/ps2/ff7-dirge)
  (Ko-fi). PCSX2's GS, now the renderer, brings PCSX2's texture hashing and rendering above native resolution, and
  `PS2TK_GS_TEXTURES=<folder>` loads a pack. **Tested 2026-11-18 (stop 46)** with 1vierock's pack from the
  playtester's PCSX2 folder (`Documents\PCSX2\textures\SLUS-21419`, 3,812 DDS files, 4.1 GB): loads, 60 fields/s in
  play, sharper title backdrop and menu text; the playtester: "seems to work fine". The whole pack is read into memory
  at start (`texture_precache=1`, about 4.5 GB for the process): a release setting should offer PCSX2's on-demand
  loading for PCs with less memory. Playtester: textures in focus are upscaled, background less so. Likely the game's
  own depth-of-field blur, or the mipmaps PCSX2's GS builds for replaced textures (`PS2X_PCSX2_HD_MIPMAPS=0` turns
  them off: try it), or textures the pack does not cover (then: make HD textures locally, below). Players supply
  the pack themselves, never bundled.
  **Release plan:** the launcher (or installer) offers an optional "add HD
  texture pack" drop-in step, and links to the creator's page as the place to
  get it, with credit. The port works the same without a pack.
  **Pipeline: generic, not tied to one pack.** Texture replacement uses PCSX2's texture hashing and folder
  layout (a `SLUS-21419` folder of replacement images), so any PCSX2-format pack for this disc works: 1vierock's,
  another creator's, or one players make. The launcher lets players pick their pack folder. **Development and
  testing use 1vierock's "Dirge of Cerberus: Final Fantasy VII HD 4k" (bought by the playtester; never
  committed or shared).** Playtester, 2026-11-17: in PCSX2 with the pack, some textures did not load properly
  (cause unknown: the pack or PCSX2); compare with the port when the pack is first tried here.
- **Release: game data stays in the ISO** (agreed 2026-11-04): the launcher finds the ISO (dropped into the
  portable folder, or wherever the player points it, without copying), verifies it by hash as SLUS-21419,
  extracts only what the build needs (the executable and a few system files), and the port reads everything
  else straight from the ISO, as now. No full extraction. A loose-file mod/override folder is low priority (DoC
  has little modding community); texture packs keep their own folder.
  Checked 2026-11-04: no broad mod scene, but an **undub patch** exists (Japanese voices, English text; Surihia,
  Anon, swosho, June 2023) for the US disc and the International version. The launcher should accept a list of
  known-good hashes, including the undubbed US ISO, once we confirm the patch leaves the executable unchanged.
  The International version (Japanese disc, different executable) is a later, separate target.
- **Option: depth of field** (playtester wish, 2026-11-04; planned together with FOV, see "Next"). **Phase A done in
  stop 64** (Original / Off / Custom strength of the game's blur, Glow its own switch); what follows is phase B.
  **One setting, agreed 2026-11-24:** "Depth of field" with **Original** (the game's own blur, what "Remove blur"
  keeps today), **Off** (no blur at all) and **Custom** (the port's own pass below, with its strength slider and
  "cutscenes only" / "always"). It replaces "Remove blur" in the settings window and Insert > Graphics, so there are
  no two blur options working against each other; the glow stays its own on/off switch, and old `settings.ini`
  values carry over. Custom: a post-processing pass in the GPU renderer (needs
  PCSX2's hardware GS for the depth buffer), tuned once to DoC's depth range, applied before the HUD so
  subtitles / crosshair / menus stay sharp. Optional and off by default, in the settings: an on/off toggle,
  a **strength slider** (how much blur), and modes "cutscenes only" and "always" (focus on what the crosshair
  points at, so aiming isn't hurt). A ReShade route on the DX11 renderer is a
  cheaper first experiment.
- **Done in stop 65 (2026-11-25): texture dumping.** "Save textures" in the settings window and live in Insert >
  Graphics (with the folder and a count), `settings.ini` `texture_dump`, `PS2TK_GS_TEXTURE_DUMP=1`; PCSX2's dump into
  `textures\SLUS-21419\dumps` next to the exe, or the pack's own folder (then only what the pack lacks). Checked: a
  saved texture put in `replacements` replaces itself; movies are not saved. Not measured yet: frame rate while
  saving in a level, and the Insert switch in game. README section "HD textures". The plan as written:
- **Was planned: texture dumping** (asked 2026-11-24; after FOV and depth of field, before the Rogue Galaxy comparison, see "Next" above): save the textures the game draws, from the player's own disc,
  to a folder of the port's (`SLUS-21419\dumps\`, named by PCSX2's texture hash), so players and pack makers can
  make or fix HD textures, including the ones a pack does not cover. **The HD textures are never put inside an
  emulator:** the port loads them itself from its own texture folder (`PS2TK_GS_TEXTURES`). They only use the
  same file names and folder layout as PCSX2's packs, so a PCSX2-format pack works here and textures made from
  the port's dumps work there too. Like the HD movie dump: an
  env var (e.g. `PS2TK_GS_TEXTURE_DUMP=<folder>`), a box in the settings window and in the in-game menu (Insert >
  Graphics) with a count of textures saved, and a `settings.ini` key. PCSX2's GS already has the dumping code
  (its "Dump Textures" / "Dump Mipmaps" / "Dump FMV textures" options): check it works through our `pcsx2gs.dll`,
  that the hashes match what `PS2TK_GS_TEXTURES` loads (a dumped texture dropped back in must replace itself), and
  that dumping does not drop the frame rate (write files off the game thread). Off by default; nothing dumped is
  ever committed or shared. It is the first step of "make HD textures locally" below. Plan, upscaler licences and the README
  section ready to paste: [plans/texture-dumping.md](plans/texture-dumping.md).
  **The dumper saves the original textures, not HD ones:** the player (or a pack maker) upscales them with a tool
  of their choice. **When it ships, the README gets an "HD textures" section** (after "HD movies"): how to dump,
  upscale and drop the results into the texture folder, with **upscaler suggestions** (check each tool's and
  model's licence before recommending it):
  - free, with a GUI: [chaiNNer](https://github.com/chaiNNer-org/chaiNNer) (batch folders, keeps alpha) and
    [Upscayl](https://github.com/upscayl/upscayl) (simplest);
  - free, command line: [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (ncnn-vulkan build, any GPU);
  - models: [OpenModelDB](https://openmodeldb.info) lists texture-friendly ones (e.g. 4x-UltraSharp, Remacri);
  - paid: Topaz Gigapixel.
  Tips to include: keep the alpha channel, upscale HUD and text textures with a sharper model than world textures,
  keep the file names (the hash) unchanged, and 2x-4x is usually enough.
- **Option: make HD textures locally** (2026-11-03, potential): ship a tool,
  not a pack. An optional launcher step dumps the textures the game draws
  (from the player's own disc), upscales them on the player's PC with a free
  model (e.g. Real-ESRGAN; check each model's licence), and saves them in the
  PCSX2-style layout the texture loader reads. Nothing derived from the game
  is distributed, as with building from the player's own ISO. Hard parts:
  coverage (only drawn textures get dumped), cleanup (alpha edges, text/HUD,
  tiling seams) and GPU time. Texture dumping and replacement come with PCSX2's GS (untested here).
- **Fixed for all but heavy fights:** ~~Speed~~ (playtester, 2026-11-03): "the speed of everything is atrocious".
  2026-11-04: PCSX2's microVU through kzvu (VU1 from ~100% of the game thread to ~3%), then PCSX2's hardware GS;
  2026-11-05: patches 0041, 0044, 0046, 0047, a steady 60 outside fights. Sound (SPU2) and movies (IPU) came after.
  What is left: "Fights run below 60" above.
- **Fixed:** ~~Missing: opening cinematic, menu backdrop, some menu effects~~ (2026-11-01). The backdrop and position
  are right on PCSX2's GS (2026-11-04); the opening movie plays since 2026-11-06 (stop 34).
- **Fixed:** ~~Menu offset and missing background~~ (2026-11-01, against PS2 footage): the software GS's fault; right
  on PCSX2's GS.
- **Fixed:** ~~No audio yet~~ (2026-10-31): sound since patches 0038/0040, right since stop 35 (2026-11-06).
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

- ~~**Graphics API.**~~ Settled by using PCSX2's GS (DX11 by default, DX12 available in `pcsx2gs.dll`). raylib still
  opens the window and runs the debug panel.

## Long-term direction (agreed 2026-11-04)

- **Hybrid: recompilation first, targeted decompilation where it pays off.** Reach a playable game and a release with
  the static recompilation. Afterwards, decompile and override only the functions a PC feature needs (true 60 fps:
  timing code; widescreen: camera / HUD; controls: input), through PS2Recomp's function overrides. A full matching
  decompilation is not planned unless a community effort for DoC appears; we would then adopt it piece by piece.
- **Base: possibly PS2Recomp-Fixer later.** Keep taking Fixer's pieces (microVU, hardware GS and SPU2 done; the IPU
  came from KillzoneRecomp's kzipu instead) into
  our tree and testing each on DoC. If we end up carrying most of Fixer, dry-run DoC on Fixer plus our DoC-only fixes
  (alarm syscalls, LoadImage, MulMatrix, CL=0, VCLIP) in a separate folder, compare title / menu / Tutorial /
  prologue with the current build, and switch only if it is at least as good. The toolkit stays documented against
  upstream PS2Recomp.

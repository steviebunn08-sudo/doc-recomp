# Plan: installer and a launcher exe without PowerShell

Prepared 2026-11-25 without the PC. Comes after the Rogue Galaxy comparison in the roadmap's "Next" list. Draft
installer script: [`installer/doc-recomp.iss`](../../installer/doc-recomp.iss) (Inno Setup 6, not yet compiled).

## Goal

A player downloads one `DoC-Recomp-Setup.exe`, clicks through a wizard with our art, points it at their ISO, and
gets a desktop shortcut. The first start builds the game with a progress window; every later start shows the
settings window and plays. No PowerShell window, no execution-policy prompt, no Visual Studio install by hand.

## The pieces

1. **Installer** (Inno Setup, free; script drafted): installs into `%LOCALAPPDATA%\Programs\DoC Recomp` without
   admin rights (the build writes into the folder, so never Program Files), asks for the ISO on its own page, writes
   it to `settings.ini`, makes Start menu and desktop shortcuts, starts the first build at the end. Uninstall removes
   what the build made and asks before deleting saves, settings, texture packs and HD movies. Uses
   `assets/branding/`: the revolver on the welcome and finish pages, the head in the corner, `app_icon.ico`.
2. **`DoC Recomp.exe`, the launcher** (new, small, native Win32 C++): on start, if the game is not built, it runs the
   build itself with a window showing the step, a progress bar and the last lines of the log; otherwise it shows the
   existing settings window (`runtime/launcher.cpp`, moved into this exe) and starts `doc_recomp.exe`. The `.ps1`
   scripts stay for development.
3. **The build steps the launcher runs** (today's `setup_windows.ps1`, in C++): check the disc (SLUS-21419, by the
   boot executable's hash: `runtime/iso9660.cpp` already reads the ISO), extract the executable, run the recompiler,
   compile, link. Each step as a hidden child process (`CreateProcess` with `CREATE_NO_WINDOW`), output into
   `install.log`, resumable (a step that finished is skipped), a clear message when one fails.

## The big decision: what compiles the game on the player's PC

Today the build needs Visual Studio's C++ tools, which players should not have to install by hand. Two ways:

**A. Ship the parts that hold no game code prebuilt; compile only the game with a portable compiler.** The release
zip carries `pcsx2gs.dll` (already a DLL with a C interface, `runtime/pcsx2gs/pcsx2gs_api.h`), the recompiler, and
kzvu / kzipu (today static MSVC `.lib`s, so they would become DLLs with C interfaces too). On the player's PC only
the generated game code and the thin runtime are compiled, with **llvm-mingw** (clang, free to redistribute or to
download), CMake and Ninja, downloaded into the game's folder and checked by SHA-256. **Rogue Galaxy Recompiled does
exactly this** (`tools/install/install.ps1`: llvm-mingw, standalone Python, MinGit, CMake, Ninja, about 300 MB, pinned
URLs and hashes; it is also on PS2Recomp, so PS2Recomp's runtime is known to build with llvm-mingw). Smaller
download, faster build (PCSX2 is not rebuilt), no Microsoft licence questions.

**B. Install Microsoft's Build Tools for the player.** The launcher downloads `vs_BuildTools.exe` and runs it with
the C++ workload, quiet. Works with today's build unchanged, but it is a 2-6 GB install into Windows, needs admin
rights, and puts Microsoft's licence in front of the player.

**Spike done (stop 74, 2026-11-30): A works.** llvm-mingw builds the game in 106 s (MSVC today: 1476 s), kzvu /
kzipu through the MSVC-built `kzbridge.dll` (`runtime/kzbridge/`), and the playtester found the clang build plays the
same in Kalm and a heavy fight. Details in the roadmap's stop 74 entry. Step 1 below done in stop 75; next: step 2.

**Suggested: A**, with a spike first (one session on the PC):
1. Build `doc_recomp.exe` with llvm-mingw against a prebuilt `pcsx2gs.dll`. Things likely to need fixing: MSVC-only
   code in `runtime/` (`__cdecl` casts, `<intrin.h>`, `#pragma comment(lib, ...)`), and kzvu / kzipu as DLLs.
2. Compare speed with the MSVC build (title, Kalm, a heavy fight): clang should be close; if it is clearly slower,
   reconsider.
3. If the spike fails, fall back to B for the first release.

## Steps once decided (for the PC session)

1. ~~Release build: a script that fills `installer\payload\` (launcher, DLLs, recompiler, build files, `LICENSE`,
   third-party licences).~~ **Done 2026-12-07 (stop 75):** `scripts\make_payload.ps1` fills `installer\payload\`
   (git-ignored; 826 files, 83 MB): `prebuilt\bin` (`ps2_recomp.exe`, `kzbridge.dll` + `.lib`, Microsoft's
   `msvcp140` / `vcruntime140` / `vcruntime140_1`, app-local, the playtester's choice), `prebuilt\pcsx2gs`
   (`pcsx2gs.dll`, `resources`, `shadercache_pcsx2`), `src` (the build files, PS2Recomp with every patch already
   applied from a clean worktree, kzvu / kzipu), `deps` (raylib, Dear ImGui, rlImGui sources and the FFmpeg package
   .zip, carried in the installer, the playtester's choice, so the first build needs no git), `licenses` with
   `THIRD_PARTY.txt`, and `payload.txt` (versions, SHA-256 of the binaries). It refuses a payload with anything from
   the disc. Needed: patch 0074 (FFmpeg from a local .zip), git looked for only when a patch is still to apply, and
   `DOC_MSVC_RUNTIME_DIR`. **Check:** `scripts\build_from_payload.ps1` (the launcher's steps as a script) built a copy
   at a path with spaces with PATH cut to llvm-mingw, CMake, Ninja and Python (no git, no Visual Studio, nothing
   downloaded): disc 2 s, recompile 36 s, configure 11 s, build 98 s; the exe reached the title unattended like stop
   74's clang build (60 presents/s, kzvu and kzipu through kzbridge). **Left:** the FFmpeg package's licence texts
   (it carries only SDL2's; listed as a to-do in `installer\THIRD_PARTY.txt`); the launcher placeholder (step 2);
   the `.iss` still to compile (step 3).
2. ~~The launcher's build window and its steps, moved from `setup_windows.ps1`.~~ **Done 2026-12-10 (stop 76):**
   `launcher\` builds `DoC Recomp.exe` (see the roadmap's stop 76 entry): hardware check, the disc, the four
   tools downloaded and SHA-256 checked into `tools\`, recompile, configure, build, the game copied next to the
   launcher; resumable through `build-logs\<step>.done`, `install.log`, `--check`, `--rebuild`, `--no-start`. The
   settings window stays in the game. Patch 0075 (MinGW `__argv`), the game's icon. For step 3: the installer
   runs `DoC Recomp.exe --check` (exit 0 / 1 / 2) on a page of its own; `[UninstallDelete]` should add what the
   install step copies (`doc_recomp.exe`, the DLLs, `resources`, `shadercache_pcsx2`) and `cache\SLUS_214.19`.
3. ~~The installer.~~ **Done 2026-12-10 (stop 77):** `DoC-Recomp-Setup-0.1.0.exe` with Inno Setup 6.7.3; the hardware-check
   page, update warning, themed wizard and launcher, Add to Steam with library art; install, upgrade and uninstall
   tested by the playtester (see the roadmap's stop 77 entry). Not done: a clean Windows / a PC without Visual Studio.
   The original step: `iscc installer\doc-recomp.iss`; install on the playtester's PC and on a clean Windows (a VM, or a second user
   account), with a path with spaces in it. **Upgrade test** (the playtester's question, 2026-12-10): install one
   version, play to a save, install a newer one over it (same `AppId`): the launcher sees the new `payload.txt`,
   rebuilds, and the save, `settings.ini`, textures and HD movies are still there.
3b. ~~**Private test bundle**~~ **Done 2026-12-10 (stop 78):** `scripts\make_private_bundle.ps1 -Out <folder>` writes
   `DoC-Recomp-PRIVATE-do-not-share.zip` (9.1 GB, also the HD movies) and checks it; on the other PC `Set up DoC Recomp.cmd`
   puts disc, textures and movies in the game's folder and starts the installer with the tools from the zip
   (`scripts\private_bundle`). Its script was tried with stand-in files; not yet used on a second PC. The ask
   (Armored Wheels, 2026-12-10): once the installer and launcher work to the
   playtester's liking: one zip for setting up quickly on another of the playtester's own machines, never to be
   distributed. It holds the installer, the playtester's own disc image and their HD texture pack (1vierock's, for
   their own use only), the toolchain archives the launcher would download (it takes them from `tools\downloads`),
   and a short "how to set up" text, so the second machine needs no internet. **A clean memory card** (the
   playtester's ask): no saves and no `cache\mc0` / `mc1` go in, nor `settings.ini` beyond the disc path, so the
   second machine meets everything from the start; the script checks the zip for them. Made by a script into
   `out\` (git-ignored), never into the repo, a commit, a release or a shared log; the script refuses a target
   inside the repo's tracked folders.
4. ~~The update check.~~ **Done 2026-12-10 (stop 79)**, see the roadmap's stop 79 entry. Left: the first real update
   from the release page. The original text: the auto-update and "Add to Steam" items in the roadmap plug into the same launcher. **Updates today
   (stop 76):** a newer installer run over the old install is the update path; the launcher rebuilds when
   `payload.txt` changes and keeps saves and settings. **Still to do, once there is a release page (pre-alpha):** the
   launcher asks the GitHub releases API for a newer version at start (at most once a day, a setting to turn it
   off), says what is new, downloads the new `DoC-Recomp-Setup-*.exe`, checks its SHA-256 (published with the
   release) and runs it over the install. **Before it downloads, it warns that the update rebuilds the game** (a few
   minutes) and lets the player go on or not (the playtester, 2026-12-10; the installer already asks the same). Agreed
   in stop 77 to build and test this only once the release page exists, so the real update path is what is tested.

## Things to check in the draft script

- ~~`WizardImageFile` with two files~~: works in Inno Setup 6.7.3 (stop 77; PNGs with transparency now).
- `[INI]` writes `iso=` under a `[doc]` section. `runtime/launcher.cpp` skips lines without `=` and reads `iso=`
  wherever it is, so this should work; if the launcher ever rewrites the file, the section line goes, which is fine.
- `AppId` is new and fixed: never change it, or upgrades install side by side.
- Unsigned installers trigger SmartScreen ("Windows protected your PC"). Code signing costs money; for a
  pre-release, say so in the README.

# Rogue Galaxy Recompiled: settings compared with ours

Prepared 2026-11-25 for the "compare the Rogue Galaxy recompilation's settings" stop, from
[victor-takai/rogue-galaxy-recomp](https://github.com/victor-takai/rogue-galaxy-recomp) at commit `0ca93fa`
(2026-11-24, release 0.3.0): its `docs/OPTIONS.md`, `docs/DEVELOPMENT.md`, `docs/TEXTURE_PACKS.md`, `docs/INSTALL.md`
and `src/`. It is also built on PS2Recomp and is **GPL-3, like us**, so its code can be reused with credit. Its
settings live in an F1 menu with seven pages (Display, Sound, Controls, Game, Language, Textures, Interface) and many
also in the game's own Settings screen.

The playtester's view: our GUI is more polished; theirs has options ours lacks, e.g. force vsync.

## What they have and we don't

Ranked by how much it would help DoC players. "Effort" is a guess.

| # | Their option | Ours today | Suggestion | Effort |
|---|---|---|---|---|
| 1 | **Vertical sync** in Display | Only `PS2TK_GS_VSYNC=0/1/2` (off, on, mailbox) | A "Vertical sync" choice (Off / On / Mailbox) in the settings window and Insert > Display. The playtester's own ask. | Small |
| 2 | **Volume and mute** (Sound page) | Only `PS2TK_AUDIO=off` | A volume slider and mute in Insert (a new Sound tab), saved in `settings.ini` | Small |
| 3 | **Field of view** 40-90° | Widescreen only | Already next: [fov-and-depth-of-field.md](fov-and-depth-of-field.md) | Medium |
| 4 | **Camera distance** 0.7-1.6×, **faster camera turn** | None | With the FOV stop if the camera's distance is easy to find | Medium |
| 5 | **Pause (F2), fast-forward (F4), screenshot (F12)** keys | Insert freezes the game; no fast-forward or screenshot key | F12 screenshot to a `screenshots` folder; a pause key separate from the menu. Fast-forward is less useful in a shooter: skip unless asked | Small |
| 6 | **Frame-rate counter (F3)** | F1 stats banner (more detailed) | Nothing to do: ours covers it | - |
| 7 | **Fullscreen on F11 / Alt+Enter** | Roadmap item, not done | Do it alongside vsync (same settings area) | Small |
| 8 | **Scaling filter** (Sharp, FSR 1 with its own sharpness), **integer scaling**, **"Sharper picture"** (drops the PS2's line blending) | AA and CAS sharpening (stop 63) | Integer scaling and a Sharp / Smooth filter choice for when the picture is enlarged (the native 640×448 resolution). FSR was declined (user's call, 2026-10-30) | Small-medium |
| 9 | **Borders**: what fills the sides of a 4:3 picture (black, blurred picture, or your own image) | Black bars in 4:3 mode and for movies | A "Borders" choice for movies and 4:3 mode: black or the picture blurred. Nice for the movies, which are always 4:3 | Medium |
| 10 | **Greyed-out options with a reason** ("needs Mouse camera on", "needs your Japanese disc") | Options shown or not | Copy the idea: an option that does nothing right now stays visible, greyed, with a line saying why | Small |
| 11 | **Check for new versions** at start (asks GitHub's releases) | Auto-update is a roadmap item | A simple "a newer version is out" note first; the full updater later | Small |
| 12 | **Skip the opening** (straight to the title screen) | "Movies off" planned (all movies) | Add a narrower "Skip the opening logos and movie" for people who want the story movies | Small-medium |
| 13 | **Undub** from the player's own Japanese disc, **other languages** from the player's European disc | Undub noted in the roadmap (patched ISO hash) | Later; DoC's International version is a different game build, so this is bigger here | Large |
| 14 | **Texture packs**: several packs in `textures\packs`, a switch for each in the menu, zips read directly, a dump of the textures the game builds (`RG_TEXTURE_DUMP_WHOLE`), a script that makes a pack with Upscayl or Real-ESRGAN | One pack folder; texture dumping planned | When doing the texture dumper: per-pack switches and a `packs` folder are worth copying; their `tools/texture_pack/make-pack.bat` (Upscayl's UltraSharp model, else Real-ESRGAN's animevideov3) is a ready model for our upscale step | Medium |
| 15 | **Interface**: menu size, notifications | Compact mode, menu opacity | A menu size (scale) for 4K TVs | Small |
| 16 | **Settings in `%APPDATA%`**, window opens where you left it | `settings.ini` next to the exe (portable, on purpose) | Keep ours (portable was chosen). Remembering the window's position and size is worth taking | Small |
| 17 | **Issue form asks for the version and `last-run.log`** (the previous run's log kept too) | Logs on stderr | Write `last-run.log` (and keep the one before) next to the exe; an About box with the version | Small |

## What they have that does not fit DoC

- **60 fps mode** with the game's frame-counted systems retimed: a big project there (`docs/sixty-fps-logic.md`).
  For DoC it is the "Higher frame rates" roadmap item; their write-up is the best guide to how to approach it.
- RPG options (encounter rate, experience, money, item drops, shop prices, bag size, instant text, chests on the map):
  no DoC equivalent worth adding, except maybe **instant text** for dialogue boxes.
- Director's Cut balance, minimap and compass size, free camera, developer tools: Rogue Galaxy-specific.
- Mouse camera: DoC already has native mouse aim through its own USB mouse support.

## What we have that they don't

- A settings window before the game (theirs is in-game only), with screen choice for TVs.
- HD movies (save, upscale with Video2X, play back frame for frame).
- Anti-aliasing (FXAA, supersampling) and CAS sharpening.
- Remove blur (soon Depth of field: Original / Off / Custom).
- Button prompts that follow the last-used device, with a picture of every binding.
- A stats banner more detailed than their FPS counter.

## Install (for the installer and launcher stop)

They ship a zip with `Install.bat` / `Update.bat` (and an `Install.sh` for Linux and the Steam Deck), plus a small C
launcher (`src/launcher/launcher.c`, with `make_icon.py` for its icon). The install downloads build tools (about
300 MB) into the game's folder, extracts the disc and builds (20-60 minutes), installs nothing in Windows, works
around long or non-English paths with a short path in `C:\RogueGalaxyBuild`, writes `install.log`, and can be resumed.
Quiver Launcher's Play button runs the install the first time. Worth matching: resumable install, a log to send,
the short-path trick, and the Quiver Launcher entry. Ours goes further: no `.bat` or PowerShell window at all.

## Done in stop 66 (2026-11-25)

Built: 1 Vertical sync (Off / On / Fast), 2 Volume and Mute (Insert > Sound, the settings window's Sound row), 7
Alt+Enter (live, remembered; not F11, the mouse's Back button in the game), 5 F10 and Insert menu screenshots (no pause key: the playtester left pausing to the game), 10 greyed
options with the reason (Blur strength, Field of view in cutscenes, Volume), 17 `last-run.log`. Reused no Rogue
Galaxy code: each is our own, after their idea. Deferred, with the reason:

| # | Why later |
|---|---|
| 4 | The camera's distance word is not found yet: its own stop, with the camera work |
| 8, 9 | Integer scaling, a Sharp / Smooth filter and borders change PCSX2's present: a GS patch stop of their own |
| 11 | "A newer version is out" needs a first release to compare with: with the pre-alpha |
| 12 | Skip the opening needs the boot flow traced first |
| 13 | Undub and other languages: large (DoC's International build differs) |
| 14 | Per-pack switches and a `packs` folder: a texture-pack follow-up |
| 15 | Menu size needs ImGui scaling inside pcsx2gs.dll |
| 16 | The window's place across starts: with the installer and launcher stop (F11 back to a window already returns to where it was in the run) |

## Suggested order for the comparison stop

Vsync (1), fullscreen key (7) and volume (2) together, since they are small and the playtester asked for vsync; then
greyed-out options (10), screenshot key (5), `last-run.log` (17). The rest as separate items in the roadmap.

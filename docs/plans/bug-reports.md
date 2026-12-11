# Plan: bug reports, with the F8 capture

Idea from Armored Wheels, 2026-11-25: tie the F8 five-second capture into a bug report, so a player can send what
went wrong in one step. Fits the Rogue Galaxy comparison stop (its item 17, `last-run.log`), or just after it.

## What F8 does today

`runtime/pcsx2gs/pcsx2gs_glue.cpp` (stop 45): with `PS2TK_FIELD_KEY=<dir>` set, F8 saves **the next** 300 fields
(5 s, `PS2TK_FIELD_KEY_COUNT`) as pictures into `<dir>/k<n>`, through `dodpcsx2::requestFieldShots`; with
`PS2TK_FIELD_KEY_DRAWS=1` also the draw list and PCSX2's dump of each draw. It is a developer tool: off unless the
environment variable is set, and it records what comes **after** the key, not the glitch the player just saw.

## The report

**One key or menu item, "Report a problem"** (Insert > a new "Help" tab, or F8 itself once the capture is always
available). It writes one zip into `reports\` next to the exe, named with the date and time, and opens the folder:

| In the zip | Where it comes from |
|---|---|
| `description.txt` | **The player's own words** about the bug (see below). First in the zip, so it is read first |
| `report.txt` | Version and build date, Windows version, GPU and driver, CPU, the game's chapter / area if known |
| `settings.ini` | As it is |
| `last-run.log`, `last-run.prev.log` | The stderr log, written to a file next to the exe from now on, the previous run's kept (as Rogue Galaxy Recompiled does) |
| `capture\` | **The last 5 seconds before the key**, plus the next 2: see below |
| `stats.txt` | The F1 banner's numbers over the same seconds (fields/s, waits) |

## The player's description (Armored Wheels, 2026-11-25)

The report window has its own section where the player describes the bug in their own words, before the zip is
saved. A big text box with these prompts as greyed hints (all optional, any length):

- **What happened?** (what you saw or heard)
- **What were you doing just before?** (where in the game, what you pressed)
- **What did you expect instead?**
- **Does it happen again?** Every time / sometimes / once, and how to make it happen if known.
- **Anything else?** (does it also happen in PCSX2 or on a real PS2, if they know)

It is saved as `description.txt`. If the box is left empty, the window asks once ("Add a few words? They help a
lot"), then saves anyway. A player on a controller only, with no keyboard to type on, can save now and write the
description later: the window says "you can also open `description.txt` in the zip's folder and type it there", and
the zip is written to a folder first, so the text can be added before sending. Text only: the description can go
into a public issue with `report.txt` and the logs.

## The capture: the seconds before, not after

A bug is usually seen before the player reacts, so the report needs a **rolling buffer**: the port keeps the last
5 s of pictures in memory all the time and writes them out when asked.

- **Memory:** at the GS scale, 300 full pictures are gigabytes. Keep them small: every other field (30 a second),
  at the game's own 640x448, compressed in the background (JPEG or a fast PNG) = roughly 150 pictures × 50-100 KB =
  under 15 MB. Check the cost in fields/s at 4K; if it shows, make the buffer a setting ("Keep a replay for bug
  reports", on by default).
- **Writing:** on the key, freeze the buffer, keep recording 2 more seconds, write all of it on a worker thread, then
  zip. The game keeps running.
- **Later, optional:** a short `.mp4` instead of loose pictures (FFmpeg is already in the build for HD movies), so a
  report is one small file to watch.
- The developer F8 (`PS2TK_FIELD_KEY`, full scale, draw dumps) stays as it is for debugging.

## The rule about game art

The README's "Screenshots and dumps stay local": pictures and logs contain Square Enix's game data and art, and
never go into the repo or public places. So:

- `report.txt` and the logs can go into a **public GitHub issue** (check the logs carry no dumps).
- The **capture is kept by the player** until the developer asks for it in the issue and says how to send it
  (Armored Wheels, stop 79; no contact details are published). It is never attached to a public issue. The report window says so, and the zip keeps the capture in its own folder so it is easy to leave out.
- The issue template (later) asks for `report.txt` and the logs, and says how to send the capture privately.

## When a report's bug is fixed (agreed 2026-11-25)

- **Delete the report's pictures** (the `capture\` folder, and any F8 or dump folders made while chasing it), on the
  developer's PC and the playtester's. Once the fix is confirmed they are no longer needed, and they are game art.
  The logs can go too.
- **Keep a short summary**, in text only: what the player saw, the cause, the fix (files or patch numbers) and the
  stop it was fixed in. It goes where fixes are already recorded: the roadmap's "Known issues" list (as a
  `**Fixed:** ~~...~~` line) and the stop's entry in ps2-recomp-toolkit's game note. No pictures, no game data in it.
- A report that turns out not to be a bug (or a duplicate) gets the same treatment: one line saying so, then delete.

## Steps (PC session)

1. ~~`last-run.log` / `last-run.prev.log` next to the exe~~ (done in stop 66, `runtime/launcher.cpp`
   `startLastRunLog`: only when stderr is not already a file or pipe, `PS2TK_LAST_RUN_LOG=off`).
2. ~~The rolling buffer~~ (done in stop 68, `runtime/pcsx2gs/bug_replay.cpp`, `patches/pcsx2gs/0016`): every other
   field at 448 lines (596x448 at 4:3, 796x448 at 16:9), grabbed one call late so the GS never waits (0.11 ms per
   grab on the GS thread, also at GS scale 8), JPEG quality 85 on its own thread (~2 ms, 10-40 KB), 150 kept (2-10 MB).
   F7 or Insert > "Save the last 5 seconds" writes them, plus 2 s after, into `reports\DoC_<date>_<time>\capture`
   (numbered JPEGs, `replay.txt` with each picture's field and seconds from the key). On by default; Insert >
   Interface "Keep a replay for bug reports", settings.ini `replay=`, `PS2TK_REPLAY=off`. Not recorded while the
   Insert menu is open. **Found:** the pictures are the GS's output before the present, every other field, so a
   flicker made in the present (or the movie weave), or one field long, may not show in them (play68_4: an F7 save
   over the opening frames, where the playtester sees a flicker in every run, did not show it).
3. ~~The "Report a problem" item and window (Insert menu), `report.txt`, the zip~~ (done in stop 70, the Insert
   menu's Report tab: `runtime/pcsx2gs/bug_report.cpp`, `ingame_menu.cpp`, `patches/pcsx2gs/0018`; two zips,
   `_report.zip` public and `_pictures_private.zip` private; playtest play70_1 "looked and typed fine"). Agreed in stop 68: the description
   is typed **in the in-game menu** (a text box in the Insert menu's look; needs a pcsx2gs patch for text input and
   the typed characters passed from the window), and the report folder is the replay's `reports\DoC_<date>_<time>`.
4. ~~The playtester tries it on a known glitch and sends the zip privately; check it shows the glitch~~ (done in
   stop 71: play71_2, the sound loop after a Phoenix Down revive and a blend at a cut, dictated with Wispr Flow;
   zips right, `_report.zip` without pictures). **Found:** speech-to-text needed a message hook for characters and
   Ctrl+V (`pcsx2gs_glue.cpp`), and the box got a right-click Cut / Copy / Paste / Select all (patch 0019). A replay
   has no sound, and a one-field glitch may not be in it: the description carries those.
5. ~~A way to send the report~~ (done in stop 72: play72_1, a test issue submitted through it; playtester,
   2026-11-30). **Agreed with Armored Wheels (2026-11-30, stop 72):**
   - After "Save the report", a **"Report on GitHub"** button opens doc-recomp's own new-issue page in the
     player's browser, pre-filled: the title is `[Bug] ` and the description's first line (80 characters at most),
     the body has the description and report.txt (in a fold), and a line asking to drag `_report.zip` in. The URL
     is kept under 7,500 characters (GitHub refuses long ones): report.txt is cut first, then the description, with
     a note that the full text is in the zip. The same button opens the report's folder with `_report.zip`
     selected, so it can be dragged into the issue.
   - No separate repository: the issues of doc-recomp itself (private for now, so only the owner and people added
     can file until the repo goes public). The repo's address is one constant in `bug_report.cpp`.
   - An issue template, `.github/ISSUE_TEMPLATE/bug_report.md`, for reports written by hand: the same prompts,
     report.txt, the zip, and the rule about pictures.
   - **"Copy the pictures zip"** (only when there is a pictures zip): puts the zip on the clipboard as a file (it
     pastes as an attachment) and as its path, with a note to send it **privately** to the developer, never in the
     issue. No channel is named.
   - **The channel for the pictures (Armored Wheels, 2026-11-30):** decided when the repo goes public; the game's
     text stays "privately to the developer". While the repo is private, attaching the pictures zip to the issue is
     private in practice (only the owner and people added see it), as done in play72_1. GitHub has no private
     messages: once the repo is public, every comment and attachment is public, so **before going public**, delete
     the pictures attached to issues and name a private channel (Discord, email) in the menu's note.
   - **No automatic upload** (no server, no key in the exe, no game art held anywhere). Still true for reports; since stop 80
     the launcher can send text logs, only if the player chooses it: [log-collector.md](log-collector.md).

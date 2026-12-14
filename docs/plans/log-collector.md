# Plan: logs sent by choice (stop 80, for 0.1.2)

Asked by Armored Wheels, 2026-12-10: get logs from the PCs that run the port, only from players who agree, and let each
player choose what to send and change it at any time.

## Decided by Armored Wheels

- Delivery: automatic and private. The launcher sends the log to a small free online mailbox that only the developer can
  read. The developer makes that account.
- The player picks one of four, and can change it at any time:
  1. **Do not send anything.**
  2. **Errors only, no PC details:** the port's version and the error lines.
  3. **Only when it goes wrong** (crash, freeze, failed build): the log, the port's version, Windows version,
     processor, graphics card, settings.
  4. **After every session:** the same as 3, also when all went well.
- In every option: user name and folder names taken out, no saves, no pictures, no game data.

## Filled in here (Armored Wheels can change any of it before 0.1.2)

- The question comes once, at the first start of the launcher (also after an update). Nothing is sent before an answer;
  closing the question means "do not send".
- The choice is also in the settings window ("Logs: ...") and in the Insert menu's Report tab.
- "Show what is sent" opens the exact text made from the player's own last session.
- Every log sent is also kept on the player's PC, byte for byte, in `sent-logs\`, for 30 days.
- The mailbox deletes every log after **30 days**. "Delete the logs I sent" in the same window deletes them at once.
- No number that ties one player's logs together: each log has its own random code, kept only in `sent-logs\` and the
  mailbox. That code is what deletes it.
- A log that cannot be sent (offline, mailbox full) is dropped, not tried again.

## The mailbox: a Cloudflare Worker with a D1 database

Limits read on Cloudflare's own pages on 2026-12-10 (developers.cloudflare.com: workers/platform/limits and pricing,
d1/platform/limits and pricing, kv/platform/limits, r2/pricing):

| | Free plan | Needed here |
|---|---|---|
| Workers | 100,000 requests a day, 10 ms processor time each | a few per player and day |
| D1 (database) | 500 MB per database, 100,000 rows written and 5 million read a day, 2 MB a row | a log is 10 to 200 KB |
| Over the limit | an error, no bill | logs are refused until the next day |

Why not the others: KV allows 1,000 writes a day and cannot count reliably; R2 is for big files. The pages do not say
whether signing up needs a payment card: if the sign-up asks for one, stop and look again.

**The client is public, so it holds no secret.** Anyone can post to the mailbox; nobody but the developer can read it:

- It takes only text that starts like a DoC Recomp log, at most 256 KB, with a random code.
- At most 30 logs per sender and 300 logs or 30 MB in all per day, and 300 MB in all. To count senders it keeps a
  scrambled form of the internet address, with a key that changes every day, and deletes it the next day.
- Reading needs a password of at least 20 characters that only the developer has (a Worker secret). 20 wrong tries a
  day per sender.
- Logs older than 30 days are deleted every day and whenever a log comes in.
- The reading page shows logs as plain text only, so junk cannot run anything in it.

## Parts

| Part | Where |
|---|---|
| Mailbox, reading page, set-up steps | `mailbox/` (`worker.js`, `README.md`, `setup.ps1`); tests `mailbox/test/` |
| What goes into a log, and what is taken out | `launcher/log_report.*` (no window, no network; tested by `launcher/log_report_test.cpp`) |
| The question, sending, the preview, deleting | `launcher/log_sender.*` |
| The mailbox's address | `launcher/log_mailbox.h`. **Empty: no question, no choice shown, nothing sent** |
| Crashes named in the log | `runtime/crash_note.cpp`; freezes (all threads waiting, or nothing drawn, for 20 s) and their end in `runtime/stall_watchdog.cpp` |

The launcher now stays in the background while the game runs (it used to close), so it can see how the game ended. It
never shows anything then. Each restart from the Insert menu goes through a launcher too. If an installer needs
its file (an update), it closes at once, without sending.

What counts as "goes wrong": the game crashed, was closed by force, ended with an error, or was standing still when it
was closed; a step of the build failed.

## Taken out of a log

The install folder becomes `<game folder>`, the disc `<disc image>`, every other path `<folder>`; the Windows user
name and the PC's name go wherever they stand as a word. Not sent at all: the lines the game itself prints, code lines
the compiler quotes, the disc, texture, upscaler and screen lines of `settings.ini`, and the game's own controls table.
"Errors only" also loses the names of the processor, the graphics card and other programs' files.

**Stop 82 (2026-12-14), after the first ten player logs:** two "closed by force, ended with 1067" logs under "errors" had
nothing to go on, and a Vega 8 log could not say whether vsync or the card was the cost. Now:
- every log with PC lines also has `display:` (the refresh rate of the screen the game opens on, settings `monitor=` or
  the main one), `install:` (installer / RecompLauncher / Quiver Launcher / zip) and `fields per second:` (average, worst
  minute, slowest second, from the runtime's `[fields] minute N` line, `runtime/pcsx2gs/dod_pcsx2_gs.cpp`);
- "errors" after a crash, a freeze or a forced close also has the PC lines and the log's last 40 lines (other programs'
  files still go). A good session with error lines stays as before.
- "errors" chosen before this, when it said "no PC details", stays as before: the window writes `send_logs_wording=2`
  with each choice (the settings window and the Insert menu keep it), and without it nothing more is sent. Pressing OK in
  the window on the new words counts as choosing again.
- `log_report_test --samples` prints one log of each kind to read by eye.

## Steps

1. Plan (this page).
2. Mailbox and reading page, tested against a local stand-in for D1.
3. Client, tested against that local mailbox: four choices, changing them, offline, server errors, a crash, a freeze, a
   failed build, the exact bytes.
4. Public texts: `README.md`, the settings window, `docs/privacy.md`.
5. **Needs the developer:** the Cloudflare account (`mailbox/README.md`), then its address in `log_mailbox.h`, one
   real log of our own, and the 0.1.2 release.

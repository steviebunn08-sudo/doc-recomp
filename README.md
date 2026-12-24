# DoC Recomp

A fan-made PC port of **Dirge of Cerberus: Final Fantasy VII** (PlayStation 2, US version), made by static
recompilation: the game's own code is translated into a Windows program on your PC, from your own disc.

**This is a pre-alpha.** Chapters 1 and 2 have been played through. Nobody has played further yet, so expect bugs and
keep copies of your saves.

**[Download](https://github.com/steviebunn08-sudo/doc-recomp/releases)** |
**[Report a problem](https://github.com/steviebunn08-sudo/doc-recomp/issues)** |
[Privacy](docs/privacy.md) | [Credits](CREDITS.md) | [Developer notes](docs/developer-notes.md)

There is no game in here: no code, pictures, music or other data of it. You need your own copy of the US disc. This
project is not made, approved or supported by Square Enix or Sony.

## What you need

- **Your own US disc** of the game (SLUS-21419) as an uncompressed `.iso` file. Other regions do not work yet:
  **support for other regions is coming soon**, starting with the European (PAL) disc, then the Japanese ones.
- **Windows 10 (version 1803 or later) or 11**, 64-bit.
- **A processor with AVX2** (most made since 2013), better with 4 threads or more.
- **A DirectX 11 graphics card**, better with 2 GB of its own memory or more.
- **8 GB of memory** is a good minimum.
- **6 GB of free disk space** for the first build, besides the disc image. The finished install takes about 0.7 GB.
- **Internet** for the first build: about 250 MB of free build tools are downloaded.

It has only been run on two PCs so far, so the lower limits are careful guesses. The installer checks your PC and says
what it thinks.

## Install

1. Download `DoC-Recomp-Setup-<version>.exe` from the
   [releases page](https://github.com/steviebunn08-sudo/doc-recomp/releases) and run it. It is not signed (a signature
   costs money), so Windows may warn: "More info", then "Run anyway". The release page has its SHA-256 if you want to
   check the file first.
2. Choose your disc image when it asks.
3. At the end it builds the game from your disc. This takes 3 to 30 minutes, once, with a window that shows the
   progress.
4. The settings window opens. Choose your screen and press Play. In the game, **Insert** (or the Home button of a
   controller) opens the port's menu.

## Update

The launcher looks on this GitHub page for a newer version each time it starts, and asks before it does anything. **An
update builds the game again from your disc, which takes a few minutes**, so it tells you that first and you can say
no. Saves, settings, texture packs and HD movies are kept. "Check for updates" in the settings window looks right
away, and the box "Look for a newer version at every start" turns it off. For this, GitHub sees an ordinary web
request with the launcher's version, and nothing else about you or your PC.

Version 0.1.0 has no update check. Download the newest installer once and run it over your install.

## Sending logs: your choice

From version 0.1.2 on, the launcher can send logs to the developer, which helps to find bugs. **It asks first, and sends
nothing unless you say yes.** You choose one of four:

1. **Do not send anything.**
2. **Errors only:** the port's version and the error lines. After a crash, a freeze or a forced close also your Windows
   version, processor, graphics card, screen rate and the game's speed, and the log's last 40 lines (from 0.1.4; if you chose this before,
   nothing more is sent until you pick it again).
3. **Only when it goes wrong** (a crash, a freeze, a failed build): the log, the port's version and settings, your Windows
   version, processor, graphics card and screen rate, and how the port was installed.
4. **After every session:** the same, also when all went well.

Change it at any time with "Logs" in the settings window, or Insert > Report in the game. Your user name and folder names
are taken out first, and saves, pictures and game data are never sent. Logs are deleted after 30 days, or sooner if you
press "Delete the logs I sent". All details: **[Privacy](docs/privacy.md)**.

## Report a problem

In the game: **Insert > Report**. Write what happened, save the report, then "Report on GitHub". Your browser opens
with the report filled in; drag the `_report.zip` into it and submit. You need a free GitHub account. The report has
your Windows version, processor, graphics card, the port's settings and its logs. Your Windows user folder's name is
taken out of it.

If the game does not start, [open an issue](https://github.com/steviebunn08-sudo/doc-recomp/issues/new/choose) and add
`install.log` and `last-run.log` from the install folder (`%LOCALAPPDATA%\Programs\DoC Recomp`). Look through them
first: they contain folder names.

**Please never post pictures, videos or files of the game in an issue.** The `_pictures_private.zip` that a report can
make is for the developer only. Keep it; if it is needed, you are asked for it in the issue.

## What works

- The game runs at its own full speed, 60 fields a second, with sound, movies, subtitles, saves and controllers.
- Sharper picture up to 4K, true 16:9 widescreen, wider field of view, anti-aliasing, sharpening, and the game's blur
  and glow can be turned down or off.
- Keyboard and mouse through the game's own support, and every key and button can be changed.
- **HD texture packs** in PCSX2's format. The one it was tested with is **1vierock's "Dirge of Cerberus HD"**: get it
  from [the creator's page](https://sites.google.com/view/vierockretrohd/ps2/ff7-dirge). It is the creator's own work,
  it is not part of this port and it is never given out here.
- HD movies that you make yourself from your own disc.

## Known problems

- Nothing after chapter 2 has been tried.
- After a Phoenix Down revives Vincent, a sound sometimes keeps repeating. It comes and goes, and the cause is not
  known.
- For a moment, two pictures can be mixed at the cut into the first chapter's last boss.
- Two things come from the original game and are not faults of the port: uneven vehicle movement in the chapter 2
  cutscenes, and a HUD drawn for 4:3 that widescreen makes wider.
- The first seconds of a new area can stutter while the graphics card prepares.
- The 7-minute opening movie needs a fast processor: on AMD Ryzen 5000 (Zen 3) CPUs it plays at 53-57 fields a
  second instead of 60, whatever the graphics settings.
- Supersampling 2x draws at twice the GS scale and needs about an RTX 4070 or RX 7800 XT; on slower cards it drops
  fights below 60. The Insert menu says when the graphics card falls behind.

## How this is made

This port is built **mostly by AI**: the code, patches, tools and notes are written by Claude (Anthropic's Claude
Code), directed and playtested by **Armored Wheels**. Commits made this way carry a `Co-Authored-By: Claude` line. Every
change is tested by running the game, but review the code before you use it elsewhere.

It stands on other people's work: [PS2Recomp](https://github.com/ran-j/PS2Recomp),
[PCSX2](https://github.com/PCSX2/pcsx2), [PS2Recomp-Fixer](https://github.com/w1284603830/PS2Recomp-Fixer),
[KillzoneRecomp](https://github.com/drakolordx7/KillzoneRecomp) and many more. **[CREDITS.md](CREDITS.md)** names
everyone and what each did.

## Current state

*Last update: 2026-12-24 (stop 87, after 0.1.4).* Chapters 1 and 2 play through. **0.1.4** (pre-release) brings the fixes made
since 0.1.3: the logs players choose to send say more (how the port was installed, the screen's refresh rate, fields a
second, and the last log lines after a crash or freeze); the 5-6 s "stall" logged at the SQUARE ENIX logo is gone (it
was the game's own logo hold); the first build no longer needs Windows' tar.exe and waits out a virus scanner; and the
Controls tab can show a laptop keyboard and trackpad, with Ctrl+M opening the menu on keyboards without Insert (Ctrl+1,
7 and 0 stand for F1, F7 and F10). **Since then, not released yet:** the settings window and the Insert menu follow
Windows' language (English, French, German, Spanish, Italian), and the European (PAL) disc builds and runs up to its
first level at 50 Hz, in the language of Windows (the fade after its difficulty menu draws cleanly since stop 85). The settings window and the Insert menu now say what supersampling costs, and the game says when the graphics
card falls behind (stop 86). The music no longer gets stuck repeating a moment of itself for ever, with other sounds
missing (stop 87; not yet confirmed in a long play session). From players' reports (fixes not yet confirmed by them): a full stick diagonal runs (issue
#2), PlayStation pads that GLFW has no mapping for are mapped (issue #4), and the 0.1.4 build failures and the early
crash on Windows 10 are fixed. The
PAL build stays behind a developer switch until a person has played it
([plan](docs/plans/other-regions.md)). Every step so far is in [docs/roadmap.md](docs/roadmap.md), and building from source,
all settings and the changes to PS2Recomp are in [docs/developer-notes.md](docs/developer-notes.md).

## Licence

[GPL-3.0](LICENSE), like the projects it builds on. The licences of everything in the installer are in
[installer/THIRD_PARTY.txt](installer/THIRD_PARTY.txt). The licence covers this project's own tools and code. It gives no
rights to the game, and nothing of the game may be added here.

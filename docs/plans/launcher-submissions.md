# Submitting DoC Recomp to game launchers (stop 81, 2026-12-11)

Two launchers list fan-made PC ports: **Quiver Launcher** (decided) and **RecompLauncher** (probably). Armored Wheels
sends both forms: they need an account, a personal statement and pictures. Nothing has been sent yet.

"Recomp launcher" is taken to be [elripalda/RecompLauncher](https://github.com/elripalda/RecompLauncher)
([recomplauncher.com](https://recomplauncher.com)): about 5,700 stars and a catalog of 2,883 projects. The other
projects with that name are set-up tools of single authors, without a catalog to submit to.

## In short

| | Quiver Launcher | RecompLauncher |
|---|---|---|
| Our release 0.1.2 as it is | Works: it runs Inno Setup installers | **Nothing to play: it never runs installers** |
| Marked as a pre-release | Fine: a project with only pre-releases is offered its newest one | Fine in the launcher's code (same rule); the website's form may not fill itself in |
| What has to change | Two small fixes, **made, in 0.1.3** | A zip next to the installer, **script made, in 0.1.3** |
| A picture of the port running | Needed, 1 | Needed, 1 to 4, **in game, not a menu** |
| AI question | None / some / **mostly AI-generated** | Yes or no, and what for |
| Who sends it | An account (GitHub, Discord or a name) | A free developer account with the GitHub account that owns the repo |

**Advice: publish 0.1.3 first, then send both forms.** Not released yet: that needs the owner's yes.

## What was checked

Read on 2026-12-11 in the launchers' own code and sites (sources at the end). Nothing was installed through either
launcher, and the forms' last step was not tried.

### Quiver Launcher (4.3.0)

- **Install:** it starts our setup in its own window and suggests a folder of its own (`/DIR=`). The player clicks
  through the usual pages. It then starts `DoC Recomp.exe`, not `doc_recomp.exe`: several programs are in the folder, so it
  takes the one Windows shows as the app's icon, which is ours.
- **Updates:** Quiver does them, by running the new setup over the old one. Our own update check is off in its copies.
  Players choose "wait 48 hours" or "right away".
- **Uninstall:** it runs our uninstaller silently, then puts the whole folder, **saves included**, in the Recycle Bin.
  It backs the saves up first, *if it knows where they are*.
- **Saves:** it skips every folder with "cache" in its name when it looks for saves by itself, and ours are in
  `cache\mc0`. A place named in the catalog is accepted: **`app/cache/mc0` and `app/cache/mc1` must be in our entry.** The
  form has no field for it, so it is in the notes to the maintainers below.
- **The launcher in the background:** Quiver counts a game as running until the program it started has ended, so the few
  seconds of sending a log count as play time. Holding Start + Select together closes the game (a Quiver setting); a log
  would then say "closed by force" or not be sent.
- **One copy per PC:** the installed copy and a Quiver copy share one entry in Windows' list of apps. Whoever has both
  loses the entry of the first, and uninstalling one takes the entry away. **So do not test Quiver's install on the PC
  with the main copy without a backup of it.**
- **Review:** an automatic check of the repo, then a person. Every new file waits 48 hours and is scanned for viruses.

**Found and fixed for 0.1.3:**

1. Our uninstaller showed "Your saves are still here. Delete them too?" even in a silent uninstall, while Quiver was
   already removing the folder: "No" kept nothing. It no longer asks then, and leaves the saves alone.
2. The setup's last page can start the launcher before Quiver has marked the folder as its own, so ours could offer an
   update that Quiver holds back. No update is offered on that one start now (`--after-setup`).

### RecompLauncher (0.95 Beta 1)

- **It only plays portable files.** With an installer alone it tells the player to run the setup by hand and pick the program.
  `scripts\make_zip.ps1` makes `DoC-Recomp-<version>-windows-x64.zip` from the same files as the installer.
- **`recomplauncher.json`** at the top of that zip (`installer/recomplauncher.json`) says which program starts
  (`DoC Recomp.exe`) and where the saves are. It skips folders called `cache` too, unless they are named like this.
- **Updates:** it does them, and asks that a game never updates itself. Our update check is now off when it starts the game
  (`RECOMPLAUNCHER=1`), also behind the "Check for updates" button.
- **Uninstall:** it copies the saves first, unless the player asks for them to go too.
- **First start:** our launcher asks for the disc and builds, as always. The form calls this "It needs to be built
  or set up first", and shows the player our steps. *Later, if wanted:* its one-click "Easy Setup", which needs a build step
  without windows and a way to pass the disc in. It also recommends reading CHD discs; we read only `.iso`.
- **Virus check:** 1 or 2 warnings on VirusTotal pass, 3 or more put it on hold. Our files are not signed, so a warning or
  two is likely.
- **Players can hide AI-made ports** with a switch on the site. Quiver has the same.

**Tested here:** the new uninstaller against the old one; the five ways of starting the launcher against a local
server (an ordinary start asks for updates; after the setup, from RecompLauncher and from Quiver it does not); a whole
game build from the unpacked zip, started as RecompLauncher does. **Not tested:** either launcher itself.

## Pictures

Both need at least one **picture of the port running**, which only the player can make, and which shows the game's
pictures. It goes to their site, never into this repo. Quiver: up to 5 MB; it should show something recognisable, like the
window's title bar. RecompLauncher: in game, not a menu or a mock-up, up to 8 MB. **Whether to send game pictures is
Armored Wheels' decision.** For Quiver our own settings window, which holds nothing of the game, may be enough, but a
maintainer could ask for more.

F10 (or Insert > "Take a screenshot") saves one into `screenshots` next to the game.

Everything else is our own art from `assets/branding/`:

| Field | File |
|---|---|
| Icon (both) | `app_icon_512.png` |
| Grid / Header, 920 x 430 | `steam_capsule_920x430.png` |
| Backdrop / Background | `steam_hero_1920x620.png` (RecompLauncher would like 3840 x 2160: leave it empty if it looks bad) |
| Logo | `steam_logo_1280x400.png` |
| Cover, 600 x 900 (Quiver, after approval) | `steam_cover_600x900.png` |

## Quiver Launcher: the form

<https://quiverlauncher.com/submit> (sign in first). Tip: the [developer portal](https://quiverlauncher.com/developer)
can fill in most of it from the repo.

| Field | Answer |
|---|---|
| What are you submitting? | A port (recompilation of an existing game) |
| Repository URL | `https://github.com/steviebunn08-sudo/doc-recomp` |
| Which games does it port? | `Dirge of Cerberus: Final Fantasy VII`, year `2006` (add it if it is not in the list) |
| Screenshot of the app running | your own, see Pictures |
| Project name | `DoC Recomp` |
| Team or author | `Armored Wheels` |
| Porting method | Static recompilation |
| Original console | PlayStation 2 |
| Tags (at most 12) | `final fantasy, widescreen, increased internal resolution, controller support, keyboard and mouse, texture packs` |
| Icon URL | `https://raw.githubusercontent.com/steviebunn08-sudo/doc-recomp/main/assets/branding/app_icon_512.png` |
| Where have you run it? | Windows |
| I'm the developer of this project | tick |
| How much AI did you use to build it? | **Mostly AI-generated** |
| Media | leave empty |
| "I've personally installed and run this project, and it doesn't ship copyrighted game files." | tick, after you played the release yourself |

Notes for maintainers (at most 1,000 characters):

```text
Pre-alpha. Chapters 1 and 2 have been played through, nothing later. Run on two Windows PCs so far.

Needs the player's own US disc (SLUS-21419) as an uncompressed .iso. The download has no game code or data: the first start builds the game on the player's PC, 3 to 30 minutes, and downloads about 250 MB of free build tools.

The code is written by AI (Claude), directed and playtested by me.

Install: please offer the DoC-Recomp-Setup-*.exe file (Inno Setup, no admin rights). The program to start is "DoC Recomp.exe", not doc_recomp.exe.

Saves: please set the save places to app/cache/mc0 and app/cache/mc1. They are in a folder called "cache", so Quiver does not find them by itself, and an uninstall would lose them.

Releases are marked as pre-releases on purpose. The launcher's own update check is off in copies that Quiver installed. It asks once whether it may send logs to me; nothing is sent unless the player says yes.
```

After approval, in the developer portal: check the save places and the program, and add the cover, header, background and logo.

Description, if it asks for one:

```text
A fan-made PC port of Dirge of Cerberus: Final Fantasy VII (PlayStation 2, US version), built on your PC from your own disc by static recompilation. Pre-alpha: chapters 1 and 2 have been played through, so expect bugs after that and keep copies of your saves. Sharper picture up to 4K, 16:9 widescreen, controller or keyboard and mouse, and HD texture packs in PCSX2's format. You need your own US disc (SLUS-21419) as an .iso file. Made mostly by AI (Claude), directed and playtested by Armored Wheels.
```

## RecompLauncher: the form

**Only after a release that has the zip.** <https://recomplauncher.com/submit?platform=pc>. For a GitHub project it needs
the free [developer account](https://recomplauncher.com/dev?signup=1), signed in with the GitHub account that owns the repo.

**Step 1, Your Project**

| Field | Answer |
|---|---|
| GitHub or GitLab project | `https://github.com/steviebunn08-sudo/doc-recomp`, then "Look It Up" |
| Name | `DoC Recomp` |
| Made by | `Armored Wheels` |
| Email | your choice; it is how they answer you |
| Version | `0.1.3` |
| Which game is it? | One Game; "Find Your Game": Dirge of Cerberus: Final Fantasy VII |
| Original console | PlayStation 2 |
| Which copy players need | `USA disc, SLUS-21419, as an uncompressed .iso` |
| Builds | Windows only: `DoC-Recomp-*-windows-x64.zip` |
| VirusTotal | optional; skip it, they scan it themselves |

**Step 2, Easy Setup**

| Field | Answer |
|---|---|
| Does it support quick install? | **It needs to be built or set up first** |
| Does it support settings in the launcher? | No |
| Would you add them in a future update? | Maybe |

The steps for players:

```text
Press Play. DoC Recomp opens and checks your PC.
Choose whether logs may be sent to the developer. Nothing is sent unless you say yes.
Choose your own US disc image (SLUS-21419, .iso).
Wait while the game is built from your disc: 3 to 30 minutes, once. It downloads about 250 MB of free build tools and needs 4 GB of free space.
Choose your screen in the settings window and press Play.
After an update the game is built again, which takes a few minutes.
```

**Step 3, Details and Art**

| Field | Answer |
|---|---|
| Recomp Achievements | Not yet |
| What it has | tick: Widescreen, 4K, Texture packs, Controller support, Keyboard and mouse. **Leave "60 FPS" empty**: the game runs at its own speed, there is no 60 fps mode yet |
| One-line summary | `Dirge of Cerberus: Final Fantasy VII on PC, built from your own US disc. Pre-alpha.` |
| Description | the text above |
| What players need | `Your own US disc (SLUS-21419) as an .iso, Windows 10 or 11, a processor with AVX2, a DirectX 11 graphics card, 4 GB free for the first build, and internet for the build tools.` |
| Did AI tools help make it? | **Yes**: Code, Art, Writing |
| In a few words | `Mostly made by AI: Claude wrote the code, notes and icon art. Armored Wheels directs and playtests.` |
| Web links | leave empty |
| Pictures | Icon, Grid, Logo from the table above, and your screenshots |

Credits:

```text
Directed and playtested by Armored Wheels, written mostly by AI (Claude). Built on PS2Recomp (ran-j and contributors), PCSX2, PS2Recomp-Fixer (She39), KillzoneRecomp (drakolordx7) and more. Everyone is named in CREDITS.md in the repository. Not made, approved or supported by Square Enix or Sony.
```

**Step 4, Review and Send.** "Anything else?":

```text
Our releases are marked as pre-releases on purpose (pre-alpha), and there is no full release yet. The zip has a recomplauncher.json with the program and the save folders. The installer (.exe) next to it is for players without a launcher: please use the zip.
```

Tick "I made this, or I'm allowed to submit it", then "Send It".

## Order of work

1. **Owner:** say yes to 0.1.3. Then a session makes it: `VERSION`, release text, `make_payload.ps1`, `iscc`, **`make_zip.ps1`**,
   test over the main copy, publish the installer and the zip.
2. **Owner:** play a few minutes of that release (sound, controls, a fight), and take the pictures.
3. **Owner:** Quiver's form. Then RecompLauncher's, if still wanted.
4. After approval: the save places and art in Quiver's portal, and a line in our README about where the port is listed.
   **Art: cancelled 2026-12-23.** Quiver had already set up the library art for the listing, so ours (commit `3a46444`,
   `assets/branding/quiver_*`) is not uploaded. The files stay in the repo for other uses.
5. Later, on a PC without the main copy: install, update and uninstall through each launcher.

## Player feedback on Quiver

Everything players say on the listing goes here, without their names.

| Date seen | Where | What | Status |
|---|---|---|---|
| 2026-12-23 | Quiver Launcher, the listing's only review | Performance: slow video (movies) and slow game | Open. The 0.1.4 logs (74, read 2026-12-23, kept off the repo) hold none from the reviewer: the only Quiver install stopped at the disc check (a European disc) three times. Likely causes from other players: (1) supersampling 2x, often with a 4K picture on a 1440p screen (GS scale 6-8), makes the game wait on the graphics card every second (300-800 ms a second) at 50-55 fields/s, even on an RTX 5060/5070; scale 4 without it holds 59.5+. Both are off by default; nothing warns. (2) The long opening movie ran at 53-57 fields/s on two fast PCs with no graphics-card wait logged (cause not known: decoding or pacing). (3) Weak graphics (Steam Deck: 36 fields/s at scale 2). (4) "Save movies as they play" (opt-in) froze a laptop's movie for 20 s |

## Sources

- Quiver: [its repo](https://github.com/QuiverLauncher/quiver-launcher) (`apps/launcher/src-tauri/src/setup.rs`, `session.rs`, `saves.rs`,
  `lib.rs`, `docs/cloud-saves.md`, the texts in `packages/i18n/locales/en.po`) and the [form](https://quiverlauncher.com/submit): its
  questions were read from the site's public page code, because the form itself only shows after signing in.
- RecompLauncher: [its repo](https://github.com/elripalda/RecompLauncher) (`docs/ADD-SUPPORT.md`, `src-tauri/src/install.rs`, `lib.rs`,
  `catalog.rs`, `saves.rs`), the [SDK guide](https://github.com/elripalda/RecompLauncher-SDK/blob/main/docs/guide.md), the
  [form](https://recomplauncher.com/submit?platform=pc) and the [terms](https://recomplauncher.com/terms).
- Neither catalog had a Dirge of Cerberus port on 2026-12-11.

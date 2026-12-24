# Privacy: what DoC Recomp sends

**Nothing, unless you choose it.** This is about version 0.1.2 and later; older versions cannot send logs.

## Logs

The first time you start the launcher it asks if it may send logs to the developer. If you close the question, the answer is
no. You choose one of four:

| Your choice | What is sent | When |
|---|---|---|
| **Do not send anything** | nothing | never |
| **Errors only** | the port's version, how the game ended, and the error lines of the log; after a crash, a freeze or a game closed by force also your Windows version, processor, graphics card, screen refresh rate, how many pictures a second the game showed, and the log's last 40 lines | after the game closes, only if there were errors; after a failed build |
| **Only when it goes wrong** | the log, the port's version and settings, your Windows version, processor, graphics card and screen refresh rate, how many pictures a second the game showed, and how the port was installed (installer, zip, or a game launcher) | after a crash, a freeze, a game closed by force, or a failed build |
| **After every session** | the same | every time the game closes; after a failed build |

If you chose "Errors only" before 0.1.4, when it promised no PC details, your logs stay as they were until you pick a
choice again in that window.

**Change it at any time:** the "Logs" button in the settings window, or **Insert > Report > Send logs** in the game. It counts
at once.

**See it:** "Show what is sent" in that window opens the text made from your own last session. Everything that was sent is also
kept on your PC for 30 days, exactly as it went, in the `sent-logs` folder next to the game.

**Never sent, whatever you choose:** your Windows user name, your PC's name, folder names, where your disc image is, saves, pictures,
sound, or anything of the game. The launcher takes the names and folders out of the text before it sends it. A log does
have the times it was made.

**Where it goes:** over an encrypted connection to the developer's mailbox, a small program on the developer's own account at
[Cloudflare](https://www.cloudflare.com/privacypolicy/). Only the developer, Armored Wheels, can open it. The logs are used to fix this port and for
nothing else, and are not given to anyone. The developer may have them read by an AI helper (Claude), which writes much of this port's code.

**How long:** 30 days, then the mailbox deletes them by itself. Copies saved to look into a problem are deleted when it is fixed.

**Delete them sooner:** "Delete the logs I sent" in the same window. It uses the `sent-logs` folder, so keep that folder if you may
want this. Each log has its own random code and no number that ties your logs together, so without the folder nobody can tell which
logs are yours.

**Your internet address:** as with every web page, Cloudflare sees it when the launcher connects. The mailbox does not store it. To
stop floods of junk it keeps a scrambled form of it until the next day, apart from the logs.

## Updates

Each time it starts, if you leave the box ticked, the launcher asks GitHub for this project's releases. GitHub sees an ordinary web request, with
your internet address and the launcher's version.

## Bug reports

Insert > Report makes files on your PC. They are sent only when you submit them on GitHub yourself, where everyone can read them.

## Questions

[Open an issue](https://github.com/steviebunn08-sudo/doc-recomp/issues). Issues are public, so do not put private things in one.

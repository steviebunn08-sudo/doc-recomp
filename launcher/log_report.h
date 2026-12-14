// The logs a player can choose to send (stop 80, docs/plans/log-collector.md), the parts without a window or the
// network: what a log says for each choice, and what is taken out of it. Tested by log_report_test.cpp.
#pragma once

#include <string>
#include <vector>

namespace logs
{
    // settings.ini send_logs=: off / errors / problems / always; anything else: not asked yet.
    enum class Choice
    {
        NotAsked = -1,
        Off,
        Errors,   // the version and the error lines, when there are any; after a crash, a freeze or a forced close also
                  // the PC lines and the log's last lines (stop 82)
        Problems, // a crash, a freeze, a failed build: the log, the version, this PC's Windows, processor, graphics card
        Always    // the same after every session
    };
    Choice choiceFrom(const std::string &name);
    const char *nameOf(Choice c);

    // What must not leave the PC, and the names "Errors only" leaves out. UTF-16 as Windows gives them.
    struct Private
    {
        std::wstring gameFolder;
        std::wstring disc;                // the disc image's full path
        std::vector<std::wstring> folders; // other names of these (8.3 short paths): gameFolder's
        std::vector<std::wstring> names;  // the user's and the PC's names
        std::vector<std::wstring> parts;  // processor, graphics card
    };

    struct Pc
    {
        std::string windows, processor, graphics;
        std::string install; // stop 82: "installer", "RecompLauncher", "Quiver Launcher" or "zip"
        std::string display; // the game's screen's refresh rate: "60 Hz (main screen)"
    };

    struct Session
    {
        std::string log;             // last-run.log's text
        unsigned long exitCode = 0;
        std::string version, settings; // settings.ini's text
        Pc pc;
        // "errors" chosen before stop 82, when it promised no PC details: those logs stay as they were.
        bool errorsAsBefore = false;
    };

    // "crash", "freeze", "closed by force", "error", "session", or "" when the player only looked at the settings
    // window and quit.
    std::string kindOf(const std::string &log, unsigned long exitCode);

    // The text to send, or "" when this choice sends nothing for this session. example: as if it had gone wrong, to
    // show the player what a log looks like.
    std::string sessionLog(Choice c, const Session &s, const Private &p, bool example = false);

    // The same for a step of the build that failed; log: install.log's text (only its last run is used).
    std::string buildLog(Choice c, const std::string &step, const std::string &error, const std::string &log,
                         const std::string &version, const Pc &pc, const Private &p);

    // Takes the folders and names out. Always the last thing done to a text.
    std::string clean(const std::string &text, const Private &p);
}

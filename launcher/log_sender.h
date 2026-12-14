// Logs a player chose to send (stop 80, docs/plans/log-collector.md): the question, the sending, the player's own copies
// and deleting them. What a log says is log_report.*, where it goes log_mailbox.h.
//
// The choice is send_logs= in settings.ini (off / errors / problems / always), read again each time, so a change counts
// at once. No answer yet, or "off": nothing is made and nothing is sent. A log that cannot be sent is dropped.
// DOC_LOG_URL=<address>: send there instead, for tests.
#pragma once

#include <filesystem>
#include <string>

#include <windows.h>

namespace logs
{
    // install: how this copy came, for the logs (stop 82): "installer", "RecompLauncher", "Quiver Launcher" or "zip".
    void setUp(const std::filesystem::path &gameFolder, const char *version, const std::string &install);
    bool available(); // there is a mailbox to send to

    // The window with the four choices. first: the question at the first start; closing it then means "do not send".
    void askFirstTime(); // only when there was no answer yet
    void showChoice();

    // The game ended. runId: the DOC_RUN_ID it was started with, which its log's first line repeats.
    void gameEnded(unsigned long exitCode, const std::string &runId);
    // A step of the build failed: sent on a thread of its own; waitForSending before the launcher closes.
    void buildFailed(const std::string &step, const std::string &error);
    void waitForSending();
}

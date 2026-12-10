// Add to Steam (stop 77): DoC Recomp as a non-Steam game in the player's Steam library.
// "DoC Recomp.exe --add-to-steam" (the settings window's button and the installer's option run it) and
// "--remove-from-steam" (the uninstaller). Steam keeps non-Steam games in userdata\<account>\config\shortcuts.vdf,
// a binary key-value file; Steam must be closed while it is written, or it writes its own copy back on exit.
#pragma once

#include <filesystem>
#include <string>

namespace steam
{
    // Adds (or updates) the shortcut to launcher for the Steam account last signed in. Closes Steam first if it is
    // open (asking, unless quiet) and starts it again after. Returns 0 done, 1 not done; message says why.
    int addShortcut(const std::filesystem::path &launcher, const std::wstring &name, bool quiet, std::wstring &message);

    // Removes every shortcut to launcher from every Steam account on this PC.
    int removeShortcut(const std::filesystem::path &launcher, bool quiet, std::wstring &message);
}

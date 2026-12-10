// The launcher's hardware check (stop 76): can this PC run the port at all, and what may make it slow.
// Shown before the first build and by "DoC Recomp.exe --check" (the installer runs that in step 3).
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace hw
{
    enum class Level
    {
        Ok,
        Warn, // runs, but may be slow or is untried
        Fail  // cannot run
    };

    struct Item
    {
        std::wstring what;  // "Processor"
        std::wstring found; // "AMD Ryzen 9 5900X, 24 threads, AVX"
        Level level = Level::Ok;
        std::wstring note;  // why it is a warning or a failure
    };

    // freeSpaceFor: the folder the build writes into; checked for room only when needBuildSpace.
    std::vector<Item> check(const std::filesystem::path &freeSpaceFor, bool needBuildSpace);
    Level worst(const std::vector<Item> &items);
    std::wstring report(const std::vector<Item> &items); // one line per item, for a message box and install.log
}

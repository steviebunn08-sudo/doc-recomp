// Unpacking the build tools without Windows' tar.exe, and moving a freshly unpacked folder into place (0.1.4).
// Player logs of 0.1.3 showed both failing: a trimmed Windows 10 without System32\tar.exe, and "Access is denied" when
// the unpacked folder was renamed while a virus scanner or the search indexer still held its new files.
#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace unpack
{
    using Log = std::function<void(const std::string &)>;
    using Cancelled = std::function<bool()>;
    using Progress = std::function<void(double)>; // 0..1 of the archive read

    // Unpacks a .zip, .tar.gz/.tgz or .tar into `into` (which must exist) in this process: miniz for zip and deflate,
    // a small tar reader (ustar, pax and GNU long names). Entries that would land outside `into` are refused.
    bool archive(const std::filesystem::path &file, const std::filesystem::path &into, const Progress &progress,
                 const Cancelled &cancelled, std::string &err);

    // Renames `from` to `to`, trying again for about 12 seconds while something holds the new files; then copies and
    // deletes `from` (a source that cannot be deleted yet is left and logged). `to` must not exist.
    bool moveFolder(const std::filesystem::path &from, const std::filesystem::path &to, const Log &log,
                    std::string &err);

    // Deletes what it can of a folder, past files that are held; true when the folder is gone.
    bool removeTree(const std::filesystem::path &dir);

    // \\?\ form of an absolute path, so folders deeper than 260 characters work without the long-path setting.
    std::filesystem::path longPath(const std::filesystem::path &p);
}

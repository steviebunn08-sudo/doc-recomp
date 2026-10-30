// Direct ISO9660 disc-image access for the DoC runtime.
//
// The game's "cdrom0:" reads are served straight from the user's .iso
// (real disc sector numbers, real file layout), so nothing has to be
// extracted except the 4.5 MB boot executable the loader needs on disk.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace doc_iso
{
    struct Entry
    {
        uint32_t lba = 0;   // first 2048-byte sector of the file on the disc
        uint32_t size = 0;  // size in bytes
        bool directory = false;
    };

    // Parse the image's ISO9660 file table. Returns false (with a message on
    // stderr) if the file is not a readable ISO9660 image.
    bool mount(const std::filesystem::path &isoPath);

    bool mounted();
    const std::filesystem::path &imagePath();

    // Look up a disc path. Accepts "cdrom0:\\DIR\\FILE.EXT;1", "\\DIR\\FILE.EXT",
    // "dir/file.ext" etc. Case-insensitive; the ";1" version suffix is optional.
    bool lookup(std::string_view ps2Path, Entry &out);

    // Read a whole file (or len bytes from offset) from the image.
    bool read(const Entry &entry, uint64_t offset, void *dst, size_t len);
    bool readFile(const Entry &entry, std::vector<uint8_t> &out);

    // Boot executable name from SYSTEM.CNF's BOOT2 line, e.g. "SLUS_214.19".
    std::string bootElfName();

    // Copy the boot executable to cacheDir (only if missing or a different size)
    // and return its path. Empty path on failure.
    std::filesystem::path extractBootElf(const std::filesystem::path &cacheDir);
}

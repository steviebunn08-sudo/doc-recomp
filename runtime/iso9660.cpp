// ISO9660 reader for doc_iso.h. Reads the primary volume descriptor and walks
// the directory tree once at mount time; all later lookups hit an in-memory map.
#include "doc_iso.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace
{
    constexpr uint32_t kSector = 2048;

    std::filesystem::path g_image;
    std::unordered_map<std::string, doc_iso::Entry> g_index; // key: "dir/file.ext" lowercase
    bool g_mounted = false;
    std::mutex g_ioMutex;
    std::ifstream g_stream;

    uint32_t le32(const uint8_t *p)
    {
        return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    }

    std::string normalize(std::string_view path)
    {
        // strip device prefix ("cdrom0:", "cdrom:")
        if (const size_t colon = path.find(':'); colon != std::string_view::npos)
            path.remove_prefix(colon + 1);
        std::string out;
        out.reserve(path.size());
        for (char c : path)
        {
            if (c == ';')
                break; // version suffix
            if (c == '\\')
                c = '/';
            if (c == '/' && (out.empty() || out.back() == '/'))
                continue; // leading or doubled separators
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        while (!out.empty() && out.back() == '/')
            out.pop_back();
        // ISO9660 names without an extension are stored as "NAME." on some masters
        if (!out.empty() && out.back() == '.')
            out.pop_back();
        return out;
    }

    bool readRaw(uint64_t offset, void *dst, size_t len)
    {
        std::lock_guard<std::mutex> lock(g_ioMutex);
        g_stream.clear();
        g_stream.seekg(static_cast<std::streamoff>(offset));
        g_stream.read(static_cast<char *>(dst), static_cast<std::streamsize>(len));
        return static_cast<size_t>(g_stream.gcount()) == len;
    }

    void walk(uint32_t lba, uint32_t size, const std::string &prefix,
              std::unordered_set<uint32_t> &visited, int depth)
    {
        if (depth > 32 || !visited.insert(lba).second)
            return;
        std::vector<uint8_t> dir(size);
        if (size == 0 || !readRaw(uint64_t(lba) * kSector, dir.data(), size))
            return;

        size_t pos = 0;
        while (pos < size)
        {
            const uint8_t len = dir[pos];
            if (len == 0)
            {
                // records never cross a sector boundary: skip to the next sector
                pos = (pos / kSector + 1) * kSector;
                continue;
            }
            if (len < 34 || pos + len > size)
                break;
            const uint8_t *rec = &dir[pos];
            const uint32_t childLba = le32(rec + 2);
            const uint32_t childSize = le32(rec + 10);
            const bool isDir = (rec[25] & 0x02) != 0;
            const uint8_t nameLen = rec[32];
            pos += len;

            if (nameLen == 1 && (rec[33] == 0 || rec[33] == 1))
                continue; // "." and ".."

            std::string name(reinterpret_cast<const char *>(rec + 33), nameLen);
            const std::string key = normalize(prefix.empty() ? name : prefix + "/" + name);
            g_index[key] = doc_iso::Entry{childLba, childSize, isDir};
            if (isDir)
                walk(childLba, childSize, key, visited, depth + 1);
        }
    }
}

namespace doc_iso
{
    bool mount(const std::filesystem::path &isoPath)
    {
        g_mounted = false;
        g_index.clear();
        g_stream.close();
        g_stream.open(isoPath, std::ios::binary);
        if (!g_stream.is_open())
        {
            std::cerr << "[iso] cannot open " << isoPath.string() << std::endl;
            return false;
        }

        uint8_t pvd[kSector];
        if (!readRaw(16ull * kSector, pvd, kSector) || pvd[0] != 1 || std::memcmp(pvd + 1, "CD001", 5) != 0)
        {
            std::cerr << "[iso] " << isoPath.string() << " is not an ISO9660 image" << std::endl;
            return false;
        }

        const uint8_t *root = pvd + 156;
        std::unordered_set<uint32_t> visited;
        walk(le32(root + 2), le32(root + 10), "", visited, 0);

        g_image = std::filesystem::absolute(isoPath);
        g_mounted = !g_index.empty();
        std::cout << "[iso] mounted " << g_image.string() << " (" << g_index.size() << " entries)" << std::endl;
        return g_mounted;
    }

    bool mounted() { return g_mounted; }

    const std::filesystem::path &imagePath() { return g_image; }

    bool lookup(std::string_view ps2Path, Entry &out)
    {
        if (!g_mounted)
            return false;
        const auto it = g_index.find(normalize(ps2Path));
        if (it == g_index.end())
            return false;
        out = it->second;
        return true;
    }

    bool read(const Entry &entry, uint64_t offset, void *dst, size_t len)
    {
        if (offset > entry.size || len > entry.size - offset)
            return false;
        return readRaw(uint64_t(entry.lba) * kSector + offset, dst, len);
    }

    bool readFile(const Entry &entry, std::vector<uint8_t> &out)
    {
        out.resize(entry.size);
        return read(entry, 0, out.data(), out.size());
    }

    std::string bootElfName()
    {
        Entry cnf;
        std::vector<uint8_t> bytes;
        if (!lookup("SYSTEM.CNF", cnf) || !readFile(cnf, bytes))
            return {};
        const std::string text(bytes.begin(), bytes.end());
        const size_t boot = text.find("BOOT2");
        if (boot == std::string::npos)
            return {};
        size_t start = text.find_first_of("\\/", text.find(':', boot));
        if (start == std::string::npos)
            return {};
        ++start;
        const size_t end = text.find_first_of(";\r\n", start);
        return text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    }

    std::filesystem::path extractBootElf(const std::filesystem::path &cacheDir)
    {
        const std::string name = bootElfName();
        Entry elf;
        if (name.empty() || !lookup(name, elf))
        {
            std::cerr << "[iso] could not find the boot executable via SYSTEM.CNF" << std::endl;
            return {};
        }

        std::error_code ec;
        std::filesystem::create_directories(cacheDir, ec);
        const std::filesystem::path out = cacheDir / name;
        if (std::filesystem::exists(out, ec) && std::filesystem::file_size(out, ec) == elf.size)
            return out; // already extracted

        std::vector<uint8_t> bytes;
        if (!readFile(elf, bytes))
            return {};
        std::ofstream f(out, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!f)
            return {};
        std::cout << "[iso] extracted " << name << " to " << out.string() << std::endl;
        return out;
    }
}

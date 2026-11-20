// Stop 56 (debug): EE RAM dumps, to find where the game keeps things (its Options > Config bindings) by dumping RAM
// before and after changing one setting and diffing the dumps.
//
// PS2TK_RAM_DUMP=<dir>: Ctrl+F9 in the game window writes the 32 MB of EE RAM as <dir>\ram_<n>.bin (n from 1).
// PS2TK_RAM_DUMP_AT=<s>[,<s>...]: also dumps at those seconds after start (no key needed).
// Called from the game's thread once a frame (usb_hid.cpp's SIF call wrapper), so a dump is one consistent frame.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    const char *g_dir = std::getenv("PS2TK_RAM_DUMP");
    std::vector<double> g_at = [] {
        std::vector<double> at;
        if (const char *v = std::getenv("PS2TK_RAM_DUMP_AT"))
            for (const char *p = v; *p;)
            {
                char *end = nullptr;
                const double s = std::strtod(p, &end);
                if (end == p)
                    break;
                at.push_back(s);
                p = *end == ',' ? end + 1 : end;
            }
        return at;
    }();
    const auto g_start = std::chrono::steady_clock::now();
    int g_count = 0;
    bool g_keyWas = false;
    size_t g_nextAt = 0;

    void dump(const uint8_t *rdram, const char *why)
    {
        const std::string path = std::string(g_dir) + "\\ram_" + std::to_string(++g_count) + ".bin";
        if (FILE *f = std::fopen(path.c_str(), "wb"))
        {
            std::fwrite(rdram, 1, 32u * 1024u * 1024u, f);
            std::fclose(f);
            std::fprintf(stderr, "[ram-dump] %s (%s)\n", path.c_str(), why);
        }
        else
            std::fprintf(stderr, "[ram-dump] cannot write %s\n", path.c_str());
    }
}

void ps2tkRamDumpTick(const uint8_t *rdram)
{
    if (!g_dir || !*g_dir)
        return;
    const bool key = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F9) & 0x8000);
    if (key && !g_keyWas)
        dump(rdram, "Ctrl+F9");
    g_keyWas = key;
    if (g_nextAt < g_at.size())
    {
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
        if (s >= g_at[g_nextAt])
        {
            ++g_nextAt;
            dump(rdram, "timed");
        }
    }
}

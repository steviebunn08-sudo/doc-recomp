// Ours (doc-recomp, stop 68): the bug-report replay (docs/plans/bug-reports.md, step 2). The port keeps the last
// 5 seconds of pictures in memory all the time, so a player who sees a glitch can save what came before it: F7 while
// playing, or the Insert menu's "Save the last 5 seconds". It then keeps recording 2 more seconds and writes all of
// it into reports\DoC_<date>_<time>\capture next to the exe (numbered JPEGs and replay.txt), on a worker thread; the
// game keeps running.
//
// - Pictures: every other field (30 a second) at 448 lines and the picture's own aspect ratio (598x448 at 4:3,
//   796x448 at 16:9), from pcsx2gs.dll's pcsx2gs_doc_replay_grab (patches/pcsx2gs/0016): each call queues a GPU copy
//   and returns the one queued at the previous call, so the GS never waits for the GPU. Encoded as JPEG (quality 85)
//   on a thread of their own; about 150 of them in memory (~5-10 MB).
// - Not recorded while the Insert menu holds the game (the picture is frozen then), so its 5 seconds stay the ones
//   before the menu opened.
// - PS2TK_REPLAY=off (settings.ini replay=0, Insert > Interface "Keep a replay for bug reports") turns it off; nothing
//   is grabbed then and the memory is freed. Every 1800 fields "[replay]" logs what it costs.
// - The developer F8 (PS2TK_FIELD_KEY, every field at full size) is separate and unchanged.
// The pictures are the game's art: they stay on the player's PC or go privately to the developer, never into a
// public issue or the repo (README, "Screenshots and dumps stay local").

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "external/stb_image_write.h" // raylib's copy (static here, so it never meets raylib's own)

extern std::atomic<bool> g_ps2tkMenuOpen; // stall_watchdog.cpp: the Insert menu holds the game
void ps2tkOsdNote(const std::string &text, double seconds); // pcsx2gs_glue.cpp
namespace dodpcsx2 { uint64_t presents(); }

using Ps2tkReplayGrabFn = int(__cdecl *)(uint32_t height, uint32_t *pixels, uint32_t capacity, uint32_t *width,
                                         uint32_t *heightOut);

namespace
{
    constexpr uint32_t kHeight = 448u, kMaxWidth = 1024u; // wider than 16:9 is cut off by the capacity (not drawn)
    constexpr uint64_t kEvery = 2u;                       // every other field: 30 pictures a second
    constexpr size_t kBefore = 150u;                      // 5 s
    constexpr int kAfter = 60;                            // 2 s
    constexpr int kQuality = 85;
    constexpr auto kAfterTimeout = std::chrono::seconds(6); // no pictures come (a loading screen, the menu): write anyway

    using Clock = std::chrono::steady_clock;

    std::atomic<bool> g_enabled{[] {
        const char *v = std::getenv("PS2TK_REPLAY");
        return !(v && (std::strcmp(v, "off") == 0 || std::strcmp(v, "0") == 0));
    }()};
    std::atomic<bool> g_saveAsked{false};
    std::atomic<int> g_saveHow{0}; // 0 F7, 1 the Insert menu

    struct Raw
    {
        uint64_t field = 0;
        Clock::time_point at{};
        uint32_t width = 0, height = 0;
        std::vector<uint32_t> pixels;
    };
    struct Picture
    {
        uint64_t field = 0;
        Clock::time_point at{};
        uint32_t width = 0, height = 0;
        std::vector<uint8_t> jpeg;
    };

    std::mutex g_mutex; // everything below
    std::condition_variable g_wake;
    std::deque<Raw> g_raw;                     // GS thread -> encoder
    std::vector<std::vector<uint32_t>> g_pool; // pixel buffers to reuse
    std::deque<Picture> g_ring;                // the last kBefore pictures
    size_t g_ringBytes = 0;
    bool g_saving = false;                     // collecting the 2 s after
    std::vector<Picture> g_saved;
    int g_afterLeft = 0;
    uint64_t g_keyField = 0;
    Clock::time_point g_keyAt{}, g_afterDeadline{};
    std::string g_keyHow;
    bool g_freeAsked = false;                  // turned off: free the ring and the GS's textures
    bool g_encoderStarted = false;
    // Stop 70: the capture folders saved in this run (the bug report attaches them), and the writes still running.
    std::vector<std::filesystem::path> g_savedFolders;
    std::atomic<int> g_writing{0};
    // Costs, logged every 1800 fields.
    double g_grabMs = 0.0, g_encodeMs = 0.0;
    uint64_t g_grabs = 0, g_encoded = 0, g_dropped = 0, g_jpegBytes = 0;

    std::wstring exeDir()
    {
        wchar_t path[MAX_PATH * 4];
        const DWORD n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        std::wstring dir(path, n);
        return dir.substr(0, dir.find_last_of(L"\\/"));
    }
    std::string narrow(const std::wstring &w)
    {
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(static_cast<size_t>(n > 0 ? n : 0), '\0');
        if (n > 0)
            WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
        return s;
    }

    // Writes the saved pictures (worker thread). Takes its own copies, so a new save can start meanwhile. into = the
    // capture folder to write (stop 70: the bug report's own), else a new reports\DoC_<date>_<time>\capture.
    bool writeReplay(std::vector<Picture> pictures, uint64_t keyField, Clock::time_point keyAt, std::string how,
                     std::filesystem::path into = {})
    {
        const bool forReport = !into.empty();
        SYSTEMTIME t{};
        GetLocalTime(&t);
        wchar_t name[64];
        std::swprintf(name, std::size(name), L"DoC_%04u-%02u-%02u_%02u-%02u-%02u", t.wYear, t.wMonth, t.wDay, t.wHour,
                      t.wMinute, t.wSecond);
        std::error_code ec;
        std::filesystem::path dir = std::filesystem::path(exeDir()) / L"reports" / name;
        for (int n = 2; !forReport && std::filesystem::exists(dir, ec) && n < 100; ++n)
            dir = std::filesystem::path(exeDir()) / L"reports" / (std::wstring(name) + L"_" + std::to_wstring(n));
        const std::filesystem::path capture = forReport ? into : dir / L"capture";
        if (forReport)
            dir = capture.parent_path();
        std::filesystem::create_directories(capture, ec);
        if (ec)
        {
            std::fprintf(stderr, "[replay] could not make %s: %s\n", narrow(capture.wstring()).c_str(), ec.message().c_str());
            if (!forReport)
                ps2tkOsdNote("The replay could not be saved (see last-run.log)", 3.0);
            return false;
        }
        std::sort(pictures.begin(), pictures.end(), [](const Picture &a, const Picture &b) { return a.field < b.field; });
        std::string list;
        size_t bytes = 0;
        int before = 0;
        for (size_t i = 0; i < pictures.size(); ++i)
        {
            const Picture &p = pictures[i];
            wchar_t file[32];
            std::swprintf(file, std::size(file), L"%04zu.jpg", i + 1);
            if (FILE *f = _wfopen((capture / file).c_str(), L"wb"))
            {
                std::fwrite(p.jpeg.data(), 1, p.jpeg.size(), f);
                std::fclose(f);
            }
            bytes += p.jpeg.size();
            before += p.field <= keyField ? 1 : 0;
            char line[96];
            std::snprintf(line, sizeof(line), "%04zu.jpg  %8llu  %+7.2f  %ux%u%s\n", i + 1,
                          static_cast<unsigned long long>(p.field),
                          std::chrono::duration<double>(p.at - keyAt).count(), p.width, p.height,
                          (i + 1 < pictures.size() && pictures[i + 1].field > keyField && p.field <= keyField) ? "  <- the key" : "");
            list += line;
        }
        if (FILE *f = _wfopen((capture / L"replay.txt").c_str(), L"wb"))
        {
            std::fprintf(f, "DoC Recomp bug-report replay\r\n"
                            "Saved with %s at %04u-%02u-%02u %02u:%02u:%02u, field %llu.\r\n"
                            "%zu pictures (%d before the key), every %llu fields (%.0f a second), JPEG quality %d.\r\n"
                            "These pictures are the game's art: send them privately, never in a public issue.\r\n\r\n"
                            "picture   field     seconds from the key\r\n",
                         how.c_str(), t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
                         static_cast<unsigned long long>(keyField), pictures.size(), before,
                         static_cast<unsigned long long>(kEvery), 60.0 / kEvery, kQuality);
            for (size_t i = 0; i < list.size(); ++i)
            {
                if (list[i] == '\n')
                    std::fputc('\r', f);
                std::fputc(list[i], f);
            }
            std::fclose(f);
        }
        const std::string shown = "reports\\" + narrow(dir.filename().wstring()) + "\\capture";
        std::fprintf(stderr, "[replay] saved %zu pictures (%d before the key, %.1f MB) into %s\n", pictures.size(), before,
                     bytes / 1048576.0, narrow(capture.wstring()).c_str());
        if (forReport)
            return true;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_savedFolders.push_back(capture);
        }
        ps2tkOsdNote("Replay saved: " + shown + " (Insert > Report attaches it)", 4.0);
        return true;
    }

    void finishSave(std::unique_lock<std::mutex> &lock)
    {
        g_saving = false;
        std::vector<Picture> pictures;
        pictures.swap(g_saved);
        const uint64_t keyField = g_keyField;
        const Clock::time_point keyAt = g_keyAt;
        const std::string how = g_keyHow;
        ++g_writing;
        lock.unlock();
        std::thread([](std::vector<Picture> p, uint64_t f, Clock::time_point at, std::string h) {
            writeReplay(std::move(p), f, at, std::move(h));
            --g_writing;
        }, std::move(pictures), keyField, keyAt, how).detach();
        lock.lock();
    }

    void encoderLoop()
    {
        std::unique_lock<std::mutex> lock(g_mutex);
        std::vector<uint8_t> jpeg;
        for (;;)
        {
            g_wake.wait_for(lock, std::chrono::milliseconds(250), [] { return !g_raw.empty() || g_freeAsked; });
            if (g_freeAsked)
            {
                g_freeAsked = false;
                g_ring.clear();
                g_ring.shrink_to_fit();
                g_ringBytes = 0;
                g_pool.clear();
                g_pool.shrink_to_fit();
            }
            if (g_saving && Clock::now() >= g_afterDeadline)
                finishSave(lock);
            if (g_raw.empty())
                continue;
            Raw raw = std::move(g_raw.front());
            g_raw.pop_front();
            lock.unlock();
            const auto start = Clock::now();
            jpeg.clear();
            stbi_write_jpg_to_func(
                [](void *context, void *data, int size) {
                    auto *out = static_cast<std::vector<uint8_t> *>(context);
                    out->insert(out->end(), static_cast<uint8_t *>(data), static_cast<uint8_t *>(data) + size);
                },
                &jpeg, static_cast<int>(raw.width), static_cast<int>(raw.height), 4, raw.pixels.data(), kQuality);
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            lock.lock();
            g_encodeMs += ms;
            ++g_encoded;
            g_jpegBytes += jpeg.size();
            g_pool.push_back(std::move(raw.pixels));
            if (!g_enabled.load() && !g_saving)
                continue;
            Picture p{raw.field, raw.at, raw.width, raw.height, jpeg};
            if (g_saving && raw.field > g_keyField)
            {
                g_saved.push_back(p);
                if (--g_afterLeft <= 0)
                    finishSave(lock);
            }
            g_ringBytes += p.jpeg.size();
            g_ring.push_back(std::move(p));
            while (g_ring.size() > kBefore)
            {
                g_ringBytes -= g_ring.front().jpeg.size();
                g_ring.pop_front();
            }
        }
    }

    void startSave()
    {
        const int how = g_saveHow.load();
        std::lock_guard<std::mutex> lock(g_mutex);
        if (!g_enabled.load())
        {
            ps2tkOsdNote("The replay is off: Insert > Interface > Keep a replay for bug reports", 3.0);
            return;
        }
        if (g_saving)
            return; // already saving: this key is within the 2 s after the last one
        g_saving = true;
        g_keyField = dodpcsx2::presents();
        g_keyAt = Clock::now();
        g_keyHow = how == 1 ? "the Insert menu" : "F7";
        g_afterLeft = kAfter;
        g_afterDeadline = g_keyAt + kAfterTimeout;
        g_saved.assign(g_ring.begin(), g_ring.end());
        std::fprintf(stderr, "[replay] %s at field %llu: %zu pictures before, recording 2 s more\n", g_keyHow.c_str(),
                     static_cast<unsigned long long>(g_keyField), g_saved.size());
        ps2tkOsdNote("Saving the replay (the last 5 seconds and the next 2)...", 3.0);
    }
}

// Any thread: F7 (pcsx2gs_glue.cpp) or the Insert menu's "Save the last 5 seconds" (how 1). Started by the GS thread
// at its next field, so the pictures already grabbed are in.
void ps2tkReplaySave(int how)
{
    g_saveHow.store(how);
    g_saveAsked.store(true);
}

bool ps2tkReplayOn() { return g_enabled.load(); }

// Stop 70 (the bug report, bug_report.cpp). The capture folders saved in this run, oldest first.
std::vector<std::filesystem::path> ps2tkReplayFolders()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_savedFolders;
}
// A save is collecting its 2 s after, or being written.
bool ps2tkReplayBusy()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_saving || g_saveAsked.load() || g_writing.load() > 0;
}
// Writes the pictures in memory now (the last 5 s before the Insert menu opened, none after) into capture. False when
// there are none (the replay is off, or the game has only just started).
bool ps2tkReplayWriteNow(const std::filesystem::path &capture)
{
    std::vector<Picture> pictures;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        pictures.assign(g_ring.begin(), g_ring.end());
    }
    if (pictures.empty())
        return false;
    uint64_t last = 0;
    Clock::time_point lastAt{};
    for (const Picture &p : pictures)
        if (p.field >= last)
            last = p.field, lastAt = p.at;
    return writeReplay(std::move(pictures), last, lastAt, "the bug report (the 5 seconds before the Insert menu opened)",
                       capture);
}

void ps2tkReplaySet(bool on)
{
    if (g_enabled.exchange(on) == on)
        return;
    std::fprintf(stderr, "[replay] %s\n", on ? "on" : "off");
    if (!on)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_freeAsked = true;
        g_wake.notify_one();
    }
}

// GS thread, after each field is presented (dod_pcsx2_gs.cpp).
void ps2tkReplayField(uint64_t field, Ps2tkReplayGrabFn grab)
{
    static uint64_t pendingField = 0;     // the picture queued in the GS at the last grab
    static Clock::time_point pendingAt{};
    static bool texturesHeld = false;
    // PS2TK_REPLAY_TEST_SAVE=<field> (tests): saves the replay at that field, as F7 would.
    static const uint64_t testSaveAt = [] {
        const char *v = std::getenv("PS2TK_REPLAY_TEST_SAVE");
        return v ? std::strtoull(v, nullptr, 10) : 0ull;
    }();
    if (g_saveAsked.exchange(false) || (testSaveAt != 0u && field == testSaveAt))
        startSave();
    if (!grab)
        return;
    const bool on = g_enabled.load(std::memory_order_relaxed);
    if (!on)
    {
        if (texturesHeld)
        {
            grab(0u, nullptr, 0u, nullptr, nullptr); // frees the GS's two read-back textures
            texturesHeld = false;
            pendingField = 0;
        }
        return;
    }
    if (field % kEvery != 0u || g_ps2tkMenuOpen.load(std::memory_order_relaxed))
        return;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (!g_encoderStarted)
        {
            g_encoderStarted = true;
            std::thread(encoderLoop).detach();
            std::fprintf(stderr, "[replay] on: the last 5 s kept for bug reports (F7 or Insert saves them; PS2TK_REPLAY=off)\n");
        }
    }
    std::vector<uint32_t> pixels;
    bool full = false;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        full = g_raw.size() >= 4u; // the encoder is behind: skip this one (counted)
        if (!full && !g_pool.empty())
        {
            pixels = std::move(g_pool.back());
            g_pool.pop_back();
        }
    }
    if (full)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        ++g_dropped;
        return;
    }
    pixels.resize(static_cast<size_t>(kMaxWidth) * kHeight);
    uint32_t width = 0, height = 0;
    const auto start = Clock::now();
    const int got = grab(kHeight, pixels.data(), static_cast<uint32_t>(pixels.size()), &width, &height);
    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    texturesHeld = true;
    const uint64_t gotField = pendingField;
    const Clock::time_point gotAt = pendingAt;
    pendingField = field;
    pendingAt = start;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_grabMs += ms;
    ++g_grabs;
    if (got && width && height && gotField)
    {
        g_raw.push_back(Raw{gotField, gotAt, width, height, std::move(pixels)});
        g_wake.notify_one();
    }
    else
        g_pool.push_back(std::move(pixels));
    if (field % 1800u == 0u && g_grabs && g_encoded)
    {
        std::fprintf(stderr, "[replay] %llu grabs %.3f ms, %llu JPEGs %.2f ms %.0f KB, %zu kept %.1f MB, %llu skipped\n",
                     static_cast<unsigned long long>(g_grabs), g_grabMs / g_grabs, static_cast<unsigned long long>(g_encoded),
                     g_encodeMs / g_encoded, g_jpegBytes / 1024.0 / g_encoded, g_ring.size(), g_ringBytes / 1048576.0,
                     static_cast<unsigned long long>(g_dropped));
        g_grabMs = g_encodeMs = 0.0;
        g_grabs = g_encoded = g_dropped = g_jpegBytes = 0;
    }
}

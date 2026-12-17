// Ours (doc-recomp, stop 70): the bug report (docs/plans/bug-reports.md, step 3), from the Insert menu's Report tab
// (ingame_menu.cpp). The player types what went wrong; "Save the report" writes, on a worker thread (the menu stays
// open and the game frozen meanwhile):
//
//   reports\DoC_<date>_<time>\                     next to the exe
//     description.txt                              the player's words (the prompts, when the box was left empty)
//     report.txt                                   the port's build, Windows, CPU, memory, graphics card and driver,
//                                                  the screen, how long this run has played, the port's switches
//     settings.ini, last-run.log, last-run.prev.log as they are (the log of this run even when stderr goes elsewhere)
//     capture\                                     only when this run saved no replay: the 5 s before the menu opened
//     DoC_<date>_<time>_report.zip                 the text files above: fit for a public GitHub issue
//     DoC_<date>_<time>_pictures_private.zip       the replays this run saved (F7, Insert > Save the last 5 seconds),
//                                                  the F10 / Insert screenshots, and capture\: the game's art, so it
//                                                  is sent privately (README, "Screenshots and dumps stay local")
//
// The texts have the Windows user folder replaced with %USERPROFILE%, so a public issue does not carry the player's
// user name. The zips are stored (not compressed: the pictures are JPEG / PNG already), written here without a library.
// Agreed with Armored Wheels (2026-11-26): a Report tab; every replay and screenshot of this run attached, each can be
// left out; two zips; a note and an "Open the reports folder" button after saving (the game stays in front).
// Stop 72 (agreed 2026-11-30): "Report on GitHub" opens doc-recomp's new-issue page pre-filled (the description and
// report.txt) and the folder with the report zip selected, to drag in; "Copy the pictures zip" puts that zip on the
// clipboard, to send privately. Nothing is uploaded by the game.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../doc_version.h"
#include "../translations.h"
#include <windows.h>
#include <dxgi.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <cctype>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../translations.h"

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "shell32.lib")

std::vector<std::filesystem::path> ps2tkReplayFolders(); // bug_replay.cpp
bool ps2tkReplayBusy();
bool ps2tkReplayOn();
bool ps2tkReplayWriteNow(const std::filesystem::path &capture);
std::vector<std::string> ps2tkScreenshotsTaken();        // pcsx2gs_glue.cpp
namespace dodpcsx2 { uint64_t presents(); }

namespace
{
    namespace fs = std::filesystem;

    struct Attachment
    {
        fs::path path;     // a replay's capture folder, or a screenshot
        bool replay = false;
        bool on = true;
        std::string label; // as the menu lists it
    };

    std::mutex g_mutex; // everything below
    std::vector<Attachment> g_attachments;
    int g_state = 0; // 0 nothing yet, 1 saving, 2 saved, 3 failed
    std::string g_message;
    fs::path g_lastFolder;
    // Stop 72: what "Report on GitHub" and "Copy the pictures zip" use, from the last report saved.
    std::string g_issueDescription, g_issueReport; // LF line ends; the description scrubbed like the texts
    fs::path g_reportZip, g_picturesZip;            // the pictures zip empty when nothing was attached
    bool g_issueOpened = false, g_picturesCopied = false;

    // Stop 72: the new-issue page the reports go to (agreed 2026-11-30: doc-recomp's own issues, no other repo).
    const char *const kIssueRepo = "https://github.com/steviebunn08-sudo/doc-recomp";
    // GitHub refuses a new-issue link much over 8 KB: the body is cut to fit under this.
    constexpr size_t kIssueUrlMax = 7500;

    std::wstring wide(const std::string &s)
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring w(static_cast<size_t>(n > 0 ? n : 0), L'\0');
        if (n > 0)
            MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), n);
        return w;
    }
    std::string narrow(const std::wstring &w)
    {
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(static_cast<size_t>(n > 0 ? n : 0), '\0');
        if (n > 0)
            WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
        return s;
    }
    fs::path exeDir()
    {
        wchar_t path[MAX_PATH * 4];
        const DWORD n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        return fs::path(std::wstring(path, n)).parent_path();
    }

    // reports\DoC_2026-11-26_21-03-11\capture -> "21:03:11"; a screenshot DoC_2026-11-26_21-03-11.png the same.
    std::string timeOf(const std::wstring &name)
    {
        const size_t at = name.find(L'_', 4); // after "DoC_<date>"
        if (at == std::wstring::npos || name.size() < at + 9)
            return narrow(name);
        std::string t = narrow(name.substr(at + 1, 8));
        std::replace(t.begin(), t.end(), '-', ':');
        return t;
    }
    size_t filesIn(const fs::path &dir, const wchar_t *ext)
    {
        std::error_code ec;
        size_t n = 0;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec) && _wcsicmp(it->path().extension().c_str(), ext) == 0)
                ++n;
        return n;
    }

    // The list from this run's saves; ticks already set stay.
    void refreshLocked()
    {
        std::vector<Attachment> now;
        for (const fs::path &capture : ps2tkReplayFolders())
        {
            Attachment a;
            a.path = capture;
            a.replay = true;
            a.label = "Replay " + timeOf(capture.parent_path().filename().wstring()) + " (" +
                      std::to_string(filesIn(capture, L".jpg")) + " pictures)";
            now.push_back(a);
        }
        for (const std::string &shot : ps2tkScreenshotsTaken())
        {
            Attachment a;
            a.path = fs::path(wide(shot));
            a.label = "Screenshot " + timeOf(a.path.stem().wstring());
            now.push_back(a);
        }
        for (Attachment &a : now)
            for (const Attachment &old : g_attachments)
                if (old.path == a.path)
                    a.on = old.on;
        g_attachments.swap(now);
    }

    // --- report.txt -------------------------------------------------------------------------------------------

    std::string regString(HKEY root, const wchar_t *key, const wchar_t *value)
    {
        wchar_t buf[512] = {};
        DWORD size = sizeof(buf);
        if (RegGetValueW(root, key, value, RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS)
            return {};
        std::string s = narrow(buf);
        while (!s.empty() && s.back() == ' ')
            s.pop_back();
        return s;
    }
    DWORD regDword(HKEY root, const wchar_t *key, const wchar_t *value)
    {
        DWORD v = 0, size = sizeof(v);
        return RegGetValueW(root, key, value, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS ? v : 0u;
    }

    std::string windowsLine()
    {
        using RtlGetVersionFn = LONG(WINAPI *)(OSVERSIONINFOW *);
        OSVERSIONINFOW v{};
        v.dwOSVersionInfoSize = sizeof(v);
        if (const auto get = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")))
            get(&v);
        const wchar_t *key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
        std::string product = regString(HKEY_LOCAL_MACHINE, key, L"ProductName");
        if (v.dwBuildNumber >= 22000u && product.rfind("Windows 10", 0) == 0)
            product.replace(8, 2, "11"); // Windows 11 still says "Windows 10" in ProductName
        char line[256];
        std::snprintf(line, sizeof(line), "%s %s (%lu.%lu.%lu.%lu)", product.c_str(),
                      regString(HKEY_LOCAL_MACHINE, key, L"DisplayVersion").c_str(), v.dwMajorVersion, v.dwMinorVersion,
                      v.dwBuildNumber, regDword(HKEY_LOCAL_MACHINE, key, L"UBR"));
        return line;
    }

    std::string gpuLines()
    {
        std::string out;
        IDXGIFactory1 *factory = nullptr;
        if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void **>(&factory))) || !factory)
            return "  (could not be read)\r\n";
        IDXGIAdapter1 *adapter = nullptr;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i)
        {
            DXGI_ADAPTER_DESC1 d{};
            adapter->GetDesc1(&d);
            if (!(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            {
                LARGE_INTEGER umd{};
                char driver[64] = "unknown";
                if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd)))
                    std::snprintf(driver, sizeof(driver), "%u.%u.%u.%u", HIWORD(umd.HighPart), LOWORD(umd.HighPart),
                                  HIWORD(umd.LowPart), LOWORD(umd.LowPart));
                char line[400];
                std::snprintf(line, sizeof(line), "  %s, %.1f GB, driver %s (vendor %04X, device %04X)%s\r\n",
                              narrow(d.Description).c_str(), d.DedicatedVideoMemory / 1073741824.0, driver, d.VendorId,
                              d.DeviceId, i == 0 ? "  <- the default one" : "");
                out += line;
            }
            adapter->Release();
        }
        factory->Release();
        return out.empty() ? "  (none found)\r\n" : out;
    }

    std::string screensLines()
    {
        std::string out;
        DISPLAY_DEVICEW dev{};
        dev.cb = sizeof(dev);
        for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dev, 0); ++i, dev.cb = sizeof(dev))
        {
            if (!(dev.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP))
                continue;
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            if (!EnumDisplaySettingsW(dev.DeviceName, ENUM_CURRENT_SETTINGS, &mode))
                continue;
            char line[200];
            std::snprintf(line, sizeof(line), "  %lux%lu at %lu Hz%s\r\n", mode.dmPelsWidth, mode.dmPelsHeight,
                          mode.dmDisplayFrequency, (dev.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) ? " (main screen)" : "");
            out += line;
        }
        return out.empty() ? "  (could not be read)\r\n" : out;
    }

    std::string stamp(const SYSTEMTIME &t, const char *format)
    {
        char s[64];
        std::snprintf(s, sizeof(s), format, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        return s;
    }

    // The user folder (C:\Users\<name>) as %USERPROFILE%, both slash ways, any case.
    std::string scrub(std::string text)
    {
        wchar_t profile[MAX_PATH] = {};
        if (!GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH) || wcslen(profile) < 4)
            return text;
        for (int slash = 0; slash < 2; ++slash)
        {
            std::string from = narrow(profile);
            if (slash)
                std::replace(from.begin(), from.end(), '\\', '/');
            const auto lower = [](std::string s) {
                for (char &c : s)
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                return s;
            };
            const std::string lowFrom = lower(from);
            std::string low = lower(text), out;
            size_t at = 0;
            for (size_t hit; (hit = low.find(lowFrom, at)) != std::string::npos; at = hit + from.size())
                out += text.substr(at, hit - at) + "%USERPROFILE%";
            out += text.substr(at);
            text.swap(out);
        }
        return text;
    }

    std::string reportText(const SYSTEMTIME &t, const std::vector<Attachment> &atts, bool ringSaved,
                           const std::string &picturesZip)
    {
        std::string r = "DoC Recomp bug report\r\n=====================\r\n\r\n";
        {
            wchar_t exe[MAX_PATH * 4];
            const DWORD n = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
            const std::string version = docVersion(fs::path(std::wstring(exe, n)).parent_path());
            r += "Version:    " + (version.empty() ? std::string("developer build") : version) + "\r\n";
        }
        r += "Saved:      " + stamp(t, "%04u-%02u-%02u %02u:%02u:%02u") + "\r\n";
        {
            wchar_t exe[MAX_PATH * 4];
            const DWORD n = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
            WIN32_FILE_ATTRIBUTE_DATA data{};
            SYSTEMTIME built{};
            FILETIME local{};
            if (GetFileAttributesExW(std::wstring(exe, n).c_str(), GetFileExInfoStandard, &data) &&
                FileTimeToLocalFileTime(&data.ftLastWriteTime, &local) && FileTimeToSystemTime(&local, &built))
                r += "Build:      doc_recomp.exe of " + stamp(built, "%04u-%02u-%02u %02u:%02u:%02u") + "\r\n";
        }
        r += "Windows:    " + windowsLine() + "\r\n";
        {
            SYSTEM_INFO si{};
            GetNativeSystemInfo(&si);
            r += "CPU:        " +
                 regString(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString") +
                 ", " + std::to_string(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)) + " threads\r\n";
            MEMORYSTATUSEX m{};
            m.dwLength = sizeof(m);
            GlobalMemoryStatusEx(&m);
            char line[96];
            std::snprintf(line, sizeof(line), "Memory:     %.1f GB (%.1f GB free)\r\n", m.ullTotalPhys / 1073741824.0,
                          m.ullAvailPhys / 1073741824.0);
            r += line;
        }
        r += "Graphics:\r\n" + gpuLines();
        r += "Screens:\r\n" + screensLines();
        {
            FILETIME created{}, exited{}, kernel{}, user{}, now{};
            GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
            GetSystemTimeAsFileTime(&now);
            const auto ticks = [](const FILETIME &f) { return (static_cast<uint64_t>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
            const uint64_t seconds = (ticks(now) - ticks(created)) / 10000000ull;
            char line[160];
            std::snprintf(line, sizeof(line), "This run:   %llu:%02llu:%02llu since the game started, %llu fields shown\r\n",
                          seconds / 3600ull, seconds / 60ull % 60ull, seconds % 60ull,
                          static_cast<unsigned long long>(dodpcsx2::presents()));
            r += line;
        }
        r += "Where:      not known to the port yet (the game's chapter and area are not read): see description.txt\r\n\r\n";
        r += "Pictures (in " + picturesZip + ", the game's art: not for a public issue, keep it until the developer asks for it):\r\n";
        size_t listed = 0;
        for (const Attachment &a : atts)
            if (a.on)
            {
                r += "  " + a.label + "  " + narrow(a.replay ? a.path.parent_path().filename().wstring() : a.path.filename().wstring()) + "\r\n";
                ++listed;
            }
        if (ringSaved)
        {
            r += "  The 5 seconds before the Insert menu opened (capture)\r\n";
            ++listed;
        }
        const size_t left = std::count_if(atts.begin(), atts.end(), [](const Attachment &a) { return !a.on; });
        if (!listed)
            r += "  none\r\n";
        if (left)
            r += "  (" + std::to_string(left) + " left out by the player)\r\n";
        r += "\r\nThe port's switches set (PS2TK_*, DOD_*):\r\n";
        if (LPWCH env = GetEnvironmentStringsW())
        {
            size_t count = 0;
            for (const wchar_t *e = env; *e; e += wcslen(e) + 1)
                if (wcsncmp(e, L"PS2TK_", 6) == 0 || wcsncmp(e, L"DOD_", 4) == 0)
                {
                    r += "  " + narrow(e) + "\r\n";
                    ++count;
                }
            FreeEnvironmentStringsW(env);
            if (!count)
                r += "  none\r\n";
        }
        return scrub(r);
    }

    // --- files --------------------------------------------------------------------------------------------------

    bool readFile(const fs::path &path, std::string &out, size_t keepLast = 0)
    {
        // Shared with every writer: the log is still open for this run.
        const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE)
            return false;
        LARGE_INTEGER size{};
        GetFileSizeEx(f, &size);
        uint64_t from = 0;
        if (keepLast && static_cast<uint64_t>(size.QuadPart) > keepLast)
        {
            from = static_cast<uint64_t>(size.QuadPart) - keepLast;
            LARGE_INTEGER at{};
            at.QuadPart = static_cast<LONGLONG>(from);
            SetFilePointerEx(f, at, nullptr, FILE_BEGIN);
        }
        out.resize(static_cast<size_t>(size.QuadPart - static_cast<LONGLONG>(from)));
        DWORD got = 0;
        size_t done = 0;
        while (done < out.size() && ReadFile(f, out.data() + done, static_cast<DWORD>(std::min<size_t>(out.size() - done, 1u << 24)), &got, nullptr) && got)
            done += got;
        out.resize(done);
        CloseHandle(f);
        if (from)
            out = "[report] the log's first " + std::to_string(from / 1048576u) + " MB left out\r\n" + out;
        return true;
    }
    bool writeFile(const fs::path &path, const std::string &data)
    {
        FILE *f = _wfopen(path.c_str(), L"wb");
        if (!f)
            return false;
        const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
        return std::fclose(f) == 0 && ok;
    }
    std::string crlf(const std::string &text)
    {
        std::string out;
        out.reserve(text.size() + text.size() / 16);
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r'))
                out += '\r';
            out += text[i];
        }
        return out;
    }

    // A zip of stored entries (PKZIP 2.0, UTF-8 names): enough for a few hundred files under 4 GB.
    class Zip
    {
    public:
        explicit Zip(const fs::path &path) : m_file(_wfopen(path.c_str(), L"wb")) {}
        ~Zip() { if (m_file) std::fclose(m_file); }
        bool ok() const { return m_file != nullptr && !m_failed; }
        void add(const std::string &name, const std::string &data)
        {
            if (!m_file || data.size() >= 0xFFFFFFFFull || m_offset >= 0xFFFFFFFFull)
            {
                m_failed = true;
                return;
            }
            Entry e{name, crc(data), static_cast<uint32_t>(data.size()), static_cast<uint32_t>(m_offset)};
            std::string h;
            u32(h, 0x04034B50u); u16(h, 20); u16(h, 1u << 11); u16(h, 0); u16(h, m_time); u16(h, m_date);
            u32(h, e.crc); u32(h, e.size); u32(h, e.size); u16(h, static_cast<uint16_t>(name.size())); u16(h, 0);
            h += name;
            put(h);
            put(data);
            m_entries.push_back(e);
        }
        bool finish()
        {
            if (!m_file)
                return false;
            const uint64_t start = m_offset;
            for (const Entry &e : m_entries)
            {
                std::string c;
                u32(c, 0x02014B50u); u16(c, 20); u16(c, 20); u16(c, 1u << 11); u16(c, 0); u16(c, m_time); u16(c, m_date);
                u32(c, e.crc); u32(c, e.size); u32(c, e.size); u16(c, static_cast<uint16_t>(e.name.size()));
                u16(c, 0); u16(c, 0); u16(c, 0); u16(c, 0); u32(c, 0); u32(c, e.offset);
                c += e.name;
                put(c);
            }
            std::string end;
            u32(end, 0x06054B50u); u16(end, 0); u16(end, 0); u16(end, static_cast<uint16_t>(m_entries.size()));
            u16(end, static_cast<uint16_t>(m_entries.size())); u32(end, static_cast<uint32_t>(m_offset - start));
            u32(end, static_cast<uint32_t>(start)); u16(end, 0);
            put(end);
            const bool good = ok() && std::fclose(m_file) == 0;
            m_file = nullptr;
            return good;
        }
        void setTime(const SYSTEMTIME &t)
        {
            m_time = static_cast<uint16_t>((t.wHour << 11) | (t.wMinute << 5) | (t.wSecond / 2));
            m_date = static_cast<uint16_t>(((t.wYear - 1980) << 9) | (t.wMonth << 5) | t.wDay);
        }
        size_t count() const { return m_entries.size(); }

    private:
        struct Entry
        {
            std::string name;
            uint32_t crc, size, offset;
        };
        static void u16(std::string &s, uint32_t v) { s += static_cast<char>(v & 0xFF); s += static_cast<char>((v >> 8) & 0xFF); }
        static void u32(std::string &s, uint32_t v) { u16(s, v & 0xFFFF); u16(s, v >> 16); }
        static uint32_t crc(const std::string &data)
        {
            static const auto table = [] {
                std::vector<uint32_t> t(256);
                for (uint32_t i = 0; i < 256; ++i)
                {
                    uint32_t c = i;
                    for (int k = 0; k < 8; ++k)
                        c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                    t[i] = c;
                }
                return t;
            }();
            uint32_t c = 0xFFFFFFFFu;
            for (const char ch : data)
                c = table[(c ^ static_cast<uint8_t>(ch)) & 0xFFu] ^ (c >> 8);
            return c ^ 0xFFFFFFFFu;
        }
        void put(const std::string &bytes)
        {
            if (std::fwrite(bytes.data(), 1, bytes.size(), m_file) != bytes.size())
                m_failed = true;
            m_offset += bytes.size();
        }
        FILE *m_file = nullptr;
        bool m_failed = false;
        uint64_t m_offset = 0;
        uint16_t m_time = 0, m_date = 0x21;
        std::vector<Entry> m_entries;
    };

    const char *const kPrompts =
        "What happened? (what you saw or heard)\r\n\r\n\r\n"
        "What were you doing just before? (where in the game, what you pressed)\r\n\r\n\r\n"
        "What did you expect instead?\r\n\r\n\r\n"
        "Does it happen again? (every time / sometimes / once, and how to make it happen if you know)\r\n\r\n\r\n"
        "Anything else? (does it also happen in PCSX2 or on a real PS2, if you know)\r\n";

    void writeReport(std::string description)
    {
        const auto fail = [](const std::string &why) {
            std::fprintf(stderr, "[report] failed: %s\n", why.c_str());
            std::lock_guard<std::mutex> lock(g_mutex);
            g_state = 3;
            g_message = ps2tkTr("The report could not be saved: ") + why;
        };
        // A replay saved just before the menu opened may still be collecting its 2 s after (it writes anyway after
        // 6 s without pictures) or being written.
        for (int i = 0; i < 150 && ps2tkReplayBusy(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::vector<Attachment> atts;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            refreshLocked();
            atts = g_attachments;
        }
        SYSTEMTIME t{};
        GetLocalTime(&t);
        const std::string name = stamp(t, "DoC_%04u-%02u-%02u_%02u-%02u-%02u");
        std::error_code ec;
        fs::path dir = exeDir() / L"reports" / wide(name);
        std::string folderName = name;
        for (int n = 2; fs::exists(dir, ec) && n < 100; ++n)
        {
            folderName = name + "_" + std::to_string(n);
            dir = exeDir() / L"reports" / wide(folderName);
        }
        fs::create_directories(dir, ec);
        if (ec)
            return fail("could not make the folder (" + ec.message() + ")");
        // No replay in this run (and the replay on): the 5 s before the menu opened, into the report's own capture.
        const bool anyReplay = std::any_of(atts.begin(), atts.end(), [](const Attachment &a) { return a.replay; });
        const bool ringSaved = !anyReplay && ps2tkReplayOn() && ps2tkReplayWriteNow(dir / L"capture");
        const std::string reportZip = folderName + "_report.zip", picturesZip = folderName + "_pictures_private.zip";

        // The text files.
        std::fflush(stderr);
        std::vector<std::pair<std::string, std::string>> texts;
        std::string issueDescription, issueReport; // for "Report on GitHub" (stop 72)
        {
            std::string d = description;
            while (!d.empty() && (d.back() == ' ' || d.back() == '\n' || d.back() == '\r' || d.back() == '\t'))
                d.pop_back();
            const size_t text = d.find_first_not_of(" \r\n\t");
            const size_t lineStart = text == std::string::npos ? std::string::npos : d.find_last_of('\n', text);
            if (lineStart != std::string::npos)
                d.erase(0, lineStart + 1); // blank lines before the first words
            texts.emplace_back("description.txt", d.empty() ? std::string("(Left empty in the game: type it here before sending.)\r\n\r\n") + kPrompts
                                                             : crlf(d) + "\r\n");
            std::erase(d, '\r');
            issueDescription = scrub(d);
        }
        texts.emplace_back("report.txt", reportText(t, atts, ringSaved, picturesZip));
        issueReport = texts.back().second;
        std::erase(issueReport, '\r');
        {
            std::string ini;
            if (readFile(exeDir() / L"settings.ini", ini))
                texts.emplace_back("settings.ini", scrub(ini));
        }
        {
            // This run's log: stderr's file, whichever it is (last-run.log, or one a script redirected it to).
            const HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
            wchar_t logPath[MAX_PATH * 4] = {};
            bool atExe = false;
            if (err && err != INVALID_HANDLE_VALUE && GetFileType(err) == FILE_TYPE_DISK &&
                GetFinalPathNameByHandleW(err, logPath, static_cast<DWORD>(std::size(logPath)), FILE_NAME_NORMALIZED))
            {
                std::string log;
                if (readFile(logPath, log, 16u << 20))
                    texts.emplace_back("last-run.log", scrub(log));
                std::error_code e2;
                atExe = fs::equivalent(fs::path(logPath), exeDir() / L"last-run.log", e2);
            }
            std::string prev;
            if (atExe && readFile(exeDir() / L"last-run.prev.log", prev, 16u << 20))
                texts.emplace_back("last-run.prev.log", scrub(prev));
        }
        Zip zip(dir / wide(reportZip));
        zip.setTime(t);
        for (const auto &[file, data] : texts)
        {
            if (!writeFile(dir / wide(file), data))
                return fail("could not write " + file);
            zip.add(file, data);
        }
        if (!zip.finish())
            return fail("could not write " + reportZip);

        // The pictures.
        Zip pictures(dir / wide(picturesZip));
        pictures.setTime(t);
        size_t replays = 0, shots = 0;
        const auto addFolder = [&](const fs::path &folder, const std::string &as) {
            std::vector<fs::path> files;
            std::error_code e2;
            for (fs::directory_iterator it(folder, e2), end; !e2 && it != end; it.increment(e2))
                if (it->is_regular_file(e2))
                    files.push_back(it->path());
            std::sort(files.begin(), files.end());
            for (const fs::path &f : files)
            {
                std::string data;
                if (readFile(f, data))
                    pictures.add(as + "/" + narrow(f.filename().wstring()), data);
            }
            ++replays;
        };
        if (ringSaved)
            addFolder(dir / L"capture", "capture/before-the-menu");
        for (const Attachment &a : atts)
        {
            if (!a.on)
                continue;
            if (a.replay)
                addFolder(a.path, "capture/" + narrow(a.path.parent_path().filename().wstring()));
            else
            {
                std::string data;
                if (readFile(a.path, data))
                {
                    pictures.add("screenshots/" + narrow(a.path.filename().wstring()), data);
                    ++shots;
                }
            }
        }
        const bool anyPictures = pictures.count() > 0;
        if (!pictures.finish())
            return fail("could not write " + picturesZip);
        if (!anyPictures)
            fs::remove(dir / wide(picturesZip), ec);
        std::fprintf(stderr, "[report] saved %s: %zu text files, %zu replays and %zu screenshots attached\n",
                     narrow(dir.wstring()).c_str(), texts.size(), replays, shots);
        std::lock_guard<std::mutex> lock(g_mutex);
        g_state = 2;
        g_lastFolder = dir;
        g_issueDescription = issueDescription;
        g_issueReport = issueReport;
        g_reportZip = dir / wide(reportZip);
        g_picturesZip = anyPictures ? dir / wide(picturesZip) : fs::path();
        g_issueOpened = g_picturesCopied = false;
        g_message = ps2tkTr("Saved in reports\\") + folderName + ":\n" + reportZip +
                    ps2tkTr(" (your words, report.txt, settings and logs: fine for a public GitHub issue)");
        if (anyPictures)
            g_message += "\n" + picturesZip + " (" + std::to_string(replays) + " replay" + (replays == 1 ? "" : "s") + ", " +
                         std::to_string(shots) + " screenshot" + (shots == 1 ? "" : "s") +
                         ps2tkTr("): the game's art, so not for GitHub; keep it in case the developer asks for it");
        else
            g_message += std::string("\n") + ps2tkTr("No pictures were attached.");
    }
}

// --- the Insert menu's Report tab (ingame_menu.cpp) -------------------------------------------------------------

// Game thread, when the menu opens: the replays and screenshots of this run (ticks already set stay).
void ps2tkReportRefresh()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    refreshLocked();
}
// GS thread (drawing): the list, label and tick.
std::vector<std::pair<std::string, bool>> ps2tkReportAttachments()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    std::vector<std::pair<std::string, bool>> out;
    for (const Attachment &a : g_attachments)
    {
        // Stop 84: report.txt keeps the English label; the menu shows it translated.
        std::string label = a.label;
        for (const char *part : {"Replay ", "Screenshot ", " pictures)"})
            if (const size_t at = label.find(part); at != std::string::npos)
                label.replace(at, std::strlen(part), ps2tkTr(part));
        out.emplace_back(label, a.on);
    }
    return out;
}
void ps2tkReportAttachSet(int i, bool on)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (i >= 0 && i < static_cast<int>(g_attachments.size()))
        g_attachments[static_cast<size_t>(i)].on = on;
}
// True when this run has a replay saved or being saved (else the report saves the 5 s before the menu opened).
bool ps2tkReportHasReplay()
{
    if (ps2tkReplayBusy())
        return true;
    std::lock_guard<std::mutex> lock(g_mutex);
    return std::any_of(g_attachments.begin(), g_attachments.end(), [](const Attachment &a) { return a.replay; });
}
// Starts writing the report (worker thread). False while one is being written.
bool ps2tkReportStart(const std::string &description)
{
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_state == 1)
            return false;
        g_state = 1;
        g_message = "Saving the report...";
    }
    std::fprintf(stderr, "[report] saving (%zu characters typed)\n", description.size());
    std::thread(writeReport, description).detach();
    return true;
}
// 0 nothing yet, 1 saving, 2 saved, 3 failed; text = what to show.
int ps2tkReportStatus(std::string &text)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    text = g_message;
    return g_state;
}
// Opens the last report's folder in Explorer (else the reports folder).
void ps2tkReportOpenFolder()
{
    fs::path dir;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        dir = g_lastFolder.empty() ? exeDir() / L"reports" : g_lastFolder;
    }
    std::error_code ec;
    fs::create_directories(dir, ec);
    ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// --- stop 72: sending the report (docs/plans/bug-reports.md, step 5) ----------------------------------------------

namespace
{
    std::string urlEncode(const std::string &s)
    {
        static const char hex[] = "0123456789ABCDEF";
        std::string out;
        out.reserve(s.size() * 3);
        for (const unsigned char c : s)
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
                out += static_cast<char>(c);
            else
            {
                out += '%';
                out += hex[c >> 4];
                out += hex[c & 15];
            }
        return out;
    }
    // s cut to at most n bytes, not inside a UTF-8 character.
    std::string cutUtf8(const std::string &s, size_t n)
    {
        if (s.size() <= n)
            return s;
        while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0u) == 0x80u)
            --n;
        return s.substr(0, n);
    }
    // "[Bug] " and the description's first line, 80 bytes at most.
    std::string issueTitle(const std::string &description)
    {
        std::string line = description.substr(0, description.find('\n'));
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        if (line.empty())
            return "[Bug] (no description typed)";
        const std::string cut = cutUtf8(line, 80);
        return "[Bug] " + cut + (cut.size() < line.size() ? "..." : "");
    }
    std::string issueBody(const std::string &description, bool descriptionCut, const std::string &report,
                          bool reportCut, const std::string &reportZip)
    {
        std::string b = "### What happened (in the player's words)\n\n";
        b += description.empty() ? std::string("(Left empty in the game.)") : description;
        if (descriptionCut)
            b += "\n\n(Cut here to fit the link: the whole text is description.txt in the zip.)";
        b += "\n\n<details><summary>report.txt (build, Windows, graphics card, settings)</summary>\n\n```\n" + report;
        if (reportCut)
            b += "\n(Cut here to fit the link: the whole report.txt is in the zip.)";
        b += "\n```\n</details>\n\n### Files\n\nDrag **" + reportZip +
             "** into this box (the game opened its folder with it selected): it has the settings and the logs.\n\n"
             "The pictures zip (`_pictures_private.zip`) is the game's own art: **never attach it here**. Keep it: if it is "
             "needed, the developer asks for it here and says how to send it privately.\n";
        return b;
    }
    std::string issueUrl(std::string description, std::string report, const std::string &reportZip)
    {
        const std::string title = urlEncode(issueTitle(description));
        bool descriptionCut = false, reportCut = false;
        for (;;)
        {
            const std::string url = std::string(kIssueRepo) + "/issues/new?labels=bug&title=" + title + "&body=" +
                                    urlEncode(issueBody(description, descriptionCut, report, reportCut, reportZip));
            if (url.size() <= kIssueUrlMax || (report.empty() && description.empty()))
                return url;
            // An encoded byte is 1 to 3 characters: cut a third of the overshoot (and some), report.txt first.
            const size_t cut = std::max<size_t>((url.size() - kIssueUrlMax) / 3u, 64u);
            std::string &from = report.empty() ? description : report;
            (report.empty() ? descriptionCut : reportCut) = true;
            from = cutUtf8(from, from.size() > cut ? from.size() - cut : 0u);
        }
    }
    bool copyToClipboard(const fs::path &file)
    {
        // The file itself (paste in a chat or Explorer attaches or copies it) and its path as text.
        const std::wstring path = file.wstring();
        const size_t dropBytes = sizeof(DROPFILES) + (path.size() + 2u) * sizeof(wchar_t);
        HGLOBAL drop = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, dropBytes);
        HGLOBAL text = GlobalAlloc(GMEM_MOVEABLE, (path.size() + 1u) * sizeof(wchar_t));
        if (!drop || !text)
        {
            if (drop)
                GlobalFree(drop);
            if (text)
                GlobalFree(text);
            return false;
        }
        auto *df = static_cast<DROPFILES *>(GlobalLock(drop));
        df->pFiles = sizeof(DROPFILES);
        df->fWide = TRUE;
        std::memcpy(reinterpret_cast<char *>(df) + sizeof(DROPFILES), path.c_str(), path.size() * sizeof(wchar_t));
        GlobalUnlock(drop);
        std::memcpy(GlobalLock(text), path.c_str(), (path.size() + 1u) * sizeof(wchar_t));
        GlobalUnlock(text);
        // The game's window owns the clipboard when it is in front (a null owner may make SetClipboardData fail).
        HWND owner = GetForegroundWindow();
        DWORD pid = 0;
        if (owner)
            GetWindowThreadProcessId(owner, &pid);
        bool ok = false;
        for (int i = 0; i < 10 && !ok; ++i) // another program may hold it a moment
        {
            ok = OpenClipboard(pid == GetCurrentProcessId() ? owner : nullptr) != 0;
            if (!ok)
                Sleep(20);
        }
        if (!ok)
        {
            GlobalFree(drop);
            GlobalFree(text);
            return false;
        }
        EmptyClipboard();
        const bool dropSet = SetClipboardData(CF_HDROP, drop) != nullptr;
        const bool textSet = SetClipboardData(CF_UNICODETEXT, text) != nullptr;
        CloseClipboard();
        if (!dropSet)
            GlobalFree(drop);
        if (!textSet)
            GlobalFree(text);
        return dropSet || textSet;
    }
}

// True once a report is saved and it has a pictures zip.
bool ps2tkReportHasPictures()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_state == 2 && !g_picturesZip.empty();
}
// "Report on GitHub": the report's folder with its zip selected, then the new-issue page pre-filled.
void ps2tkReportOnGitHub()
{
    std::string description, report;
    fs::path zip;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_state != 2)
            return;
        description = g_issueDescription;
        report = g_issueReport;
        zip = g_reportZip;
        g_issueOpened = true;
    }
    const std::string url = issueUrl(description, report, narrow(zip.filename().wstring()));
    const std::wstring select = L"/select,\"" + zip.wstring() + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", select.c_str(), nullptr, SW_SHOWNORMAL);
    const auto r = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", wide(url).c_str(), nullptr, nullptr,
                                                           SW_SHOWNORMAL));
    std::fprintf(stderr, "[report] new GitHub issue opened in the browser (%zu-character link)%s\n", url.size(),
                 r > 32 ? "" : ": ShellExecute failed");
}
// "Copy the pictures zip": the file and its path on the clipboard. False when it could not.
bool ps2tkReportCopyPictures()
{
    fs::path zip;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        zip = g_picturesZip;
    }
    const bool ok = !zip.empty() && copyToClipboard(zip);
    std::fprintf(stderr, "[report] pictures zip %s the clipboard\n", ok ? "copied to" : "could not be copied to");
    std::lock_guard<std::mutex> lock(g_mutex);
    g_picturesCopied = ok;
    return ok;
}
// What the two buttons did since the report was saved: bit 0 the issue opened, bit 1 the pictures zip copied.
int ps2tkReportSent()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return (g_issueOpened ? 1 : 0) | (g_picturesCopied ? 2 : 0);
}

// DoC Recomp.exe, the player's launcher (installer plan step 2, stop 76).
//
// On start, if the game is not built yet in this folder, it builds it from the release payload
// (scripts\make_payload.ps1) and the player's own disc, in a window with the current step, a progress bar and the
// last lines of the log. Then, and on every later start, it starts doc_recomp.exe, which shows its own settings
// window (runtime/launcher.cpp). The steps are scripts\build_from_payload.ps1's, in C++:
//
//   1. disc       the boot executable from the disc image (kReleases below, checked by its SHA-256)
//   2. tools      llvm-mingw, CMake, Ninja and Python, downloaded into tools\ and checked by SHA-256
//                 (the Rogue Galaxy Recompiled pins, tools/install/install.ps1)
//   3. functions  tools\find_functions.py
//   4. recompile  ps2_recomp.exe (prebuilt)
//   5. overlays   tools\recomp_overlays.py
//   6. configure  CMake with Ninja and clang, everything from the payload (nothing fetched)
//   7. build      cmake --build
//   8. install    doc_recomp.exe, its DLLs and resources copied next to this launcher, where settings.ini, saves
//                 (cache\), texture packs and HD movies live
//
// After the last step the work files (build\ and the recompiled code under src\) are deleted: 0.7 GB the game does not
// use (stop 78). The tools stay, without the parts for other processors and languages, so an update needs no download.
//
// Each tool runs as a hidden child process (CREATE_NO_WINDOW, in a job so closing the window stops it), its output
// goes into install.log. A finished step leaves build-logs\<step>.done and is skipped next time; a changed payload
// (payload.txt) or disc image redoes the steps from there on. A failure says which step and keeps the finished ones.
//
// Switches: --check (hardware check only; exit code 0 ok, 1 warnings, 2 cannot run; with --report <file> the text
// goes into that file instead of a message box: the installer's page), --add-to-steam / --remove-from-steam (a
// non-Steam game entry for this launcher, steam_shortcut.cpp; --quiet: no questions or messages, Steam left alone if
// open),
// --rebuild (forget the finished steps), --no-start (build but do not start the game, for scripted tests),
// --check-updates (ask for a newer version now and say what came of it; exit code 10: the update is being installed),
// --after-setup (the installer's last page started it: no update question this once),
// --logs (the window about sending logs), --run-game (start the game without the checks before it: the Insert menu's
// Restart), unknown switches are ignored.
//
// Logs (stop 80): when the player chose to send them (asked once, log_sender.cpp), this launcher stays in the background
// while the game runs, without a window, sees how it ended and sends the log. Without a mailbox address
// (log_mailbox.h) it closes as soon as the game has started, as before.
//
// Updates (stop 79): at most once a day, before building or starting the game, the launcher asks GitHub for the port's
// releases (update_check.cpp). A newer one is offered with what is new and a warning that it rebuilds the game; on Yes
// the new setup is downloaded into updates\, checked against the SHA-256 GitHub publishes for it, and run over this
// install, keeping saves and settings. update_check=0 in settings.ini (a box in the settings window) turns the daily
// question off; a copy installed by Quiver Launcher or RecompLauncher leaves updates to it. Nothing about the player or the PC is sent.
// DOC_UPDATE_URL=<address>: ask there instead, for tests.
// DOC_TOOLS_DOWNLOADS=<folder>: look there for the toolchain archives before downloading (checked by SHA-256 too),
// and keep a copy there of each one downloaded.
#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <winhttp.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cwctype>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "doc_iso.h"
#include "doc_version_numbers.h"
#include "hardware_check.h"
#include "log_sender.h"
#include "steam_shortcut.h"
#include "themed_box.h"
#include "unpack.h"
#include "update_check.h"

namespace fs = std::filesystem;

namespace
{
    // ---- What is checked and fetched -------------------------------------------------------------------------------

    // The disc releases, by the boot program SYSTEM.CNF names (docs/plans/other-regions.md). The game is built for the
    // player's own disc: config\<serial> and cmake -DDOC_REGION=<serial>.
    struct Release
    {
        const char *boot;
        const char *sha256; // of the boot program, nullptr: no image seen yet
        const char *serial;
        const char *name;   // "This is the <name> of Dirge of Cerberus"
        bool hasConfig;     // config\<serial> exists: it can be built
        bool supported;     // else only with DOC_ALLOW_REGIONS=1 (the port's own tests)
    };
    constexpr Release kReleases[] = {
        {"SLUS_214.19", "61aa0adafd75c1cb293f478d5fd322f0ec3007e939ef46d601b3f7fc5ac14f47", "SLUS-21419",
         "US disc", true, true},
        {"SLES_541.85", "d51e59218891b61db4438824e04dcb8e19fe8468c7e034b2375856f771c21012", "SLES-54185",
         "European (PAL) disc", true, false},
        {"SLPM_662.71", "4cf1e4abf740446268372dc69774640654318f29133d4d89f8b65955ddafa941", "SLPM-66271",
         "first Japanese disc", false, false},
        {"SLPM_666.29", nullptr, "SLPM-66629", "Japanese International disc", false, false},
        {"SCAJ_201.69", nullptr, "SCAJ-20169", "Asian disc", false, false},
    };

    struct Tool
    {
        const wchar_t *name;    // folder under tools\ .
        const wchar_t *label;   // for the window
        const wchar_t *file;    // archive name
        const wchar_t *url;
        const char *sha256;
        const wchar_t *mustHave; // checked after unpacking, relative to tools\<name>
    };
    // Pinned as in Rogue Galaxy Recompiled's tools/install/install.ps1 (victor-takai/rogue-galaxy-recomp, GPL-3).
    const Tool kTools[] = {
        {L"llvm-mingw", L"the compiler (llvm-mingw, 180 MB)", L"llvm-mingw-20260616-ucrt-x86_64.zip",
         L"https://github.com/mstorsjo/llvm-mingw/releases/download/20260616/llvm-mingw-20260616-ucrt-x86_64.zip",
         "b9b68a4d276e16fa25802aaba458e4638f64b3884c290aaccdc2d87083b6ca35", L"bin\\clang++.exe"},
        {L"cmake", L"CMake", L"cmake-3.31.12-windows-x86_64.zip",
         L"https://github.com/Kitware/CMake/releases/download/v3.31.12/cmake-3.31.12-windows-x86_64.zip",
         "0c4baa40f28b3f8225eb3fdf6946c987b4fe901403b4eaf2fbbd9378100aaa0c", L"bin\\cmake.exe"},
        {L"ninja", L"Ninja", L"ninja-win.zip",
         L"https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip",
         "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65", L"ninja.exe"},
        {L"python", L"Python", L"cpython-3.12.13+20260807-x86_64-pc-windows-msvc-install_only.tar.gz",
         L"https://github.com/astral-sh/python-build-standalone/releases/download/20260807/"
         L"cpython-3.12.13%2B20260807-x86_64-pc-windows-msvc-install_only.tar.gz",
         "6cf2be701aa7e9470454c9c86285c1bcc1832518d63e39c3e34e9d8ea1cbb99f", L"python.exe"},
    };

    // What the game needs next to doc_recomp.exe, copied from build\ by the install step.
    const wchar_t *const kGameDirs[] = {L"resources", L"shadercache_pcsx2"};

    // ---- Small helpers ---------------------------------------------------------------------------------------------

    std::string utf8(const std::wstring &w)
    {
        if (w.empty())
            return {};
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(size_t(n), '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
        return s;
    }

    std::wstring wide(const std::string &s)
    {
        if (s.empty())
            return {};
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
        std::wstring w(size_t(n), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
        return w;
    }

    std::string trim(std::string s)
    {
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t'))
            s.pop_back();
        size_t i = 0;
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t'))
            ++i;
        return s.substr(i);
    }

    std::string readText(const fs::path &p)
    {
        std::ifstream f(p, std::ios::binary);
        std::ostringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    bool writeText(const fs::path &p, const std::string &s)
    {
        std::ofstream f(p, std::ios::binary | std::ios::trunc);
        f << s;
        return bool(f);
    }

    std::wstring fwd(const fs::path &p) // forward slashes, for CMake
    {
        std::wstring s = p.wstring();
        std::replace(s.begin(), s.end(), L'\\', L'/');
        return s;
    }

    // One argument, quoted for CommandLineToArgvW / the C runtime.
    std::wstring quoteArg(const std::wstring &a)
    {
        if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos)
            return a;
        std::wstring q = L"\"";
        size_t slashes = 0;
        for (wchar_t c : a)
        {
            if (c == L'\\')
            {
                ++slashes;
                continue;
            }
            if (c == L'"')
                q.append(slashes * 2 + 1, L'\\');
            else
                q.append(slashes, L'\\');
            slashes = 0;
            q.push_back(c);
        }
        q.append(slashes * 2, L'\\');
        q.push_back(L'"');
        return q;
    }

    std::wstring clock(double seconds)
    {
        const int s = int(seconds + 0.5);
        wchar_t b[32];
        swprintf(b, 32, L"%d:%02d", s / 60, s % 60);
        return b;
    }

    // ---- SHA-256 (Windows CNG) -------------------------------------------------------------------------------------

    class Sha256
    {
    public:
        Sha256()
        {
            BCryptOpenAlgorithmProvider(&alg_, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
            BCryptCreateHash(alg_, &hash_, nullptr, 0, nullptr, 0, 0);
        }
        ~Sha256()
        {
            if (hash_)
                BCryptDestroyHash(hash_);
            if (alg_)
                BCryptCloseAlgorithmProvider(alg_, 0);
        }
        void add(const void *p, size_t n) { BCryptHashData(hash_, PUCHAR(p), ULONG(n), 0); }
        std::string hex()
        {
            unsigned char d[32]{};
            BCryptFinishHash(hash_, d, sizeof(d), 0);
            static const char *x = "0123456789abcdef";
            std::string s;
            for (unsigned char c : d)
            {
                s.push_back(x[c >> 4]);
                s.push_back(x[c & 15]);
            }
            return s;
        }

    private:
        BCRYPT_ALG_HANDLE alg_ = nullptr;
        BCRYPT_HASH_HANDLE hash_ = nullptr;
    };

    std::string sha256File(const fs::path &p)
    {
        std::ifstream f(p, std::ios::binary);
        if (!f)
            return {};
        Sha256 h;
        std::vector<char> buf(1 << 20);
        while (f)
        {
            f.read(buf.data(), std::streamsize(buf.size()));
            if (f.gcount() > 0)
                h.add(buf.data(), size_t(f.gcount()));
        }
        return h.hex();
    }

    // ---- State shared by the window and the worker -----------------------------------------------------------------

    enum : UINT
    {
        WM_UI = WM_APP + 1, // the worker changed the step, progress or log tail
        WM_DONE             // wParam: 1 built, 0 failed or stopped
    };
    enum : int
    {
        ID_LOG = 101,
        ID_CANCEL,
        ID_RETRY,
        ID_TIMER = 1
    };
    constexpr size_t kTailLines = 14;

    fs::path g_app;     // this exe's folder: the game's folder
    fs::path g_iso;     // the player's disc image
    HWND g_wnd = nullptr, g_stepLabel = nullptr, g_bar = nullptr, g_timeLabel = nullptr, g_logBox = nullptr;
    HWND g_btnRetry = nullptr, g_btnLog = nullptr, g_btnCancel = nullptr;
    std::wstring g_hwSummary; // the hardware check in one line, shown under the title
    HFONT g_font = nullptr, g_bigFont = nullptr, g_monoFont = nullptr;
    HWND g_titleLabel = nullptr, g_hwLabel = nullptr;

    // The look (stop 77, the playtester's ask): the game's settings window and the installer, dark crimson and brass,
    // with a dark title bar and frame instead of Windows' own (runtime/launcher.cpp has the same colours).
    constexpr COLORREF kBg = RGB(18, 8, 8), kPanel = RGB(46, 16, 15), kPanelHi = RGB(74, 24, 21),
                       kLine = RGB(128, 42, 34), kText = RGB(234, 228, 222), kDim = RGB(160, 140, 132),
                       kCoral = RGB(222, 108, 84), kGold = RGB(216, 178, 76), kError = RGB(232, 64, 56);
    HBRUSH g_bgBrush = nullptr, g_panelBrush = nullptr;
    HANDLE g_job = nullptr;
    std::atomic<bool> g_cancel{false};
    std::atomic<bool> g_running{false};
    std::atomic<bool> g_uiPosted{false};
    bool g_noStart = false;
    bool g_updating = false;    // the window downloads an update instead of building the game
    update::Release g_update;   // the release on offer
    int g_exitCode = 0;
    std::chrono::steady_clock::time_point g_started;

    struct Shared
    {
        std::mutex m;
        std::wstring step = L"Starting";
        int progress = 0; // of 1000
        std::deque<std::string> tail;
        std::string error;     // the failure message
        std::string failedId;  // the failed step's id
    } g_ui;

    std::mutex g_logMx;
    std::ofstream g_log;

    void postUi()
    {
        if (g_wnd && !g_uiPosted.exchange(true))
            PostMessageW(g_wnd, WM_UI, 0, 0);
    }

    void logLine(const std::string &line)
    {
        {
            std::lock_guard<std::mutex> l(g_logMx);
            if (g_log)
                g_log << line << "\n";
        }
        {
            std::lock_guard<std::mutex> l(g_ui.m);
            g_ui.tail.push_back(line);
            while (g_ui.tail.size() > kTailLines)
                g_ui.tail.pop_front();
        }
        postUi();
    }

    void logFlush()
    {
        std::lock_guard<std::mutex> l(g_logMx);
        if (g_log)
            g_log.flush();
    }

    void setStepText(const std::wstring &s)
    {
        {
            std::lock_guard<std::mutex> l(g_ui.m);
            g_ui.step = s;
        }
        postUi();
    }

    // Progress: each step owns a share of the bar (its weight); within it, a fraction.
    int g_baseWeight = 0, g_stepWeight = 0, g_totalWeight = 1;
    void setFraction(double f)
    {
        f = std::clamp(f, 0.0, 1.0);
        const int p = int(1000.0 * (g_baseWeight + f * g_stepWeight) / g_totalWeight);
        {
            std::lock_guard<std::mutex> l(g_ui.m);
            if (p == g_ui.progress)
                return;
            g_ui.progress = p;
        }
        postUi();
    }

    // ---- Child processes -------------------------------------------------------------------------------------------

    std::wstring g_env; // environment block for the build tools (PATH cut down to them and Windows)

    void makeToolEnvironment()
    {
        const fs::path tools = g_app / L"tools";
        wchar_t sys[MAX_PATH]{}, win[MAX_PATH]{};
        GetSystemDirectoryW(sys, MAX_PATH);
        GetWindowsDirectoryW(win, MAX_PATH);
        const std::wstring path = L"PATH=" + (tools / L"llvm-mingw" / L"bin").wstring() + L";" +
                                  (tools / L"cmake" / L"bin").wstring() + L";" + (tools / L"ninja").wstring() + L";" +
                                  (tools / L"python").wstring() + L";" + sys + L";" + win;
        // Variables that would point a build tool somewhere else on this PC.
        const wchar_t *const drop[] = {L"PATH", L"CC", L"CXX", L"CFLAGS", L"CXXFLAGS", L"LDFLAGS", L"CMAKE_GENERATOR",
                                       L"CMAKE_PREFIX_PATH", L"PYTHONHOME", L"PYTHONPATH", L"INCLUDE", L"LIB",
                                       L"LIBPATH", L"VCINSTALLDIR", L"VSINSTALLDIR"};
        std::vector<std::wstring> vars;
        wchar_t *block = GetEnvironmentStringsW();
        for (const wchar_t *p = block; p && *p; p += wcslen(p) + 1)
        {
            std::wstring v = p;
            const size_t eq = v.find(L'=', 1);
            const std::wstring name = eq == std::wstring::npos ? v : v.substr(0, eq);
            bool skip = false;
            for (const wchar_t *d : drop)
                skip = skip || _wcsicmp(name.c_str(), d) == 0;
            if (!skip)
                vars.push_back(v);
        }
        FreeEnvironmentStringsW(block);
        vars.push_back(path);
        vars.push_back(L"PYTHONUTF8=1");
        std::sort(vars.begin(), vars.end(), [](const std::wstring &a, const std::wstring &b) {
            return _wcsicmp(a.c_str(), b.c_str()) < 0;
        });
        g_env.clear();
        for (const auto &v : vars)
        {
            g_env += v;
            g_env.push_back(L'\0');
        }
        g_env.push_back(L'\0');
    }

    // Why a build tool could not start, in words a player can act on. 0.1.4 logs: ps2_recomp.exe gave error 5 and,
    // seconds later, error 2 on every retry: a virus scanner blocked it, then took it away.
    std::string startFailure(const fs::path &exe, DWORD code)
    {
        const std::string name = utf8(exe.filename().wstring());
        const std::string what = "could not start " + name + " (Windows error " + std::to_string(code) + ")";
        const std::string scanner =
            "If a virus scanner reported it, restore it from the scanner's quarantine and allow the DoC Recomp folder "
            "in the scanner, then press Retry";
        switch (code)
        {
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PATH_NOT_FOUND:
            return what + ": the file is missing from " + utf8(exe.parent_path().wstring()) + ". " + scanner +
                   ". Reinstalling DoC Recomp also puts it back";
        case ERROR_ACCESS_DENIED:
        case ERROR_VIRUS_INFECTED:
        case ERROR_VIRUS_DELETED:
            return what + ": Windows or a virus scanner refused to run it. " + scanner;
        case 1260: // ERROR_ACCESS_DISABLED_BY_POLICY
        case 4551: // ERROR_SYSTEM_INTEGRITY_POLICY_VIOLATION: Smart App Control or an application control policy
            return what + ": a Windows policy blocks programs that are not signed, such as DoC Recomp's build tools. "
                          "Smart App Control is one (Windows Security, App & browser control); Windows can only turn "
                          "it back on after a reinstall";
        default:
            return what;
        }
    }

    // A known cause in a failed tool's output, for the message the player sees (0.1.4: a full disk showed only as
    // "cmake.exe failed", under a clang crash dump).
    std::string causeIn(const std::string &line)
    {
        if (line.find("No space left on device") != std::string::npos ||
            line.find("not enough space on the disk") != std::string::npos)
            return "the drive is full. The first build needs about 6 GB free on the drive DoC Recomp is in; free some "
                   "space, then press Retry";
        return {};
    }

    // Runs exe with args in cwd, hidden, every output line into install.log (and onLine). False with err on failure.
    bool runTool(const fs::path &exe, const std::vector<std::wstring> &args, const fs::path &cwd,
                 const std::function<void(const std::string &)> &onLine, std::string &err, bool toolEnv = true)
    {
        std::wstring cmd = quoteArg(exe.wstring());
        for (const auto &a : args)
            cmd += L" " + quoteArg(a);
        logLine("> " + utf8(cmd));

        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE rd = nullptr, wr = nullptr;
        if (!CreatePipe(&rd, &wr, &sa, 0))
        {
            err = "could not create a pipe";
            return false;
        }
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
        HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);

        STARTUPINFOW si{sizeof(si)};
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = nul;
        si.hStdOutput = wr;
        si.hStdError = wr;
        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> line(cmd.begin(), cmd.end());
        line.push_back(L'\0');
        const BOOL ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, TRUE,
                                       CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED,
                                       toolEnv ? g_env.data() : nullptr, cwd.c_str(), &si, &pi);
        CloseHandle(wr);
        if (nul != INVALID_HANDLE_VALUE)
            CloseHandle(nul);
        if (!ok)
        {
            const DWORD code = GetLastError();
            CloseHandle(rd);
            err = startFailure(exe, code);
            return false;
        }
        AssignProcessToJobObject(g_job, pi.hProcess);
        ResumeThread(pi.hThread);
        CloseHandle(pi.hThread);

        std::string pending, cause;
        const auto seen = [&](const std::string &l) {
            logLine(l);
            if (cause.empty())
                cause = causeIn(l);
            if (onLine)
                onLine(l);
        };
        char buf[8192];
        DWORD n = 0;
        while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n)
        {
            pending.append(buf, n);
            size_t start = 0;
            for (size_t i = 0; i < pending.size(); ++i)
                if (pending[i] == '\n' || pending[i] == '\r')
                {
                    if (i > start)
                        seen(pending.substr(start, i - start));
                    start = i + 1;
                }
            pending.erase(0, start);
        }
        if (!pending.empty())
            seen(pending);
        CloseHandle(rd);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        if (g_cancel)
        {
            err = "stopped";
            return false;
        }
        if (code != 0)
        {
            err = utf8(exe.filename().wstring()) + " failed (exit code " + std::to_string(code) + ")";
            if (!cause.empty())
                err += ": " + cause;
            return false;
        }
        return true;
    }

    // Progress for a tool that prints no counts: it creeps towards the end over about `expected` seconds.
    struct Creep
    {
        explicit Creep(double expectedSeconds) : expected(expectedSeconds) {}
        void operator()(const std::string &) const
        {
            const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            setFraction(1.0 - std::exp(-t / expected));
        }
        double expected;
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    };

    // ---- Downloads (WinHTTP) ---------------------------------------------------------------------------------------

    const wchar_t *const kUserAgent = L"DoC-Recomp-Launcher/" DOC_VERSION_W;

    bool download(const std::wstring &url, const fs::path &to, const std::function<void(double)> &progress,
                  std::string &err, int timeoutMs = 0)
    {
        URL_COMPONENTS u{sizeof(u)};
        wchar_t host[256]{}, path[2048]{};
        u.lpszHostName = host;
        u.dwHostNameLength = DWORD(std::size(host));
        u.lpszUrlPath = path;
        u.dwUrlPathLength = DWORD(std::size(path));
        if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u))
        {
            err = "bad download address";
            return false;
        }
        HINTERNET s = WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!s) // Windows before 8.1 has no automatic proxy
            s = WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                            WINHTTP_NO_PROXY_BYPASS, 0);
        if (s && timeoutMs)
            WinHttpSetTimeouts(s, timeoutMs, timeoutMs, timeoutMs, timeoutMs);
        HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : nullptr;
        HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                        : nullptr;
        bool ok = r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                  WinHttpReceiveResponse(r, nullptr);
        DWORD status = 0, len = sizeof(status);
        if (ok)
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &status, &len, WINHTTP_NO_HEADER_INDEX);
        if (!ok || status != 200)
        {
            err = ok ? "the server answered " + std::to_string(status)
                     : "no connection (Windows error " + std::to_string(GetLastError()) + ")";
            ok = false;
        }
        unsigned long long total = 0, got = 0;
        if (ok)
        {
            wchar_t lenText[32]{};
            DWORD lenSize = sizeof(lenText);
            if (WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, lenText, &lenSize,
                                    WINHTTP_NO_HEADER_INDEX))
                total = _wcstoui64(lenText, nullptr, 10);
            std::ofstream f(to, std::ios::binary | std::ios::trunc);
            std::vector<char> buf(1 << 16);
            for (;;)
            {
                if (g_cancel)
                {
                    err = "stopped";
                    ok = false;
                    break;
                }
                DWORD n = 0;
                if (!WinHttpReadData(r, buf.data(), DWORD(buf.size()), &n))
                {
                    err = "the download broke off (Windows error " + std::to_string(GetLastError()) + ")";
                    ok = false;
                    break;
                }
                if (n == 0)
                    break;
                f.write(buf.data(), n);
                got += n;
                if (total)
                    progress(double(got) / double(total));
            }
            if (ok && !f)
            {
                err = "could not write " + utf8(to.wstring());
                ok = false;
            }
        }
        if (r)
            WinHttpCloseHandle(r);
        if (c)
            WinHttpCloseHandle(c);
        if (s)
            WinHttpCloseHandle(s);
        return ok;
    }

    // ---- settings.ini's disc line ----------------------------------------------------------------------------------

    fs::path settingsPath() { return g_app / L"settings.ini"; }

    std::wstring readIsoSetting()
    {
        std::istringstream in(readText(settingsPath()));
        std::string line;
        while (std::getline(in, line))
        {
            line = trim(line);
            if (line.rfind("iso=", 0) == 0)
                return wide(trim(line.substr(4)));
        }
        return {};
    }

    void writeIsoSetting(const std::wstring &iso)
    {
        std::istringstream in(readText(settingsPath()));
        std::string out, line;
        bool done = false;
        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (trim(line).rfind("iso=", 0) == 0)
            {
                if (done)
                    continue;
                line = "iso=" + utf8(iso);
                done = true;
            }
            out += line + "\r\n";
        }
        if (!done)
            out += "iso=" + utf8(iso) + "\r\n";
        writeText(settingsPath(), out);
    }

    std::wstring chooseIso(HWND owner, const std::wstring &current)
    {
        wchar_t file[MAX_PATH * 4]{};
        if (!current.empty())
            wcsncpy_s(file, current.c_str(), _TRUNCATE);
        OPENFILENAMEW o{sizeof(o)};
        o.hwndOwner = owner;
        o.lpstrFilter = L"Disc images (*.iso)\0*.iso\0All files\0*.*\0";
        o.lpstrFile = file;
        o.nMaxFile = DWORD(std::size(file));
        o.lpstrTitle = L"Choose your Dirge of Cerberus disc image (US, SLUS-21419)";
        o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER;
        return GetOpenFileNameW(&o) ? std::wstring(file) : std::wstring();
    }

    // ---- The steps -------------------------------------------------------------------------------------------------

    fs::path srcDir() { return g_app / L"src"; }
    fs::path buildDir() { return g_app / L"build"; }
    fs::path stampDir() { return g_app / L"build-logs"; }
    fs::path toolsDir() { return g_app / L"tools"; }
    fs::path recompiler() { return g_app / L"prebuilt" / L"bin" / L"ps2_recomp.exe"; }
    fs::path python() { return toolsDir() / L"python" / L"python.exe"; }
    fs::path cmake() { return toolsDir() / L"cmake" / L"bin" / L"cmake.exe"; }

    const Release *findRelease(const std::string &boot)
    {
        for (const Release &r : kReleases)
            if (boot == r.boot)
                return &r;
        return nullptr;
    }

    bool allowRegions()
    {
        wchar_t v[8]{};
        return GetEnvironmentVariableW(L"DOC_ALLOW_REGIONS", v, DWORD(std::size(v))) && v[0] == L'1';
    }

    // The release of the chosen disc, for the steps after the disc step (which checked it, perhaps on an earlier start).
    const Release *discRelease(std::string &err)
    {
        const Release *const r = doc_iso::mount(g_iso) ? findRelease(doc_iso::bootElfName()) : nullptr;
        if (!r || !r->hasConfig)
        {
            err = "Could not read which release the disc image is: " + utf8(g_iso.wstring());
            return nullptr;
        }
        return r;
    }

    bool stepDisc(std::string &err)
    {
        std::error_code ec;
        if (!fs::is_regular_file(g_iso, ec))
        {
            err = "The disc image is not there: " + utf8(g_iso.wstring());
            return false;
        }
        logLine("Disc image: " + utf8(g_iso.wstring()));
        if (!doc_iso::mount(g_iso))
        {
            err = "This file is not a readable disc image (an uncompressed .iso is needed): " + utf8(g_iso.wstring());
            return false;
        }
        const std::string boot = doc_iso::bootElfName();
        const Release *const rel = findRelease(boot);
        if (!rel)
        {
            err = "This is not the US disc of Dirge of Cerberus (SLUS-21419): its boot program is " +
                  (boot.empty() ? std::string("missing") : boot) + ", not " + kReleases[0].boot + ".";
            return false;
        }
        if (!rel->supported && !(rel->hasConfig && allowRegions()))
        {
            err = std::string("This is the ") + rel->name + " of Dirge of Cerberus (" + rel->serial +
                  "). The port only works with the US disc (SLUS-21419) so far; support for other regions is planned.";
            return false;
        }
        doc_iso::Entry e;
        std::vector<uint8_t> elf;
        if (!doc_iso::lookup(boot, e) || !doc_iso::readFile(e, elf))
        {
            err = "Could not read " + boot + " from the disc image.";
            return false;
        }
        Sha256 h;
        h.add(elf.data(), elf.size());
        const std::string got = h.hex();
        logLine(boot + ": " + std::to_string(elf.size()) + " bytes, SHA-256 " + got);
        if (!rel->sha256 || got != rel->sha256)
        {
            err = "The disc's " + boot + " is not the one the port is made for (SHA-256 differs): a different "
                  "release, or a modified or damaged image.";
            return false;
        }
        if (!rel->supported)
            logLine(std::string("DOC_ALLOW_REGIONS=1: building for the ") + rel->name + " (" + rel->serial + ")");
        fs::create_directories(srcDir() / L"game", ec);
        std::ofstream f(srcDir() / L"game" / boot, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char *>(elf.data()), std::streamsize(elf.size()));
        if (!f)
        {
            err = "Could not write src\\game\\" + boot + ".";
            return false;
        }
        return true;
    }

    // Parts of the tools that building this game never uses (stop 78): half of their size. Relative to tools\, the last
    // part may hold a * at one or both ends, or one inside.
    const wchar_t *const kUnusedToolParts[] = {
        L"llvm-mingw\\aarch64-w64-mingw32", L"llvm-mingw\\arm64ec-w64-mingw32", L"llvm-mingw\\armv7-w64-mingw32",
        L"llvm-mingw\\i686-w64-mingw32", L"llvm-mingw\\python", L"llvm-mingw\\busybox",
        L"llvm-mingw\\lib\\clang\\22\\lib\\linux", L"llvm-mingw\\bin\\aarch64-*", L"llvm-mingw\\bin\\arm64ec-*",
        L"llvm-mingw\\bin\\armv7-*", L"llvm-mingw\\bin\\i686-*", L"llvm-mingw\\bin\\*lldb*",
        L"llvm-mingw\\bin\\libpython*", L"llvm-mingw\\bin\\clangd.exe", L"llvm-mingw\\bin\\clang-tidy.exe",
        L"llvm-mingw\\bin\\libclang_rt.asan*", L"cmake\\doc", L"cmake\\man", L"cmake\\bin\\cmake-gui.exe",
        L"cmake\\share\\cmake-3.31\\Help", L"python\\*.pdb", L"python\\DLLs\\*.pdb", L"python\\DLLs\\t*86t.dll",
        L"python\\DLLs\\_tkinter.pyd", L"python\\tcl", L"python\\Lib\\idlelib", L"python\\Lib\\site-packages",
        L"python\\Lib\\ensurepip",
    };

    void removeUnusedToolParts(const wchar_t *tool)
    {
        const std::wstring prefix = std::wstring(tool) + L"\\";
        std::error_code ec;
        for (const wchar_t *part : kUnusedToolParts)
        {
            const std::wstring rel = part;
            if (rel.rfind(prefix, 0) != 0)
                continue;
            const fs::path p = toolsDir() / rel;
            const std::wstring name = p.filename().wstring();
            const size_t star = name.find(L'*');
            if (star == std::wstring::npos)
            {
                fs::remove_all(p, ec);
                continue;
            }
            const std::wstring first = name.substr(0, star);
            std::wstring last = name.substr(star + 1);
            const size_t star2 = last.find(L'*'); // "*lldb*": anywhere in the name
            const std::wstring middle = star2 == std::wstring::npos ? std::wstring() : last.substr(0, star2);
            if (star2 != std::wstring::npos)
                last = last.substr(star2 + 1);
            std::vector<fs::path> found;
            for (const auto &e : fs::directory_iterator(p.parent_path(), ec))
            {
                const std::wstring n = e.path().filename().wstring();
                if (n.size() >= first.size() + middle.size() + last.size() && n.rfind(first, 0) == 0 &&
                    n.compare(n.size() - last.size(), last.size(), last) == 0 && n.find(middle) != std::wstring::npos)
                    found.push_back(e.path());
            }
            for (const auto &d : found)
                fs::remove_all(d, ec);
        }
    }

    // Windows' own tar.exe, else a bsdtar on PATH (GNU tar, as in Git's usr\bin, reads C:\... as a remote host), else
    // empty. DOC_TEST_NO_TAR=1 pretends there is none, to test the launcher's own unpacker.
    fs::path findTar()
    {
        wchar_t flag[8]{};
        if (GetEnvironmentVariableW(L"DOC_TEST_NO_TAR", flag, DWORD(std::size(flag))) && flag[0] == L'1')
            return {};
        std::error_code ec;
        wchar_t sys[MAX_PATH]{};
        GetSystemDirectoryW(sys, MAX_PATH);
        const fs::path own = fs::path(sys) / L"tar.exe";
        if (fs::exists(own, ec))
            return own;
        wchar_t found[MAX_PATH * 2]{};
        if (!SearchPathW(nullptr, L"tar.exe", nullptr, DWORD(std::size(found)), found, nullptr))
            return {};
        bool bsd = false;
        std::string ignored;
        runTool(found, {L"--version"}, fs::path(found).parent_path(),
                [&](const std::string &l) { bsd = bsd || l.find("bsdtar") != std::string::npos; }, ignored, false);
        if (!bsd)
            logLine("The tar.exe on PATH is not bsdtar; not used");
        return bsd ? fs::path(found) : fs::path();
    }

    bool fetchTool(const Tool &t, double base, double share, std::string &err)
    {
        const fs::path dir = toolsDir() / t.name;
        const fs::path stamp = dir / L".doc-sha256";
        std::error_code ec;
        if (trim(readText(stamp)) == t.sha256 && fs::exists(dir / t.mustHave, ec))
        {
            logLine(utf8(t.name) + ": already there");
            removeUnusedToolParts(t.name); // unpacked by an older launcher
            setFraction(base + share);
            return true;
        }
        const fs::path downloads = toolsDir() / L"downloads";
        fs::create_directories(downloads, ec);
        const fs::path archive = downloads / t.file;

        bool have = fs::exists(archive, ec) && sha256File(archive) == t.sha256;
        wchar_t given[MAX_PATH * 2]{};
        if (!have && GetEnvironmentVariableW(L"DOC_TOOLS_DOWNLOADS", given, DWORD(std::size(given))))
        {
            const fs::path from = fs::path(given) / t.file;
            if (fs::exists(from, ec) && sha256File(from) == t.sha256)
            {
                logLine(utf8(t.name) + ": taken from " + utf8(from.wstring()));
                have = CopyFileW(from.c_str(), archive.c_str(), FALSE) != 0;
            }
        }
        if (!have)
        {
            setStepText(std::wstring(L"Downloading ") + t.label);
            logLine("Downloading " + utf8(t.url));
            const fs::path part = archive.wstring() + L".part";
            if (!download(t.url, part, [&](double f) { setFraction(base + share * 0.85 * f); }, err))
            {
                fs::remove(part, ec);
                if (err != "stopped")
                    err = "Downloading " + utf8(t.label) + " failed: " + err + ". Check the internet connection.";
                return false;
            }
            const std::string got = sha256File(part);
            if (got != t.sha256)
            {
                fs::remove(part, ec);
                err = "The download of " + utf8(t.label) + " is not the expected file (SHA-256 " + got +
                      "). Try again; if it repeats, something on this network changes downloads.";
                return false;
            }
            fs::rename(part, archive, ec);
            if (ec)
            {
                err = "Could not store the download in " + utf8(archive.wstring());
                return false;
            }
            if (*given) // keep a copy there for the next fresh folder (developer runs, the private test bundle)
            {
                fs::create_directories(given, ec);
                CopyFileW(archive.c_str(), (fs::path(given) / t.file).c_str(), FALSE);
            }
        }

        setStepText(std::wstring(L"Unpacking ") + t.label);
        const fs::path unpack = dir.wstring() + L".unpack";
        fs::remove_all(dir, ec);
        fs::remove_all(unpack, ec);
        fs::create_directories(unpack, ec);
        // Windows' tar.exe (Windows 10 1803 and later) is the fastest; a trimmed Windows may lack it (a 0.1.3 player
        // log), so then a tar on PATH, then the launcher's own unpacker.
        const fs::path tar = findTar();
        bool unpacked = false;
        if (!tar.empty())
        {
            // -m: the files get the time of unpacking. Restoring the archive's times failed on one 0.1.4 player's PC
            // ("Can't restore time: Invalid argument"), and nothing here needs them.
            unpacked = runTool(tar, {L"-xmf", archive.wstring(), L"-C", unpack.wstring()}, unpack,
                               [&](const std::string &) { setFraction(base + share * 0.85); }, err, false);
            if (!unpacked && err == "stopped")
                return false;
            if (!unpacked)
            {
                logLine("tar.exe failed (" + err + "); unpacking with the launcher's own unpacker");
                fs::remove_all(unpack, ec);
                fs::create_directories(unpack, ec);
            }
        }
        else
            logLine("No tar.exe on this PC; unpacking with the launcher's own unpacker");
        if (!unpacked &&
            !unpack::archive(
                archive, unpack, [&](double f) { setFraction(base + share * (0.85 + 0.1 * f)); },
                [] { return g_cancel.load(); }, err))
        {
            if (err != "stopped")
                err = "Unpacking " + utf8(t.label) + " failed: " + err;
            return false;
        }
        // An archive with one top folder (llvm-mingw-..., cmake-..., python) becomes tools\<name>; a flat one is used as is.
        std::vector<fs::path> entries;
        for (const auto &e : fs::directory_iterator(unpack, ec))
            entries.push_back(e.path());
        const fs::path top = entries.size() == 1 && fs::is_directory(entries[0], ec) ? entries[0] : unpack;
        if (!unpack::moveFolder(top, dir, [](const std::string &l) { logLine(l); }, err))
        {
            err = "Could not move " + utf8(t.name) + " into place: " + err;
            return false;
        }
        unpack::removeTree(unpack); // what a scanner still holds goes at the end of stepTools or on a later start
        if (!fs::exists(dir / t.mustHave, ec))
        {
            err = utf8(t.label) + " unpacked without " + utf8(t.mustHave);
            return false;
        }
        writeText(stamp, t.sha256);
        removeUnusedToolParts(t.name);
        fs::remove(archive, ec); // unpacked: the archive is no longer needed (stepTools retries what a scanner held)
        logLine(utf8(t.name) + ": ready");
        setFraction(base + share);
        return true;
    }

    bool stepTools(std::string &err)
    {
        const double share = 1.0 / double(std::size(kTools));
        for (size_t i = 0; i < std::size(kTools); ++i)
            if (!fetchTool(kTools[i], share * double(i), share, err))
                return false;
        // A virus scanner may still hold an archive just unpacked; try again now, and leave it if it still fails.
        std::error_code ec;
        fs::remove_all(toolsDir() / L"downloads", ec);
        if (ec)
            logLine("Could not delete tools/downloads yet (" + ec.message() + "); it is deleted on a later start.");
        for (const auto &e : fs::directory_iterator(toolsDir(), ec)) // left by a copy instead of a move
            if (e.path().extension() == L".unpack" && !unpack::removeTree(e.path()))
                logLine("Could not delete " + utf8(e.path().filename().wstring()) + " yet; it is deleted on a later start.");
        return true;
    }

    bool stepFunctions(std::string &err)
    {
        const Release *const r = discRelease(err);
        if (!r)
            return false;
        const std::wstring config = L"config\\" + wide(r->serial);
        Creep c(8);
        return runTool(python(),
                       {L"-I", L"tools\\find_functions.py", L"game\\" + wide(r->boot), config + L"\\functions.csv",
                        config + L"\\overlay_calls.txt"},
                       srcDir(), c, err);
    }

    bool stepRecompile(std::string &err)
    {
        const Release *const r = discRelease(err);
        if (!r)
            return false;
        std::error_code ec;
        fs::remove_all(srcDir() / L"generated", ec);
        fs::create_directories(srcDir() / L"generated", ec);
        Creep c(30);
        return runTool(recompiler(), {L"config\\" + wide(r->serial) + L"\\doc.toml"}, srcDir(), c, err);
    }

    bool stepOverlays(std::string &err)
    {
        const Release *const r = discRelease(err);
        if (!r)
            return false;
        Creep c(15);
        return runTool(python(),
                       {L"-I", L"tools\\recomp_overlays.py", g_iso.wstring(), recompiler().wstring(), L"--region",
                        wide(r->serial)},
                       srcDir(), c, err);
    }

    bool stepConfigure(std::string &err)
    {
        const Release *const r = discRelease(err);
        if (!r)
            return false;
        const fs::path deps = g_app / L"deps";
        const fs::path bin = g_app / L"prebuilt" / L"bin";
        const fs::path llvm = toolsDir() / L"llvm-mingw" / L"bin";
        std::error_code ec;
        fs::remove(buildDir() / L"CMakeCache.txt", ec); // a cache from an older payload or tool set would win
        Creep c(12);
        return runTool(cmake(),
                       {L"-S", srcDir().wstring(), L"-B", buildDir().wstring(), L"-G", L"Ninja",
                        L"-DCMAKE_BUILD_TYPE=Release", L"-DDOC_REGION=" + wide(r->serial),
                        L"-DCMAKE_MAKE_PROGRAM=" + fwd(toolsDir() / L"ninja" / L"ninja.exe"),
                        L"-DCMAKE_C_COMPILER=" + fwd(llvm / L"clang.exe"),
                        L"-DCMAKE_CXX_COMPILER=" + fwd(llvm / L"clang++.exe"), L"-DDOC_KZBRIDGE_DIR=" + fwd(bin),
                        L"-DDOC_MSVC_RUNTIME_DIR=" + fwd(bin),
                        L"-DDOC_PCSX2GS_DIR=" + fwd(g_app / L"prebuilt" / L"pcsx2gs"),
                        L"-DFETCHCONTENT_FULLY_DISCONNECTED=ON",
                        L"-DFETCHCONTENT_SOURCE_DIR_RAYLIB=" + fwd(deps / L"raylib"),
                        L"-DFFMPEG_PREBUILT_URL=" + fwd(deps / L"ffmpeg-n7.1-241205-lgpl-amd64-doc.zip")},
                       g_app, c, err);
    }

    bool stepBuild(std::string &err)
    {
        // Ninja prints "[done/total] ..." for every job.
        return runTool(cmake(), {L"--build", buildDir().wstring(), L"--parallel"}, g_app,
                       [](const std::string &l) {
                           int done = 0, total = 0;
                           if (l.size() > 3 && l[0] == '[' && sscanf_s(l.c_str(), "[%d/%d]", &done, &total) == 2 &&
                               total > 0)
                               setFraction(double(done) / double(total));
                       },
                       err);
    }

    bool copyIfNewer(const fs::path &from, const fs::path &to, std::string &err)
    {
        std::error_code ec;
        fs::copy_file(from, to, fs::copy_options::update_existing, ec);
        if (ec)
        {
            err = "Could not copy " + utf8(from.filename().wstring()) + " into the game's folder: " + ec.message() +
                  (ec.value() == ERROR_SHARING_VIOLATION ? " (is the game still running?)" : "");
            return false;
        }
        return true;
    }

    bool stepInstall(std::string &err)
    {
        std::error_code ec;
        const fs::path b = buildDir();
        if (!fs::exists(b / L"doc_recomp.exe", ec))
        {
            err = "The build made no doc_recomp.exe.";
            return false;
        }
        int n = 0;
        for (const auto &e : fs::directory_iterator(b, ec))
        {
            const std::wstring ext = e.path().extension().wstring();
            if (e.is_regular_file() && (_wcsicmp(ext.c_str(), L".dll") == 0 || e.path().filename() == L"doc_recomp.exe" ||
                                        e.path().filename() == L"doc_recomp.pdb"))
            {
                if (!copyIfNewer(e.path(), g_app / e.path().filename(), err))
                    return false;
                ++n;
            }
        }
        for (const wchar_t *d : kGameDirs)
        {
            fs::create_directories(g_app / d, ec);
            for (const auto &e : fs::recursive_directory_iterator(b / d, ec))
            {
                const fs::path rel = fs::relative(e.path(), b, ec);
                if (e.is_directory())
                    fs::create_directories(g_app / rel, ec);
                else if (e.is_regular_file())
                {
                    if (!copyIfNewer(e.path(), g_app / rel, err))
                        return false;
                    ++n;
                }
            }
        }
        logLine("Copied " + std::to_string(n) + " files into " + utf8(g_app.wstring()));
        return true;
    }

    struct Step
    {
        const char *id;
        const wchar_t *label;
        int weight;                       // share of the progress bar (about its seconds on a fast PC)
        bool (*run)(std::string &err);
        bool usesIso;                     // redone when the disc image changes
        bool noStamp;                     // checks itself each time (the tools)
        const wchar_t *output;            // must still exist for the steps after it (relative to the game's folder)
    };
    const Step kSteps[] = {
        {"disc", L"Checking your disc", 2, stepDisc, true, false, L"src\\game"},
        {"tools", L"Getting the build tools", 20, stepTools, false, true, nullptr},
        {"functions", L"Finding the game's functions", 5, stepFunctions, true, false, nullptr},
        {"recompile", L"Recompiling the game's code", 30, stepRecompile, true, false, L"src\\generated"},
        {"overlays", L"Recompiling the boss code", 10, stepOverlays, true, false, L"src\\generated_overlays"},
        {"configure", L"Preparing the build", 10, stepConfigure, false, false, L"build\\build.ninja"},
        {"build", L"Compiling the game", 100, stepBuild, false, false, L"build\\doc_recomp.exe"},
        {"install", L"Putting the game in place", 3, stepInstall, false, false, L"doc_recomp.exe"},
    };

    std::string payloadKey()
    {
        const std::string p = readText(g_app / L"payload.txt");
        if (p.empty())
            return "no-payload.txt";
        Sha256 h;
        h.add(p.data(), p.size());
        return h.hex();
    }

    std::string stepKey(const Step &s, const std::string &payload)
    {
        return payload + (s.usesIso ? "|" + utf8(g_iso.wstring()) : std::string());
    }

    fs::path stampPath(const Step &s) { return stampDir() / (std::string(s.id) + ".done"); }

    bool stampFits(const Step &s, const std::string &payload)
    {
        return trim(readText(stampPath(s))) == stepKey(s, payload);
    }

    // For a build that goes on where it stopped: the step's result must still be there too.
    bool stepDone(const Step &s, const std::string &payload)
    {
        std::error_code ec;
        return stampFits(s, payload) && (!s.output || fs::exists(g_app / s.output, ec));
    }

    // Every step was done for this payload and disc, and the game is there. The work files are not looked for: they are
    // deleted after a finished build (removeWorkFiles).
    bool isBuilt()
    {
        const std::string payload = payloadKey();
        for (const auto &s : kSteps)
            if (!s.noStamp && !stampFits(s, payload))
                return false;
        std::error_code ec;
        return fs::exists(g_app / L"doc_recomp.exe", ec);
    }

    // Stop 78: after a finished build, what only the build needed goes. It is all made again from the disc and the
    // payload when an update rebuilds the game.
    void removeWorkFiles()
    {
        setStepText(L"Tidying up");
        for (const fs::path &p : {buildDir(), srcDir() / L"generated", srcDir() / L"generated_overlays",
                                  srcDir() / L"out", srcDir() / L"game"})
        {
            std::error_code ec;
            fs::remove_all(p, ec);
            if (ec)
                logLine("Could not delete " + utf8(p.wstring()) + " (" + ec.message() + "); it is not needed any more.");
        }
        logLine("Deleted the work files of the build.");
        logFlush();
    }

    void forgetSteps()
    {
        std::error_code ec;
        for (const auto &s : kSteps)
            fs::remove(stampPath(s), ec);
    }

    bool runSteps()
    {
        const std::string payload = payloadKey();
        g_totalWeight = 0;
        for (const auto &s : kSteps)
            g_totalWeight += s.weight;
        g_baseWeight = 0;
        bool redo = false; // once a step runs, every later one runs too
        const int count = int(std::size(kSteps));
        for (int i = 0; i < count; ++i)
        {
            const Step &s = kSteps[i];
            g_stepWeight = s.weight;
            wchar_t head[160];
            swprintf(head, 160, L"Step %d of %d: %s", i + 1, count, s.label);
            setStepText(head);
            setFraction(0);
            if (!s.noStamp && !redo && stepDone(s, payload))
            {
                logLine(std::string("=== ") + utf8(head) + ": done before, skipped");
                g_baseWeight += s.weight;
                continue;
            }
            logLine(std::string("=== ") + utf8(head));
            if (!s.noStamp)
            {
                redo = true;
                std::error_code ec;
                for (int j = i; j < count; ++j)
                    fs::remove(stampPath(kSteps[j]), ec);
            }
            const auto t0 = std::chrono::steady_clock::now();
            std::string err;
            const bool ok = s.run(err);
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            if (!ok || g_cancel)
            {
                if (g_cancel)
                    err = "stopped";
                logLine("FAILED after " + std::to_string(int(secs)) + " s: " + err);
                logFlush();
                std::lock_guard<std::mutex> l(g_ui.m);
                g_ui.error = err;
                g_ui.failedId = s.id;
                g_ui.step = L"Stopped at step " + std::to_wstring(i + 1) + L" of " + std::to_wstring(count) + L": " +
                            s.label;
                return false;
            }
            logLine("--- " + utf8(s.label) + ": " + std::to_string(int(secs + 0.5)) + " s");
            if (!s.noStamp)
            {
                std::error_code ec;
                fs::create_directories(stampDir(), ec);
                writeText(stampPath(s), stepKey(s, payload));
            }
            g_baseWeight += s.weight;
            setFraction(0);
            logFlush();
        }
        removeWorkFiles();
        return true;
    }

    bool downloadUpdate(std::string &err); // below
    bool runUpdate()
    {
        g_baseWeight = 0;
        g_stepWeight = g_totalWeight = 1;
        std::string err;
        if (downloadUpdate(err) && !g_cancel)
            return true;
        logLine("The update stopped: " + err);
        std::lock_guard<std::mutex> l(g_ui.m);
        g_ui.error = err;
        return false;
    }

    DWORD WINAPI worker(void *)
    {
        const bool ok = g_updating ? runUpdate() : runSteps();
        PostMessageW(g_wnd, WM_DONE, ok ? 1 : 0, 0);
        return 0;
    }

    // ---- Starting the game -----------------------------------------------------------------------------------------

    HANDLE g_game = nullptr;  // the running game, for waitForGame
    std::string g_runId;

    bool startGame(HWND owner)
    {
        // DOC_RUN_ID: the game repeats it in its log's first line. DOC_LOGS: the game shows the choice about logs, and its
        // Restart goes through this launcher.
        g_runId = std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64());
        SetEnvironmentVariableW(L"DOC_RUN_ID", wide(g_runId).c_str());
        SetEnvironmentVariableW(L"DOC_LOGS", logs::available() ? L"1" : nullptr);
        const fs::path exe = g_app / L"doc_recomp.exe";
        std::wstring cmd = quoteArg(exe.wstring());
        std::vector<wchar_t> line(cmd.begin(), cmd.end());
        line.push_back(L'\0');
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, g_app.c_str(),
                            &si, &pi)) // a console program: its log is last-run.log, so no console window
        {
            const std::wstring m = L"Could not start the game:\n" + exe.wstring() + L"\n\nWindows error " +
                                   std::to_wstring(GetLastError()) + L".";
            themed::box(owner, m.c_str(), L"DoC Recomp", MB_ICONERROR);
            return false;
        }
        CloseHandle(pi.hThread);
        g_game = pi.hProcess;
        return true;
    }

    // An installer that updates this copy asks programs in the way to close (Restart Manager), through their windows. While
    // it waits in the background the launcher has one for that only, never shown; it then goes at once, without sending.
    LRESULT CALLBACK backgroundProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
    {
        if (msg == WM_CLOSE || (msg == WM_ENDSESSION && wp))
            ExitProcess(0);
        return DefWindowProcW(h, msg, wp, lp);
    }

    // Waits for `what` and keeps that window answering.
    void waitInBackground(HANDLE what)
    {
        while (MsgWaitForMultipleObjects(1, &what, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
        {
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
                DispatchMessageW(&m);
        }
    }

    // Stop 80: until the game ends, then its log, if the player chose that. Nothing is shown.
    void waitForGame(HANDLE mtx)
    {
        if (!g_game || !logs::available())
            return;
        if (mtx)
        {
            ReleaseMutex(mtx); // another start is the player's business, as before
            CloseHandle(mtx);
        }
        SetProcessWorkingSetSize(GetCurrentProcess(), SIZE_T(-1), SIZE_T(-1)); // give the memory to the game
        WNDCLASSW wc{};
        wc.lpfnWndProc = backgroundProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"DocRecompBackground";
        RegisterClassW(&wc);
        CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"DoC Recomp", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
        waitInBackground(g_game);
        std::thread sending([] {
            DWORD code = 0;
            GetExitCodeProcess(g_game, &code);
            logs::gameEnded(code, g_runId);
        });
        waitInBackground(sending.native_handle());
        sending.join();
    }

    void openLog()
    {
        logFlush();
        ShellExecuteW(g_wnd, L"open", (g_app / L"install.log").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    // ---- Updates (stop 79) -----------------------------------------------------------------------------------------

    constexpr char kVersion[] = DOC_VERSION;
    const wchar_t *const kReleasesUrl =
        L"https://api.github.com/repos/steviebunn08-sudo/doc-recomp/releases?per_page=20";
    constexpr char kDownloadPrefix[] = "https://github.com/steviebunn08-sudo/doc-recomp/releases/download/";
    constexpr int kExitUpdating = 10;

    fs::path updatesDir() { return g_app / L"updates"; }
    fs::path lastCheckPath() { return updatesDir() / L"last-check.txt"; }

    std::wstring testReleasesUrl()
    {
        wchar_t v[1024]{};
        const DWORD n = GetEnvironmentVariableW(L"DOC_UPDATE_URL", v, DWORD(std::size(v)));
        return n && n < std::size(v) ? std::wstring(v) : std::wstring();
    }

    bool updateCheckOn()
    {
        std::istringstream in(readText(settingsPath()));
        std::string line;
        while (std::getline(in, line))
        {
            line = trim(line);
            if (line.rfind("update_check=", 0) == 0)
            {
                const std::string v = trim(line.substr(13));
                return !(v == "0" || v == "off" || v == "false" || v == "no");
            }
        }
        return true;
    }

    // The game launcher that installed this copy and updates it, or null. Quiver Launcher leaves a file in the folder;
    // RecompLauncher sets RECOMPLAUNCHER=1 for what it starts (stop 81).
    const wchar_t *managedBy()
    {
        std::error_code ec;
        if (fs::exists(g_app / L".quiver-version", ec) || fs::exists(g_app / L".quiver-setup", ec))
            return L"Quiver Launcher";
        wchar_t v[8]{};
        const DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER", v, DWORD(std::size(v)));
        return n && n < std::size(v) && std::wstring(v) == L"1" ? L"RecompLauncher" : nullptr;
    }

    // For the logs a player sends (stop 82): how this copy came. The installer leaves its uninstaller in the folder.
    std::string installKind()
    {
        std::error_code ec;
        if (const wchar_t *by = managedBy())
            return by[0] == L'Q' ? "Quiver Launcher" : "RecompLauncher";
        return fs::exists(g_app / L"unins000.exe", ec) ? "installer" : "zip";
    }

    // Once a day: the last question's time, in seconds. A clock set back asks again.
    bool checkedToday()
    {
        const long long last = std::strtoll(readText(lastCheckPath()).c_str(), nullptr, 10);
        const long long now = std::chrono::duration_cast<std::chrono::seconds>(
                                  std::chrono::system_clock::now().time_since_epoch())
                                  .count();
        return last > 0 && now >= last && now - last < 24 * 3600;
    }

    void rememberCheck()
    {
        std::error_code ec;
        fs::create_directories(updatesDir(), ec);
        writeText(lastCheckPath(), std::to_string(std::chrono::duration_cast<std::chrono::seconds>(
                                                      std::chrono::system_clock::now().time_since_epoch())
                                                      .count()) +
                                       "\r\n");
    }

    // Installers of updates already done; one may still be closing, then it goes next time.
    void removeOldInstallers()
    {
        std::error_code ec;
        std::vector<fs::path> old;
        for (const auto &e : fs::directory_iterator(updatesDir(), ec))
            if (e.path().filename() != lastCheckPath().filename())
                old.push_back(e.path());
        for (const auto &p : old)
            fs::remove(p, ec);
    }

    struct Asked
    {
        std::atomic<bool> done{false};
        bool ok = false;
        std::string error;
        update::Release release;
    };

    // Asks GitHub, waiting at most waitMs: a slow or missing connection must not hold the game back.
    bool askForRelease(update::Release &out, int waitMs, std::string &err)
    {
        rememberCheck();
        const auto asked = std::make_shared<Asked>();
        const std::wstring test = testReleasesUrl(), url = test.empty() ? kReleasesUrl : test;
        const fs::path file = updatesDir() / (L"releases-" + std::to_wstring(GetCurrentProcessId()) + L".json");
        std::thread([asked, url, file, waitMs] {
            std::error_code ec;
            if (download(url, file, [](double) {}, asked->error, waitMs))
            {
                asked->ok = update::newestRelease(readText(file), asked->release);
                if (!asked->ok)
                    asked->error = "no release with an installer was found";
            }
            fs::remove(file, ec);
            asked->done = true;
        }).detach();
        for (int t = 0; t < waitMs && !asked->done; t += 20)
            Sleep(20);
        if (!asked->done)
        {
            err = "GitHub did not answer in time";
            return false;
        }
        if (!asked->ok)
        {
            err = asked->error;
            return false;
        }
        out = asked->release;
        // Only from the port's own release page.
        if (test.empty() && out.url.rfind(kDownloadPrefix, 0) != 0)
        {
            err = "the release points to another site: " + out.url;
            return false;
        }
        return true;
    }

    bool offerUpdate(HWND owner, const update::Release &r)
    {
        const std::string notes = update::whatIsNew(r.notes, 900);
        std::wstring t = L"DoC Recomp " + wide(r.version) + L" is out. You have " + wide(kVersion) + L".\n\n";
        if (!notes.empty())
            t += L"What is new:\n" + wide(notes) + L"\n\n";
        t += L"Updating downloads ";
        t += r.size ? L"about " + std::to_wstring((r.size + (1 << 20) - 1) >> 20) + L" MB" : std::wstring(L"the new version");
        t += L" and then REBUILDS THE GAME from your disc image. That takes a few minutes and shows its progress. "
             L"Your saves, settings, texture packs and HD movies are kept.\n\nUpdate now?";
        return themed::box(owner, t, L"DoC Recomp: update", MB_YESNO | MB_ICONQUESTION) == IDYES;
    }

    fs::path updateInstaller() { return updatesDir() / wide(g_update.file); }

    // Downloads g_update's installer and checks it. Runs on the window's worker.
    bool downloadUpdate(std::string &err)
    {
        std::error_code ec;
        fs::create_directories(updatesDir(), ec);
        setStepText(L"Downloading DoC Recomp " + wide(g_update.version));
        logLine("Downloading " + g_update.url);
        const fs::path part = updateInstaller().wstring() + L".part";
        if (!download(wide(g_update.url), part, [](double f) { setFraction(f); }, err))
        {
            fs::remove(part, ec);
            return false;
        }
        setStepText(L"Checking the download");
        const std::string got = sha256File(part);
        if (got != g_update.sha256)
        {
            fs::remove(part, ec);
            err = "the download is not the published file (SHA-256 " + got + ", expected " + g_update.sha256 + ")";
            return false;
        }
        logLine("SHA-256 matches: " + got);
        fs::rename(part, updateInstaller(), ec);
        if (ec)
        {
            err = "could not store the download: " + ec.message();
            return false;
        }
        return true;
    }

    // The new setup over this folder, showing only its progress; it starts the new launcher at the end, which rebuilds
    // the game. The Steam step is left out: the shortcut points at the launcher, so it stays right.
    bool startInstaller(std::string &err)
    {
        const fs::path exe = updateInstaller();
        std::wstring cmd = quoteArg(exe.wstring()) + L" /SILENT /SUPPRESSMSGBOXES /NORESTART /UPDATED=1 "
                                                     L"/MERGETASKS=\"!steam\" /DIR=\"" +
                           g_app.wstring() + L"\" /LOG=\"" + (updatesDir() / L"last-update.log").wstring() + L"\"";
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, updatesDir().c_str(), &si, &pi))
        {
            err = "could not start the new installer (Windows error " + std::to_string(GetLastError()) + ")";
            return false;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }

    // ---- The build window ------------------------------------------------------------------------------------------

    int g_dpi = 96;
    int S(int v) { return MulDiv(v, g_dpi, 96); }

    void startWorker()
    {
        {
            std::lock_guard<std::mutex> l(g_ui.m);
            g_ui.error.clear();
            g_ui.failedId.clear();
        }
        g_cancel = false;
        g_running = true;
        g_started = std::chrono::steady_clock::now();
        ShowWindow(g_btnRetry, SW_HIDE);
        SetWindowTextW(g_btnCancel, L"Cancel");
        SendMessageW(g_bar, PBM_SETSTATE, PBST_NORMAL, 0);
        SendMessageW(g_bar, PBM_SETBARCOLOR, 0, LPARAM(kCoral));
        SetTimer(g_wnd, ID_TIMER, 1000, nullptr);
        HANDLE t = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
        if (t)
            CloseHandle(t);
    }

    void refreshUi()
    {
        g_uiPosted = false;
        std::wstring step, tail;
        int progress;
        {
            std::lock_guard<std::mutex> l(g_ui.m);
            step = g_ui.step;
            progress = g_ui.progress;
            for (const auto &t : g_ui.tail)
            {
                if (!tail.empty())
                    tail += L"\r\n";
                tail += wide(t.size() > 300 ? t.substr(0, 300) + "..." : t);
            }
        }
        SetWindowTextW(g_stepLabel, step.c_str());
        SendMessageW(g_bar, PBM_SETPOS, progress, 0);
        SetWindowTextW(g_logBox, tail.c_str());
        SendMessageW(g_logBox, EM_LINESCROLL, 0, 1000);
    }

    void updateTime()
    {
        if (g_updating)
        {
            SetWindowTextW(g_timeLabel, L"The game is rebuilt after this, a few minutes. Saves and settings are kept.");
            return;
        }
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_started).count();
        const std::wstring s = L"Time so far " + clock(t) +
                               L".  The first build takes 5 to 30 minutes, depending on the PC and the downloads.";
        SetWindowTextW(g_timeLabel, s.c_str());
    }

    bool confirmStop()
    {
        if (g_updating)
            return themed::box(g_wnd, L"Stop the update?\n\nThe game stays as it is.", L"DoC Recomp",
                               MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
        return themed::box(g_wnd,
                           L"Stop building the game?\n\nThe steps already finished are kept: the next start "
                           L"carries on from the step that was stopped.",
                           L"DoC Recomp", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
    }

    LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_UI:
            refreshUi();
            return 0;
        case WM_TIMER:
            updateTime();
            return 0;
        case WM_DONE:
        {
            g_running = false;
            KillTimer(h, ID_TIMER);
            refreshUi();
            updateTime();
            if (g_updating)
            {
                std::string err;
                {
                    std::lock_guard<std::mutex> l(g_ui.m);
                    err = g_ui.error;
                }
                if (wp == 1 && startInstaller(err))
                    g_exitCode = kExitUpdating;
                else if (!g_cancel)
                    themed::box(h,
                                L"The update did not work: " + wide(err) +
                                    L".\n\nNothing was changed; the game stays as it is. The same file is on the "
                                    L"release page:\ngithub.com/steviebunn08-sudo/doc-recomp/releases",
                                L"DoC Recomp: update", MB_ICONWARNING);
                DestroyWindow(h);
                return 0;
            }
            if (wp == 1)
            {
                const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_started).count();
                SetWindowTextW(g_stepLabel, (L"Built in " + clock(t) + L". Starting the game...").c_str());
                SendMessageW(g_bar, PBM_SETPOS, 1000, 0);
                logLine("=== Built in " + utf8(clock(t)));
                logFlush();
                UpdateWindow(h);
                if (!g_noStart && !startGame(h))
                    g_exitCode = 3;
                DestroyWindow(h);
                return 0;
            }
            std::string err, failed;
            {
                std::lock_guard<std::mutex> l(g_ui.m);
                err = g_ui.error;
                failed = g_ui.failedId;
            }
            if (g_cancel)
            {
                DestroyWindow(h);
                return 0;
            }
            logFlush();
            logs::buildFailed(failed, err); // stop 80: only if the player chose that
            SendMessageW(g_bar, PBM_SETSTATE, PBST_ERROR, 0);
            SendMessageW(g_bar, PBM_SETBARCOLOR, 0, LPARAM(kError));
            ShowWindow(g_btnRetry, SW_SHOW);
            SetWindowTextW(g_btnCancel, L"Close");
            const std::wstring m = wide(err) + L"\n\nThe full log is in\n" + (g_app / L"install.log").wstring() +
                                   (failed == "disc" ? L"\n\nRetry lets you choose the disc image again."
                                                     : L"\n\nRetry carries on from this step; the finished steps "
                                                       L"are kept.");
            themed::box(h, m.c_str(), L"DoC Recomp: the build stopped", MB_ICONERROR);
            g_exitCode = 2;
            return 0;
        }
        case WM_COMMAND:
            switch (LOWORD(wp))
            {
            case ID_LOG:
                openLog();
                return 0;
            case ID_RETRY:
            {
                std::string failed;
                {
                    std::lock_guard<std::mutex> l(g_ui.m);
                    failed = g_ui.failedId;
                }
                if (failed == "disc")
                {
                    const std::wstring iso = chooseIso(h, g_iso.wstring());
                    if (iso.empty())
                        return 0;
                    g_iso = iso;
                    writeIsoSetting(iso);
                }
                startWorker();
                return 0;
            }
            case ID_CANCEL:
                SendMessageW(h, WM_CLOSE, 0, 0);
                return 0;
            }
            break;
        case WM_CLOSE:
            if (g_running)
            {
                if (!confirmStop())
                    return 0;
                g_cancel = true;
                g_exitCode = 1;
                TerminateJobObject(g_job, 1); // the worker sees its tool end and posts WM_DONE
                EnableWindow(g_btnCancel, FALSE);
                SetWindowTextW(g_stepLabel, L"Stopping...");
                return 0;
            }
            DestroyWindow(h);
            return 0;
        case WM_CTLCOLORSTATIC:
        {
            HDC dc = HDC(wp);
            const HWND c = HWND(lp);
            if (c == g_logBox)
            {
                SetTextColor(dc, kText);
                SetBkColor(dc, kPanel);
                return LRESULT(g_panelBrush);
            }
            SetTextColor(dc, c == g_titleLabel ? kGold : c == g_hwLabel || c == g_timeLabel ? kDim : kText);
            SetBkColor(dc, kBg);
            return LRESULT(g_bgBrush);
        }
        case WM_DRAWITEM:
        {
            // The buttons, drawn like the settings window's.
            const auto &d = *reinterpret_cast<const DRAWITEMSTRUCT *>(lp);
            if (d.CtlType != ODT_BUTTON)
                break;
            RECT r = d.rcItem;
            const bool pressed = (d.itemState & ODS_SELECTED) != 0, focus = (d.itemState & ODS_FOCUS) != 0,
                       disabled = (d.itemState & ODS_DISABLED) != 0;
            HBRUSH b = CreateSolidBrush(pressed ? kPanelHi : kPanel);
            FillRect(d.hDC, &r, b);
            DeleteObject(b);
            HBRUSH f = CreateSolidBrush(focus ? kGold : kLine);
            FrameRect(d.hDC, &r, f);
            if (focus)
            {
                RECT in = r;
                InflateRect(&in, -1, -1);
                FrameRect(d.hDC, &in, f);
            }
            DeleteObject(f);
            wchar_t label[64] = L"";
            GetWindowTextW(d.hwndItem, label, int(std::size(label)));
            SelectObject(d.hDC, g_font);
            SetBkMode(d.hDC, TRANSPARENT);
            SetTextColor(d.hDC, disabled ? kDim : kText);
            DrawTextW(d.hDC, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            return TRUE;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    HWND makeChild(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int hgt, int id,
                   HFONT font)
    {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(hgt), g_wnd,
                                 HMENU(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, WPARAM(font), TRUE);
        return c;
    }

    bool createWindow(HINSTANCE inst)
    {
        g_dpi = int(GetDpiForSystem());
        NONCLIENTMETRICSW ncm{sizeof(ncm)};
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        g_font = CreateFontIndirectW(&ncm.lfMessageFont);
        LOGFONTW big = ncm.lfMessageFont;
        big.lfHeight = big.lfHeight * 4 / 3;
        big.lfWeight = FW_SEMIBOLD;
        g_bigFont = CreateFontIndirectW(&big);
        LOGFONTW mono = ncm.lfMessageFont;
        wcscpy_s(mono.lfFaceName, L"Consolas");
        g_monoFont = CreateFontIndirectW(&mono);

        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = wndProc;
        wc.hInstance = inst;
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        wc.hIconSm = wc.hIcon;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        g_bgBrush = CreateSolidBrush(kBg);
        g_panelBrush = CreateSolidBrush(kPanel);
        wc.hbrBackground = g_bgBrush;
        wc.lpszClassName = L"DocRecompLauncher";
        RegisterClassExW(&wc);

        const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT r{0, 0, S(640), S(430)};
        AdjustWindowRect(&r, style, FALSE);
        const int w = r.right - r.left, hgt = r.bottom - r.top;
        g_wnd = CreateWindowExW(0, wc.lpszClassName, g_updating ? L"DoC Recomp: update" : L"DoC Recomp: building the game", style,
                                (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - hgt) / 2, w,
                                hgt, nullptr, nullptr, inst, nullptr);
        if (!g_wnd)
            return false;
        // Dark title bar, its colour and the frame (Windows 11; older Windows keeps its own, the rest still applies).
        const BOOL dark = TRUE;
        DwmSetWindowAttribute(g_wnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
        const COLORREF caption = kBg, border = RGB(60, 22, 20), captionText = kText;
        DwmSetWindowAttribute(g_wnd, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
        DwmSetWindowAttribute(g_wnd, 34 /* DWMWA_BORDER_COLOR */, &border, sizeof(border));
        DwmSetWindowAttribute(g_wnd, 36 /* DWMWA_TEXT_COLOR */, &captionText, sizeof(captionText));
        g_titleLabel = makeChild(L"STATIC", g_updating ? L"Updating DoC Recomp" : L"Building DoC Recomp from your disc", SS_LEFT, 16, 14, 608, 26, 0,
                                 g_bigFont);
        g_hwLabel = makeChild(L"STATIC", g_hwSummary.c_str(), SS_LEFT | SS_ENDELLIPSIS, 16, 44, 608, 20, 0, g_font);
        g_stepLabel = makeChild(L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS, 16, 70, 608, 20, 0, g_font);
        g_bar = makeChild(PROGRESS_CLASSW, L"", PBS_SMOOTH, 16, 94, 608, 20, 0, g_font);
        SetWindowTheme(g_bar, L"", L""); // unthemed, so it takes the colours
        SendMessageW(g_bar, PBM_SETBARCOLOR, 0, LPARAM(kCoral));
        SendMessageW(g_bar, PBM_SETBKCOLOR, 0, LPARAM(kPanel));
        SendMessageW(g_bar, PBM_SETRANGE32, 0, 1000);
        g_timeLabel = makeChild(L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS, 16, 120, 608, 20, 0, g_font);
        g_logBox = makeChild(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, 16, 146, 608,
                             230, 0, g_monoFont);
        SetWindowTheme(g_logBox, L"DarkMode_Explorer", nullptr); // a dark scroll bar
        g_btnRetry = makeChild(L"BUTTON", L"Retry", BS_OWNERDRAW, 304, 388, 100, 28, ID_RETRY, g_font);
        ShowWindow(g_btnRetry, SW_HIDE);
        g_btnLog = makeChild(L"BUTTON", L"Open log", BS_OWNERDRAW, 414, 388, 100, 28, ID_LOG, g_font);
        g_btnCancel = makeChild(L"BUTTON", L"Cancel", BS_OWNERDRAW, 524, 388, 100, 28, ID_CANCEL, g_font);
        ShowWindow(g_wnd, SW_SHOWNORMAL);
        UpdateWindow(g_wnd);
        return true;
    }

    void openInstallLog()
    {
        std::lock_guard<std::mutex> l(g_logMx);
        if (g_log.is_open())
            return;
        g_log.open(g_app / L"install.log", std::ios::app | std::ios::binary);
        SYSTEMTIME st{};
        GetLocalTime(&st);
        char b[128];
        snprintf(b, sizeof(b), "\n##### DoC Recomp launcher %s, %04d-%02d-%02d %02d:%02d:%02d", kVersion, st.wYear,
                 st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        g_log << b << "\nFolder: " << utf8(g_app.wstring()) << "\n";
    }

    // Shows the window and runs its work until it closes; false when there is no window.
    bool runWindow(HINSTANCE inst)
    {
        if (!createWindow(inst))
            return false;
        startWorker();
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0)
        {
            if (!IsDialogMessageW(g_wnd, &m))
            {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
        }
        g_wnd = nullptr;
        return true;
    }

    // True when an update is being installed: this launcher has to close then. asked: the player pressed "Check for
    // updates", so every answer is said; else only a newer version is, and only once a day.
    bool updateFirst(HINSTANCE inst, bool asked)
    {
        removeOldInstallers();
        if (const wchar_t *by = managedBy())
        {
            if (asked)
                themed::box(nullptr,
                            (L"This copy was installed by " + std::wstring(by) + L", which also updates it.").c_str(),
                            L"DoC Recomp: update", MB_ICONINFORMATION);
            return false;
        }
        if (!asked && (!updateCheckOn() || checkedToday()))
            return false;
        std::string err;
        update::Release r;
        const bool ok = askForRelease(r, asked ? 15000 : 4000, err);
        if (!ok || update::compareVersions(r.version, kVersion) <= 0)
        {
            if (asked)
                themed::box(nullptr,
                            ok ? L"You have the newest version, " + wide(kVersion) + L"."
                               : L"Could not look for updates: " + wide(err) + L".",
                            L"DoC Recomp: update", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
            return false;
        }
        if (!offerUpdate(nullptr, r))
            return false;
        g_update = r;
        openInstallLog();
        g_updating = true;
        const bool shown = runWindow(inst);
        g_updating = false;
        logFlush();
        if (shown && g_exitCode == kExitUpdating)
            return true;
        g_exitCode = 0;
        g_cancel = false;
        return false;
    }

    // ---- Start-up --------------------------------------------------------------------------------------------------

    bool hasArg(const wchar_t *a)
    {
        int n = 0;
        LPWSTR *v = CommandLineToArgvW(GetCommandLineW(), &n);
        bool found = false;
        for (int i = 1; i < n; ++i)
            found = found || _wcsicmp(v[i], a) == 0;
        LocalFree(v);
        return found;
    }

    // The argument after a switch ("--report <file>"), or empty.
    std::wstring argAfter(const wchar_t *a)
    {
        int n = 0;
        LPWSTR *v = CommandLineToArgvW(GetCommandLineW(), &n);
        std::wstring r;
        for (int i = 1; i + 1 < n; ++i)
            if (_wcsicmp(v[i], a) == 0)
                r = v[i + 1];
        LocalFree(v);
        return r;
    }

    int hardwareCheckOnly()
    {
        std::error_code ec;
        const auto items = hw::check(g_app, !fs::exists(g_app / L"doc_recomp.exe", ec));
        const hw::Level w = hw::worst(items);
        const std::wstring head = w == hw::Level::Ok     ? L"This PC can run DoC Recomp.\n\n"
                                  : w == hw::Level::Warn ? L"This PC should run DoC Recomp, with the warnings below.\n\n"
                                                         : L"This PC cannot run DoC Recomp:\n\n";
        // --report <file>: the text into a UTF-8 file (with a BOM) instead of a message box: the installer's page.
        const std::wstring report = argAfter(L"--report");
        if (!report.empty())
        {
            std::ofstream f(fs::path(report), std::ios::binary | std::ios::trunc);
            std::string text = utf8(head + hw::report(items));
            std::string crlf;
            for (char c : text)
                crlf += c == '\n' ? std::string("\r\n") : std::string(1, c);
            f << "\xEF\xBB\xBF" << crlf;
            return int(w);
        }
        themed::box(nullptr, (head + hw::report(items)).c_str(), L"DoC Recomp: hardware check",
                    w == hw::Level::Ok ? MB_ICONINFORMATION : w == hw::Level::Warn ? MB_ICONWARNING : MB_ICONERROR);
        return int(w);
    }
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int)
{
    wchar_t self[MAX_PATH * 4]{};
    GetModuleFileNameW(nullptr, self, DWORD(std::size(self)));
    g_app = fs::path(self).parent_path();

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    logs::setUp(g_app, kVersion, installKind());
    if (hasArg(L"--check"))
        return hardwareCheckOnly();
    if (hasArg(L"--add-to-steam") || hasArg(L"--remove-from-steam"))
    {
        const bool quiet = hasArg(L"--quiet");
        std::wstring msg;
        const int r = hasArg(L"--add-to-steam") ? steam::addShortcut(fs::path(self), L"DoC Recomp", quiet, msg)
                                                : steam::removeShortcut(fs::path(self), quiet, msg);
        if (!quiet && !msg.empty())
            themed::box(nullptr, msg.c_str(), L"DoC Recomp: Steam", r == 0 ? MB_ICONINFORMATION : MB_ICONWARNING);
        return r;
    }
    if (hasArg(L"--logs"))
    {
        logs::showChoice();
        return 0;
    }
    if (hasArg(L"--run-game"))
    {
        if (!startGame(nullptr))
            return 3;
        waitForGame(nullptr);
        return 0;
    }
    g_noStart = hasArg(L"--no-start");

    // One launcher at a time per folder: a second start brings the first one's window forward.
    std::wstring mutexName = L"Local\\DocRecompLauncher-" + std::to_wstring(std::hash<std::wstring>{}(g_app.wstring()));
    HANDLE mtx = CreateMutexW(nullptr, TRUE, mutexName.c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (HWND other = FindWindowW(L"DocRecompLauncher", nullptr))
            SetForegroundWindow(other);
        return 0;
    }

    std::error_code ec;
    if (!fs::exists(g_app / L"src" / L"CMakeLists.txt", ec) && !fs::exists(g_app / L"doc_recomp.exe", ec))
    {
        themed::box(nullptr,
                    (L"This folder has neither the game nor the files to build it:\n" + g_app.wstring() +
                     L"\n\nReinstall DoC Recomp.")
                        .c_str(),
                    L"DoC Recomp", MB_ICONERROR);
        return 2;
    }
    if (hasArg(L"--check-updates"))
        return updateFirst(inst, true) ? kExitUpdating : 0;
    if (hasArg(L"--rebuild"))
        forgetSteps();
    // --after-setup: started by the installer's last page. Quiver Launcher marks its copies only when the installer has
    // closed, and it may install an older version on purpose, so no update is offered on this one start (stop 81).
    if (!g_noStart && !hasArg(L"--after-setup") && updateFirst(inst, false))
        return kExitUpdating;
    if (!g_noStart)
        logs::askFirstTime(); // before the build, so a failed build counts too

    g_iso = readIsoSetting();
    if (isBuilt())
    {
        if (!g_noStart && !startGame(nullptr))
            return 3;
        waitForGame(mtx);
        return 0;
    }

    // The first build (or the rest of one).
    openInstallLog();

    const auto items = hw::check(g_app, !fs::exists(g_app / L"build", ec));
    const hw::Level w = hw::worst(items);
    logLine("Hardware check:\n" + utf8(hw::report(items)));
    {
        int warnings = 0;
        std::wstring parts;
        for (const auto &i : items)
        {
            warnings += i.level == hw::Level::Warn;
            if (i.what == L"Processor" || i.what == L"Memory" || i.what == L"Graphics")
                parts += (parts.empty() ? L"" : L"; ") + i.found.substr(0, i.found.find(L','));
        }
        g_hwSummary = warnings ? L"Hardware check: runs, with " + std::to_wstring(warnings) +
                                     L" warning(s), see the log: " + parts
                               : L"Hardware check passed: " + parts;
    }
    logFlush();
    if (w == hw::Level::Fail)
    {
        themed::box(nullptr, (L"This PC cannot run DoC Recomp:\n\n" + hw::report(items)).c_str(),
                    L"DoC Recomp: hardware check", MB_ICONERROR);
        return 2;
    }
    if (w == hw::Level::Warn &&
        themed::box(nullptr,
                    (L"DoC Recomp should run on this PC, but note:\n\n" + hw::report(items) + L"\nBuild the game now?")
                        .c_str(),
                    L"DoC Recomp: hardware check", MB_YESNO | MB_ICONWARNING) != IDYES)
        return 1;

    if (g_iso.empty() || !fs::is_regular_file(g_iso, ec))
    {
        themed::box(nullptr,
                    L"DoC Recomp is built on this PC from your own copy of the game: the US disc of Final Fantasy VII "
                    L"Dirge of Cerberus (SLUS-21419), as an uncompressed .iso.\n\nChoose the disc image next. It is "
                    L"read where it is; nothing is copied or sent anywhere.",
                    L"DoC Recomp", MB_ICONINFORMATION);
        const std::wstring iso = chooseIso(nullptr, g_iso.wstring());
        if (iso.empty())
            return 1;
        g_iso = iso;
        writeIsoSetting(iso);
    }

    g_job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
    lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &lim, sizeof(lim));
    makeToolEnvironment();

    if (!runWindow(inst))
        return 2;
    {
        std::lock_guard<std::mutex> l(g_logMx);
        g_log.close();
    }
    CloseHandle(g_job);
    logs::waitForSending();
    if (g_game && logs::available())
        waitForGame(mtx);
    else if (mtx)
        CloseHandle(mtx);
    return g_exitCode;
}

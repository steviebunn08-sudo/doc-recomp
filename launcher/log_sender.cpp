// See log_sender.h.
#include "log_sender.h"

#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>

#include "hardware_check.h"
#include "log_mailbox.h"
#include "log_report.h"
#include "themed_box.h"

namespace fs = std::filesystem;

namespace
{
    constexpr int kTimeoutMs = 8000;       // for each part of a request
    constexpr int kSentADay = 20;          // a game that crashes at every start must not flood the mailbox
    constexpr auto kKeep = std::chrono::hours(24 * 30); // as long as the mailbox keeps them

    fs::path g_game;
    std::string g_version, g_install;
    std::thread g_sending;

    std::wstring wide(const std::string &s)
    {
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
        std::wstring w(size_t(n > 0 ? n : 0), L'\0');
        if (n > 0)
            MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
        return w;
    }
    std::string utf8(const std::wstring &w)
    {
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(size_t(n > 0 ? n : 0), '\0');
        if (n > 0)
            WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
        return s;
    }

    // The whole file, or of a long one its first 64 KB and last 2 MB.
    std::string readLog(const fs::path &p)
    {
        std::ifstream f(p, std::ios::binary | std::ios::ate);
        if (!f)
            return {};
        constexpr long long kHead = 64 * 1024, kTail = 2 * 1024 * 1024;
        const long long size = f.tellg();
        const auto part = [&f](long long from, long long n) {
            std::string s(size_t(n), '\0');
            f.seekg(from);
            f.read(s.data(), n);
            s.resize(size_t(f.gcount()));
            f.clear();
            return s;
        };
        if (size <= kHead + kTail)
            return part(0, size);
        return part(0, kHead) + "\n[log] (the middle of a long log left out)\n" + part(size - kTail, kTail);
    }

    fs::path settingsPath() { return g_game / L"settings.ini"; }

    logs::Choice readChoice()
    {
        std::istringstream in(readLog(settingsPath()));
        std::string line;
        while (std::getline(in, line))
        {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                line.pop_back();
            if (line.rfind("send_logs=", 0) == 0)
                return logs::choiceFrom(line.substr(10));
        }
        return logs::Choice::NotAsked;
    }

    // Stop 82: send_logs_wording=2: the choice was made with the words that say "errors" sends the PC lines after a
    // crash, a freeze or a forced close. Without it a player who chose "errors" was promised no PC details.
    constexpr const char *kWording = "send_logs_wording=2";
    bool toldOfStop82()
    {
        std::istringstream in(readLog(settingsPath()));
        std::string line;
        while (std::getline(in, line))
            if (line.rfind(kWording, 0) == 0)
                return true;
        return false;
    }

    void writeChoice(logs::Choice c)
    {
        std::istringstream in(readLog(settingsPath()));
        const std::string mine = std::string("send_logs=") + logs::nameOf(c) + "\r\n" + kWording;
        std::string out, line;
        bool done = false;
        while (std::getline(in, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.rfind("send_logs_wording=", 0) == 0)
                continue;
            if (line.rfind("send_logs=", 0) == 0)
            {
                if (done)
                    continue;
                line = mine;
                done = true;
            }
            out += line + "\r\n";
        }
        if (!done)
            out += mine + "\r\n";
        std::ofstream(settingsPath(), std::ios::binary | std::ios::trunc) << out;
    }

    // ---- What is in a log ------------------------------------------------------------------------------------------

    std::wstring variable(const wchar_t *name)
    {
        wchar_t v[1024]{};
        const DWORD n = GetEnvironmentVariableW(name, v, DWORD(std::size(v)));
        return n && n < std::size(v) ? std::wstring(v) : std::wstring();
    }

    std::wstring discOf(const std::string &settings)
    {
        std::istringstream in(settings);
        std::string line;
        while (std::getline(in, line))
            if (line.rfind("iso=", 0) == 0)
            {
                while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                    line.pop_back();
                return wide(line.substr(4));
            }
        return {};
    }

    logs::Private privateOf(const std::string &settings, const logs::Pc &pc)
    {
        logs::Private p;
        p.gameFolder = g_game.wstring();
        p.disc = discOf(settings);
        wchar_t s[MAX_PATH * 4]{};
        if (GetShortPathNameW(g_game.c_str(), s, DWORD(std::size(s))))
            p.folders.push_back(s);
        if (GetLongPathNameW(g_game.c_str(), s, DWORD(std::size(s))))
            p.folders.push_back(s);

        const auto name = [&p](const std::wstring &n) {
            if (n.size() < 2 || std::all_of(n.begin(), n.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; }))
                return;
            if (std::find(p.names.begin(), p.names.end(), n) == p.names.end())
                p.names.push_back(n);
        };
        wchar_t user[300]{};
        DWORD n = DWORD(std::size(user));
        if (GetUserNameW(user, &n))
            name(user);
        name(variable(L"USERNAME"));
        name(fs::path(variable(L"USERPROFILE")).filename().wstring());
        n = DWORD(std::size(user));
        if (GetComputerNameExW(ComputerNameDnsHostname, user, &n))
            name(user);
        name(variable(L"COMPUTERNAME"));
        // "Anna Miller" also as Anna and as Miller.
        for (const std::wstring &whole : std::vector<std::wstring>(p.names))
        {
            std::wstring part;
            for (wchar_t c : whole + L" ")
                if (c == L' ' || c == L'.' || c == L'-' || c == L'_')
                {
                    if (part.size() >= 3)
                        name(part);
                    part.clear();
                }
                else
                    part += c;
        }
        for (const std::string &part : {pc.processor, pc.graphics})
            if (!part.empty())
                p.parts.push_back(wide(part.substr(0, part.find(','))));
        return p;
    }

    logs::Pc thisPc()
    {
        logs::Pc pc;
        for (const hw::Item &i : hw::check(g_game, false))
        {
            if (i.what == L"Windows")
                pc.windows = utf8(i.found);
            else if (i.what == L"Processor")
                pc.processor = utf8(i.found);
            else if (i.what == L"Graphics")
                pc.graphics = utf8(i.found);
        }
        pc.install = g_install;
        // The screen the game opens on: settings.ini monitor= (\\.\DISPLAY2), or the main one. The rate only: no names.
        std::string monitor;
        std::istringstream in(readLog(settingsPath()));
        for (std::string line; std::getline(in, line);)
            if (line.rfind("monitor=", 0) == 0)
            {
                monitor = line.substr(8);
                while (!monitor.empty() && (monitor.back() == '\r' || monitor.back() == ' '))
                    monitor.pop_back();
            }
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        const std::wstring device = wide(monitor);
        bool chosen = !device.empty() && EnumDisplaySettingsW(device.c_str(), ENUM_CURRENT_SETTINGS, &mode);
        if (!chosen && !EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode))
            mode.dmDisplayFrequency = 0;
        if (mode.dmDisplayFrequency > 1)
            pc.display = std::to_string(mode.dmDisplayFrequency) + " Hz (" + (chosen ? "chosen screen" : "main screen") + ")";
        return pc;
    }

    // ---- Sending ---------------------------------------------------------------------------------------------------

    std::wstring mailbox()
    {
        const std::wstring test = variable(L"DOC_LOG_URL");
        return test.empty() ? std::wstring(kLogMailbox) : test;
    }

    // POSTs body; the answer's status, 0 when none came, or -1 when nothing left this PC (offline).
    int post(const wchar_t *path, const std::wstring &headers, const std::string &body)
    {
        const std::wstring url = mailbox() + path;
        URL_COMPONENTS u{sizeof(u)};
        wchar_t host[256]{}, where[1024]{};
        u.lpszHostName = host;
        u.dwHostNameLength = DWORD(std::size(host));
        u.lpszUrlPath = where;
        u.dwUrlPathLength = DWORD(std::size(where));
        if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u))
            return -1;
        HINTERNET s = WinHttpOpen((L"DoC-Recomp-Launcher/" + wide(g_version)).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (s)
            WinHttpSetTimeouts(s, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
        HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : nullptr;
        HINTERNET r = c ? WinHttpOpenRequest(c, L"POST", where, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                        : nullptr;
        if (r)
        {
            // Only to this address, and no cookies or sign-ins.
            DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
            WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off));
        }
        const std::wstring all = L"Content-Type: text/plain; charset=utf-8\r\n" + headers;
        DWORD status = 0, size = sizeof(status);
        const bool sent = r && WinHttpSendRequest(r, all.c_str(), DWORD(-1), LPVOID(body.data()), DWORD(body.size()),
                                                  DWORD(body.size()), 0);
        const DWORD error = GetLastError();
        if (sent && WinHttpReceiveResponse(r, nullptr))
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                &status, &size, WINHTTP_NO_HEADER_INDEX);
        for (HINTERNET h : {r, c, s})
            if (h)
                WinHttpCloseHandle(h);
        const bool offline = !sent && (error == ERROR_WINHTTP_NAME_NOT_RESOLVED || error == ERROR_WINHTTP_CANNOT_CONNECT);
        return offline ? -1 : int(status);
    }

    // sent-logs\2026-12-10_20-34-11_<code>.txt: exactly what was sent, and the code that deletes it.
    fs::path sentDir() { return g_game / L"sent-logs"; }

    std::string codeOf(const fs::path &file)
    {
        const std::string stem = utf8(file.stem().wstring());
        if (stem.size() != 19 + 1 + 32 || stem.find_first_not_of("0123456789abcdef", 20) != std::string::npos)
            return {};
        return stem.substr(20);
    }

    std::vector<fs::path> sentFiles()
    {
        std::vector<fs::path> out;
        std::error_code ec;
        for (fs::directory_iterator it(sentDir(), ec), end; !ec && it != end; it.increment(ec))
            if (!codeOf(it->path()).empty())
                out.push_back(it->path());
        return out;
    }

    void tidySentFiles()
    {
        std::error_code ec;
        for (const fs::path &f : sentFiles())
            if (const auto t = fs::last_write_time(f, ec); !ec && fs::file_time_type::clock::now() - t > kKeep)
                fs::remove(f, ec);
    }

    void send(const std::string &text)
    {
        if (text.empty() || !logs::available())
            return;
        tidySentFiles();
        SYSTEMTIME t{};
        GetLocalTime(&t);
        wchar_t stamp[32];
        swprintf(stamp, 32, L"%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        const std::vector<fs::path> sent = sentFiles();
        if (std::count_if(sent.begin(), sent.end(), [&](const fs::path &f) {
                return f.filename().wstring().compare(0, 10, stamp, 10) == 0;
            }) >= kSentADay)
            return;
        unsigned char raw[16]{};
        if (BCryptGenRandom(nullptr, raw, sizeof(raw), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
            return;
        std::wstring code;
        for (unsigned char b : raw)
        {
            code += L"0123456789abcdef"[b >> 4];
            code += L"0123456789abcdef"[b & 15];
        }
        // The copy first: without it the player could not see or delete the log.
        std::error_code ec;
        fs::create_directories(sentDir(), ec);
        const fs::path copy = sentDir() / (std::wstring(stamp) + L"_" + code + L".txt");
        {
            std::ofstream f(copy, std::ios::binary);
            f << text;
            if (!f)
                return;
        }
        const int status = post(L"/v1/log", L"X-Log-Id: " + code + L"\r\n", text);
        // No answer at all can still mean it arrived: the copy stays then, so it can be deleted.
        if (status != 0 && status != 201)
            fs::remove(copy, ec);
    }

    // ---- The window ------------------------------------------------------------------------------------------------

    using namespace themed::detail;

    enum : int { kRow0 = 200, kShow = 210, kDelete, kAbout };
    struct Row
    {
        logs::Choice choice;
        const wchar_t *title, *text;
    };
    const Row kRows[] = {
        {logs::Choice::Off, L"Do not send anything", L"Nothing leaves this PC."},
        {logs::Choice::Errors, L"Errors only", L"The port's version and the error lines, when there are any. After a crash, "
         L"a freeze or a forced close also your Windows version, processor, graphics card, screen rate and the game's "
         L"speed, and the log's last 40 lines."},
        {logs::Choice::Problems, L"Only when it goes wrong",
         L"After a crash, a freeze or a failed build: the log, the port's version and settings, your Windows version, "
         L"processor, graphics card and screen rate, and how the port was installed."},
        {logs::Choice::Always, L"After every session", L"The same, also when all went well."},
    };

    struct Window
    {
        int dpi = 96, picked = 0;
        bool done = false, ok = false;
        HFONT font = nullptr, bold = nullptr;
        HBRUSH bg = nullptr;
        std::wstring intro, footer;
        RECT introRect{}, footerRect{};
        int px(int v) const { return MulDiv(v, dpi, 96); }
    };

    std::string exampleLog(logs::Choice c)
    {
        logs::Session s;
        s.log = readLog(g_game / L"last-run.log");
        s.version = g_version;
        s.settings = readLog(settingsPath());
        s.pc = thisPc();
        return logs::sessionLog(c, s, privateOf(s.settings, s.pc), true);
    }

    void showExample(HWND h, logs::Choice c)
    {
        if (c == logs::Choice::Off)
        {
            themed::box(h, L"With this choice nothing is sent.\n\nPick one of the others to see what it would send.",
                        L"DoC Recomp: logs", MB_ICONINFORMATION);
            return;
        }
        std::error_code ec;
        fs::create_directories(sentDir(), ec);
        const fs::path file = sentDir() / L"example.txt";
        std::ofstream(file, std::ios::binary) << exampleLog(c);
        ShellExecuteW(h, L"open", L"notepad.exe", (L"\"" + file.wstring() + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
    }

    void deleteSent(HWND h)
    {
        const std::vector<fs::path> files = sentFiles();
        if (files.empty())
        {
            themed::box(h, L"No logs were sent from this PC in the last 30 days. Older ones are already deleted.",
                        L"DoC Recomp: logs", MB_ICONINFORMATION);
            return;
        }
        const std::wstring many = std::to_wstring(files.size()) + (files.size() == 1 ? L" log" : L" logs");
        if (themed::box(h, L"Delete the " + many + L" sent from this PC in the last 30 days?\n\nThey are deleted from the "
                               L"developer's mailbox and from the sent-logs folder.",
                        L"DoC Recomp: logs", MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        const HCURSOR was = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
        bool ok = true;
        for (size_t i = 0; i < files.size() && ok; i += 500)
        {
            std::string codes;
            for (size_t j = i; j < (std::min)(i + 500, files.size()); ++j)
                codes += codeOf(files[j]) + "\n";
            ok = post(L"/v1/delete", L"", codes) == 200;
            std::error_code ec;
            for (size_t j = i; ok && j < (std::min)(i + 500, files.size()); ++j)
                fs::remove(files[j], ec);
        }
        SetCursor(was);
        themed::box(h, ok ? many + L" deleted."
                          : std::wstring(L"The mailbox could not be reached, so the logs are still there. Try again later. "
                                         L"They are deleted by themselves after 30 days."),
                    L"DoC Recomp: logs", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
    }

    void drawButton(const Window &w, const DRAWITEMSTRUCT &d)
    {
        RECT r = d.rcItem;
        const int id = int(d.CtlID);
        const bool pressed = (d.itemState & ODS_SELECTED) != 0, focus = (d.itemState & ODS_FOCUS) != 0;
        const bool row = id >= kRow0 && id < kRow0 + int(std::size(kRows)), on = row && id - kRow0 == w.picked;
        HBRUSH fill = CreateSolidBrush(pressed || on ? kPanelHi : id == IDOK ? RGB(150, 46, 36) : kPanel);
        FillRect(d.hDC, &r, fill);
        DeleteObject(fill);
        HBRUSH line = CreateSolidBrush(focus ? kGold : on ? kCoral : kLine);
        FrameRect(d.hDC, &r, line);
        if (focus)
        {
            InflateRect(&r, -1, -1);
            FrameRect(d.hDC, &r, line);
        }
        DeleteObject(line);
        SetBkMode(d.hDC, TRANSPARENT);
        SetTextColor(d.hDC, kText);
        SelectObject(d.hDC, w.font);
        if (!row)
        {
            wchar_t label[64] = L"";
            GetWindowTextW(d.hwndItem, label, 64);
            r = d.rcItem;
            DrawTextW(d.hDC, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            return;
        }
        // A round mark, the choice, and what it sends.
        const int size = w.px(16), left = d.rcItem.left + w.px(14), top = d.rcItem.top + w.px(11);
        HGDIOBJ pen = SelectObject(d.hDC, CreatePen(PS_SOLID, w.px(2), on ? kCoral : kLine));
        HGDIOBJ brush = SelectObject(d.hDC, GetStockObject(NULL_BRUSH));
        Ellipse(d.hDC, left, top, left + size, top + size);
        if (on)
        {
            HBRUSH dot = CreateSolidBrush(kCoral);
            SelectObject(d.hDC, dot);
            const int in = w.px(4);
            Ellipse(d.hDC, left + in, top + in, left + size - in, top + size - in);
            SelectObject(d.hDC, GetStockObject(NULL_BRUSH));
            DeleteObject(dot);
        }
        DeleteObject(SelectObject(d.hDC, pen));
        SelectObject(d.hDC, brush);
        RECT t{left + size + w.px(12), d.rcItem.top + w.px(8), d.rcItem.right - w.px(10), d.rcItem.top + w.px(28)};
        SelectObject(d.hDC, w.bold);
        DrawTextW(d.hDC, kRows[id - kRow0].title, -1, &t, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(d.hDC, w.font);
        SetTextColor(d.hDC, RGB(190, 174, 166));
        t.top = t.bottom;
        t.bottom = d.rcItem.bottom - w.px(4);
        DrawTextW(d.hDC, kRows[id - kRow0].text, -1, &t, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    }

    LRESULT CALLBACK windowProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
    {
        Window *w = reinterpret_cast<Window *>(GetWindowLongPtrW(h, GWLP_USERDATA));
        switch (msg)
        {
        case WM_NCCREATE:
            SetWindowLongPtrW(h, GWLP_USERDATA, LONG_PTR(reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams));
            break;
        case WM_ERASEBKGND:
        {
            RECT r;
            GetClientRect(h, &r);
            FillRect(HDC(wp), &r, w->bg);
            return 1;
        }
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, kText);
            SelectObject(dc, w->font);
            DrawTextW(dc, w->intro.c_str(), -1, &w->introRect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
            SetTextColor(dc, RGB(190, 174, 166));
            DrawTextW(dc, w->footer.c_str(), -1, &w->footerRect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_DRAWITEM:
            drawButton(*w, *reinterpret_cast<const DRAWITEMSTRUCT *>(lp));
            return TRUE;
        case WM_COMMAND:
        {
            const int id = LOWORD(wp);
            if (id >= kRow0 && id < kRow0 + int(std::size(kRows)))
            {
                w->picked = id - kRow0;
                for (int i = 0; i < int(std::size(kRows)); ++i)
                    InvalidateRect(GetDlgItem(h, kRow0 + i), nullptr, TRUE);
            }
            else if (id == kShow)
                showExample(h, kRows[w->picked].choice);
            else if (id == kDelete)
                deleteSent(h);
            else if (id == kAbout)
                ShellExecuteW(h, L"open", L"https://github.com/steviebunn08-sudo/doc-recomp/blob/main/docs/privacy.md", nullptr,
                              nullptr, SW_SHOWNORMAL);
            else if (id == IDOK || id == IDCANCEL)
            {
                w->ok = id == IDOK;
                w->done = true;
            }
            return 0;
        }
        case WM_CLOSE:
            w->done = true;
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }

    // The choice picked, or NotAsked when the window was closed without OK.
    logs::Choice runWindow(logs::Choice now, bool first)
    {
        Window w;
        HDC screen = GetDC(nullptr);
        w.dpi = GetDeviceCaps(screen, LOGPIXELSY);
        NONCLIENTMETRICSW ncm{sizeof(ncm)};
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        w.font = CreateFontIndirectW(&ncm.lfMessageFont);
        ncm.lfMessageFont.lfWeight = FW_SEMIBOLD;
        w.bold = CreateFontIndirectW(&ncm.lfMessageFont);
        w.bg = CreateSolidBrush(kBg);
        for (int i = 0; i < int(std::size(kRows)); ++i)
            if (kRows[i].choice == now)
                w.picked = i;
        w.intro = first ? L"Help to fix DoC Recomp?\n\nWhen something goes wrong, a log tells the developer what happened. "
                          L"If you want, the launcher can send it by itself over the internet. Nothing is sent unless "
                          L"you choose it here."
                        : L"What the launcher may send to the developer, by itself over the internet:";
        w.footer = L"Never sent: your user name, folder names, saves, pictures, or anything of the game. Only the developer can "
                   L"read the logs, and they are deleted after 30 days. You can change this at any time, in the settings "
                   L"window (Logs) or in the game (Insert > Report).";
        const int pad = w.px(20), width = w.px(560), rowH = w.px(54), gap = w.px(8), bh = w.px(32);
        HGDIOBJ old = SelectObject(screen, w.font);
        const auto measure = [&](const std::wstring &t, int top) {
            RECT r{pad, top, pad + width, top};
            DrawTextW(screen, t.c_str(), -1, &r, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
            r.right = pad + width;
            return r;
        };
        w.introRect = measure(w.intro, pad);
        const int rows = w.introRect.bottom + w.px(14);
        std::vector<int> heights;
        int y = rows;
        for (const Row &r : kRows)
        {
            RECT t{0, 0, width - w.px(14 + 16 + 12 + 10), 0};
            DrawTextW(screen, r.text, -1, &t, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
            heights.push_back((std::max)(rowH, int(t.bottom) + w.px(28 + 9)));
            y += heights.back() + gap;
        }
        w.footerRect = measure(w.footer, y + w.px(6));
        SelectObject(screen, old);
        ReleaseDC(nullptr, screen);
        const int buttons = w.footerRect.bottom + w.px(16), clientH = buttons + bh + pad;

        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = windowProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(1));
        wc.lpszClassName = L"DocRecompLogs";
        RegisterClassExW(&wc);
        const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
        RECT wr{0, 0, width + 2 * pad, clientH}, area{};
        AdjustWindowRectEx(&wr, style, FALSE, 0);
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
        const int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
        HWND h = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"DoC Recomp: logs", style,
                                 area.left + (area.right - area.left - ww) / 2,
                                 (std::max)(int(area.top), int(area.top + (area.bottom - area.top - wh) / 2)), ww, wh, nullptr,
                                 nullptr, wc.hInstance, &w);
        if (h)
        {
            darkFrame(h);
            const auto button = [&](int id, const wchar_t *text, int x, int top, int bw, int hgt) {
                HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, x, top, bw,
                                         hgt, h, HMENU(INT_PTR(id)), wc.hInstance, nullptr);
                SendMessageW(b, WM_SETFONT, WPARAM(w.font), TRUE);
                return b;
            };
            y = rows;
            for (int i = 0; i < int(std::size(kRows)); ++i)
            {
                // The words are the button's name too, for screen readers.
                button(kRow0 + i, (std::wstring(kRows[i].title) + L". " + kRows[i].text).c_str(), pad, y, width, heights[size_t(i)]);
                y += heights[size_t(i)] + gap;
            }
            int x = pad;
            button(kShow, L"Show what is sent", x, buttons, w.px(136), bh);
            x += w.px(136) + gap;
            if (!first)
            {
                button(kDelete, L"Delete the logs I sent", x, buttons, w.px(160), bh);
                x += w.px(160) + gap;
            }
            button(kAbout, L"Privacy", x, buttons, w.px(80), bh);
            button(IDOK, L"OK", pad + width - w.px(90), buttons, w.px(90), bh);
            ShowWindow(h, SW_SHOW);
            SetForegroundWindow(h);
            SetFocus(GetDlgItem(h, kRow0 + w.picked));
            MSG m;
            while (!w.done && GetMessageW(&m, nullptr, 0, 0) > 0)
            {
                // Enter presses the button in hand (IsDialogMessage would press OK whatever is in hand); on a choice it
                // picks that one and then OK.
                if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && IsChild(h, m.hwnd))
                {
                    const int id = GetDlgCtrlID(m.hwnd);
                    SendMessageW(h, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), 0);
                    if (id >= kRow0 && id < kShow)
                        SendMessageW(h, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), 0);
                    continue;
                }
                if (!IsDialogMessageW(h, &m)) // Tab, arrows, Space, Esc
                {
                    TranslateMessage(&m);
                    DispatchMessageW(&m);
                }
            }
            DestroyWindow(h);
        }
        DeleteObject(w.font);
        DeleteObject(w.bold);
        DeleteObject(w.bg);
        return w.ok ? kRows[w.picked].choice : logs::Choice::NotAsked;
    }
}

namespace logs
{
    void setUp(const fs::path &gameFolder, const char *version, const std::string &install)
    {
        g_game = gameFolder;
        g_version = version;
        g_install = install;
    }

    bool available() { return !mailbox().empty(); }

    void askFirstTime()
    {
        if (!available() || readChoice() != Choice::NotAsked)
            return;
        const Choice c = ::runWindow(Choice::Off, true);
        writeChoice(c == Choice::NotAsked ? Choice::Off : c);
    }

    void showChoice()
    {
        if (!available())
            return;
        const Choice now = readChoice(), c = ::runWindow(now == Choice::NotAsked ? Choice::Off : now, false);
        if (c != Choice::NotAsked && (c != now || !toldOfStop82())) // OK on the new words counts as a choice
            writeChoice(c);
    }

    void gameEnded(unsigned long exitCode, const std::string &runId)
    {
        if (!available())
            return;
        const Choice c = readChoice();
        if (c == Choice::NotAsked || c == Choice::Off)
            return;
        Session s;
        s.exitCode = exitCode;
        s.version = g_version;
        // A game started again from its own menu may have put this run's log aside already.
        for (const wchar_t *name : {L"last-run.log", L"last-run.prev.log"})
        {
            const std::string log = readLog(g_game / name);
            if (log.substr(0, log.find('\n')).find("(run " + runId + ")") == std::string::npos)
                continue;
            s.log = log;
            break;
        }
        if (s.log.empty() && exitCode == 0)
            return;
        s.settings = readLog(settingsPath());
        s.pc = thisPc();
        s.errorsAsBefore = !toldOfStop82();
        send(sessionLog(c, s, privateOf(s.settings, s.pc)));
    }

    void buildFailed(const std::string &step, const std::string &error)
    {
        if (!available())
            return;
        const Choice c = readChoice();
        if (c == Choice::NotAsked || c == Choice::Off)
            return;
        waitForSending();
        const std::string log = readLog(g_game / L"install.log");
        g_sending = std::thread([c, step, error, log] {
            const Pc pc = thisPc();
            send(buildLog(c, step, error, log, g_version, pc, privateOf(readLog(settingsPath()), pc)));
        });
    }

    void waitForSending()
    {
        if (g_sending.joinable())
            g_sending.join();
    }
}

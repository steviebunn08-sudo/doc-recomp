// See log_report.h.
#include "log_report.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>

namespace
{
    constexpr size_t kMaxText = 200 * 1024; // the mailbox takes 256 KB
    constexpr size_t kMaxLine = 400;
    constexpr size_t kTail = 40; // the log's last lines an "errors" log keeps after a crash, a freeze or a forced close

    std::string encode(const std::wstring &w, UINT codePage)
    {
        if (w.empty())
            return {};
        const int n = WideCharToMultiByte(codePage, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(size_t(n > 0 ? n : 0), '\0');
        if (n > 0)
            WideCharToMultiByte(codePage, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
        return s;
    }

    // The logs are written by several libraries: most in UTF-8, some in the ANSI code page.
    std::vector<std::string> encodings(const std::wstring &w)
    {
        std::vector<std::string> out{encode(w, CP_UTF8)};
        if (const std::string a = encode(w, CP_ACP); a != out[0])
            out.push_back(a);
        return out;
    }

    std::string lower(std::string s)
    {
        for (char &c : s)
            if (c >= 'A' && c <= 'Z')
                c = char(c + 32);
        return s;
    }

    bool isWordChar(char c) // bytes of letters beyond ASCII count too
    {
        return std::isalnum(static_cast<unsigned char>(c)) || (static_cast<unsigned char>(c) & 0x80) || c == '_';
    }
    bool isSlash(char c) { return c == '\\' || c == '/'; }

    std::vector<std::string> linesOf(const std::string &text)
    {
        std::vector<std::string> out;
        std::string line;
        for (char c : text)
        {
            if (c == '\n')
            {
                out.push_back(line);
                line.clear();
            }
            else if (c != '\r')
                line += c;
        }
        if (!line.empty())
            out.push_back(line);
        return out;
    }

    bool has(const std::string &s, const char *what) { return s.find(what) != std::string::npos; }
    bool starts(const std::string &s, const char *with) { return s.rfind(with, 0) == 0; }

    // `name` wherever it stands whole (not inside a longer word), any case.
    void replaceWord(std::string &text, const std::string &name, const char *with)
    {
        if (name.empty())
            return;
        const std::string low = lower(text), want = lower(name);
        std::string out;
        size_t at = 0;
        for (size_t hit = low.find(want); hit != std::string::npos; hit = low.find(want, hit + 1))
        {
            const size_t end = hit + want.size();
            if (hit < at || (hit > 0 && isWordChar(text[hit - 1])) || (end < text.size() && isWordChar(text[end])))
                continue;
            out.append(text, at, hit - at);
            out += with;
            at = end;
        }
        out.append(text, at);
        text.swap(out);
    }

    // `path` with either slash, or doubled ones; only where the path or a file name ends there, so "C:\Games\DoC" does not
    // match in "C:\Games\DoC of Anna".
    void replacePath(std::string &text, std::string path, const char *with)
    {
        while (!path.empty() && isSlash(path.back()))
            path.pop_back();
        if (path.size() < 4) // a whole drive: what is on it goes as any other folder
            return;
        const std::string want = lower(path);
        std::string out;
        size_t i = 0;
        while (i < text.size())
        {
            size_t t = i, w = 0;
            while (w < want.size() && t < text.size())
            {
                if (isSlash(want[w]) && isSlash(text[t]))
                {
                    ++w;
                    ++t;
                    while (w < want.size() && isSlash(want[w]))
                        ++w;
                    while (t < text.size() && isSlash(text[t]))
                        ++t;
                }
                else if (want[w] == (text[t] >= 'A' && text[t] <= 'Z' ? char(text[t] + 32) : text[t]))
                {
                    ++w;
                    ++t;
                }
                else
                    break;
            }
            if (w == want.size() && (t == text.size() || isSlash(text[t]) || std::strchr("\"\n\r:>|", text[t])))
            {
                out += with;
                i = t;
            }
            else
                out += text[i++];
        }
        text.swap(out);
    }

    // Every path that is left: from its drive letter or \\server to a character no Windows file name can have. That can
    // take more than the path out of a line, never less.
    std::string withoutPaths(const std::string &text)
    {
        std::string out;
        size_t i = 0;
        while (i < text.size())
        {
            const char before = i ? text[i - 1] : '\n';
            const char c = text[i], d = i + 1 < text.size() ? text[i + 1] : '\0', e = i + 2 < text.size() ? text[i + 2] : '\0';
            size_t from = 0; // where the search for the end starts; 0: no path here
            if (std::isalpha(static_cast<unsigned char>(c)) && d == ':' && isSlash(e) && !isWordChar(before))
                from = i + 2;
            else if (isSlash(c) && d == c && !isSlash(before) && before != ':' && e != '.' && e != '?' && isWordChar(e))
                from = i + 2; // \\server\share; \\.\DISPLAY1 stays
            else if (isSlash(c))
            {
                size_t s = i;
                while (s < text.size() && isSlash(text[s]))
                    ++s;
                for (const char *home : {"users", "home", "documents and settings"})
                {
                    const size_t n = std::strlen(home);
                    if (lower(text.substr(s, n)) == home && s + n < text.size() && isSlash(text[s + n]))
                        from = s + n;
                }
            }
            if (!from)
            {
                out += c;
                ++i;
                continue;
            }
            out += "<folder>";
            i = from;
            while (i < text.size() && static_cast<unsigned char>(text[i]) >= 32 && !std::strchr("\"<>|*?:", text[i]))
                ++i;
        }
        return out;
    }

    // Valid UTF-8 without control characters (colour codes, ANSI bytes become ?).
    std::string plainUtf8(const std::string &text)
    {
        std::string out;
        for (size_t i = 0; i < text.size();)
        {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            const int n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
            if (n == 1)
            {
                if (c >= 32 || c == '\n' || c == '\t')
                    out += char(c);
                ++i;
                continue;
            }
            if (n && i + size_t(n) <= text.size() &&
                MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data() + i, n, nullptr, 0) > 0)
            {
                out.append(text, i, size_t(n));
                i += size_t(n);
                continue;
            }
            out += '?';
            ++i;
        }
        return out;
    }

    std::string cut(std::string line)
    {
        if (line.size() > kMaxLine)
        {
            size_t n = kMaxLine;
            while (n > 0 && (static_cast<unsigned char>(line[n]) & 0xC0) == 0x80)
                --n;
            line.resize(n);
            line += "...";
        }
        return line;
    }

    // The same line over and over (numbers aside) only a few times; the last lines always.
    std::vector<std::string> fewer(const std::vector<std::string> &lines)
    {
        constexpr int kKeep = 8;
        constexpr size_t kLast = 250;
        std::map<std::string, int> seen;
        std::vector<std::string> out;
        size_t skipped = 0;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            std::string key;
            bool digit = false;
            for (char c : lines[i])
            {
                const bool d = std::isxdigit(static_cast<unsigned char>(c)) != 0;
                if (!d || !digit)
                    key += d ? '#' : c;
                digit = d;
            }
            const bool last = i + kLast >= lines.size();
            if (++seen[key] > kKeep && !last)
            {
                ++skipped;
                continue;
            }
            if (skipped)
                out.push_back("(" + std::to_string(skipped) + " lines like ones above left out)");
            skipped = 0;
            out.push_back(lines[i]);
        }
        return out;
    }

    std::string join(const std::vector<std::string> &lines)
    {
        std::string out;
        for (const std::string &l : lines)
            out += cut(l) + "\n";
        return out;
    }

    // At most n characters: the start and, mostly, the end.
    std::string shorten(const std::string &text, size_t n)
    {
        if (text.size() <= n)
            return text;
        const size_t head = text.rfind('\n', n / 5), tail = text.find('\n', text.size() - (n - n / 5));
        return text.substr(0, head == std::string::npos ? 0 : head + 1) + "(" +
               std::to_string((text.size() - n) / 1024 + 1) + " KB left out)\n" +
               text.substr(tail == std::string::npos ? text.size() : tail + 1);
    }

    // last-run.log without what the game itself printed (its text can go over several lines) and our own run number.
    std::vector<std::string> sessionLines(const std::string &log)
    {
        std::vector<std::string> out;
        bool game = false;
        for (std::string &l : linesOf(log))
        {
            if (has(l, "Kprintf]"))
            {
                game = true;
                continue;
            }
            if (game && !starts(l, "["))
                continue;
            game = false;
            if (starts(l, "[log] "))
                if (const size_t run = l.find(" (run "); run != std::string::npos)
                    l.resize(run);
            if (l.empty() && (out.empty() || out.back().empty()))
                continue;
            out.push_back(std::move(l));
        }
        return out;
    }

    bool isError(const std::string &line)
    {
        const std::string l = lower(line);
        if (has(l, "no error") || has(l, "errors: 0") || has(l, "failures: 0") || has(l, " 0 errors"))
            return false;
        for (const char *w : {"error", "fail", "fatal", "exception", "[crash]", "[terminate]", "could not", "device lost",
                              "device removed", "out of memory"})
            if (has(l, w))
                return true;
        return false;
    }

    // The [stall] lines that say the game stood still: from the last "still" on, unless it went on afterwards.
    size_t openStall(const std::vector<std::string> &lines)
    {
        size_t at = std::string::npos, begin = std::string::npos;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            if (starts(lines[i], "[stall] no runnable"))
                begin = begin == std::string::npos ? i : begin;
            if (starts(lines[i], "[stall] frozen"))
                at = begin == std::string::npos ? i : begin;
            if (starts(lines[i], "[stall] over"))
                at = begin = std::string::npos;
        }
        return at;
    }

    // "Errors only": a crash line names the files it went through. The port's and those every Windows has stay, others
    // would say what is on the PC.
    std::string withoutOtherFiles(const std::string &line)
    {
        if (!starts(line, "[crash]"))
            return line;
        static const char *const known[] = {"doc_recomp.exe", "pcsx2gs.dll", "kzbridge.dll", "ntdll.dll", "kernel32.dll",
                                            "kernelbase.dll", "ucrtbase.dll", "msvcrt.dll", "user32.dll", "gdi32.dll", "win32u.dll",
                                            "d3d11.dll", "dxgi.dll", "xaudio2_9.dll", "msvcp140.dll", "vcruntime140.dll",
                                            "avcodec-61.dll", "avformat-61.dll", "avutil-59.dll", "swresample-5.dll", "swscale-8.dll"};
        const size_t plus = line.find("+0x");
        if (plus == std::string::npos)
            return line;
        size_t from = line.rfind("  ", plus); // two spaces before the file: crash_note.cpp
        from = from == std::string::npos ? line.rfind(' ', plus) : from + 1;
        if (from == std::string::npos)
            return line;
        const std::string file = lower(line.substr(from + 1, plus - from - 1));
        for (const char *k : known)
            if (file == k)
                return line;
        return line.substr(0, from + 1) + "(another file)" + line.substr(plus);
    }

    std::string settingsOf(const std::string &ini)
    {
        std::string out;
        for (const std::string &l : linesOf(ini))
        {
            const size_t eq = l.find('=');
            if (l.empty() || l[0] == '#' || l[0] == ';' || l[0] == '[' || eq == std::string::npos)
                continue;
            const std::string k = l.substr(0, eq);
            if (k == "pad_game_tables" || l.size() > 120) // the game's own table
                continue;
            if (k == "iso" || k == "textures" || k == "upscaler" || k == "monitor")
                out += k + (eq + 1 == l.size() ? "=\n" : l.substr(eq + 1) == "none" ? "=none\n" : "=(chosen)\n");
            else
                out += l + "\n";
        }
        return out;
    }

    std::string head(const std::string &kind, const std::string &version, logs::Choice c)
    {
        return "DoC Recomp log 1\nkind: " + kind + "\nversion: " + (version.empty() ? "developer build" : version) +
               "\nchosen: " + logs::nameOf(c) + "\n";
    }

    std::string pcLines(const logs::Pc &pc)
    {
        std::string out = "windows: " + pc.windows + "\nprocessor: " + pc.processor + "\ngraphics: " + pc.graphics + "\n";
        if (!pc.display.empty())
            out += "display: " + pc.display + "\n";
        if (!pc.install.empty())
            out += "install: " + pc.install + "\n";
        return out;
    }

    // Stop 82: the runtime's "[fields] minute 3: 59.9 fields/s, slowest second 41" lines in one: how many of the 60
    // fields a second this PC showed.
    std::string fieldsLine(const std::vector<std::string> &lines)
    {
        int minutes = 0;
        double sum = 0, worstMinute = 1e9, slowest = 1e9;
        for (const std::string &l : lines)
        {
            unsigned n = 0;
            double rate = 0, second = 0;
            if (!starts(l, "[fields] minute ") ||
                std::sscanf(l.c_str(), "[fields] minute %u: %lf fields/s, slowest second %lf", &n, &rate, &second) != 3)
                continue;
            ++minutes;
            sum += rate;
            worstMinute = std::min(worstMinute, rate);
            slowest = std::min(slowest, second);
        }
        if (!minutes)
            return "fields per second: (no full minute logged)\n";
        char out[160];
        std::snprintf(out, sizeof(out), "fields per second: %.1f on average over %d minute%s, worst minute %.1f, slowest second %.0f\n",
                      sum / minutes, minutes, minutes == 1 ? "" : "s", worstMinute, slowest);
        return out;
    }

    std::string withoutParts(std::string text, const logs::Private &p)
    {
        for (const std::wstring &part : p.parts)
            for (const std::string &e : encodings(part))
                replaceWord(text, e, "(this PC's)");
        return text;
    }

    // first: our own words, which the mailbox reads, so a player called "Doc" does not change them.
    std::string finish(const std::string &first, const std::string &text, const logs::Private &p)
    {
        return first + shorten(plainUtf8(logs::clean(text, p)), kMaxText);
    }
}

namespace logs
{
    Choice choiceFrom(const std::string &name)
    {
        return name == "off" ? Choice::Off : name == "errors" ? Choice::Errors : name == "problems" ? Choice::Problems
             : name == "always" ? Choice::Always : Choice::NotAsked;
    }

    const char *nameOf(Choice c)
    {
        switch (c)
        {
        case Choice::Off: return "off";
        case Choice::Errors: return "errors";
        case Choice::Problems: return "problems";
        case Choice::Always: return "always";
        default: return "";
        }
    }

    std::string clean(const std::string &text, const Private &p)
    {
        std::string out = text;
        for (const std::string &e : encodings(p.disc))
            replacePath(out, e, "<disc image>");
        std::vector<std::wstring> game{p.gameFolder};
        game.insert(game.end(), p.folders.begin(), p.folders.end());
        for (const std::wstring &g : game)
            for (const std::string &e : encodings(g))
                replacePath(out, e, "<game folder>");
        // Windows' own folder says nothing about the player, and taken as <folder> it swallowed what followed it on a
        // command line ("> C:\Windows\system32\tar.exe -xf ..." lost its -xf).
        wchar_t windows[MAX_PATH]{};
        if (GetWindowsDirectoryW(windows, MAX_PATH))
            for (const std::string &e : encodings(windows))
                replacePath(out, e, "<windows>");
        out = withoutPaths(out);
        std::vector<std::wstring> names = p.names; // "Anna-PC" before "Anna"
        std::sort(names.begin(), names.end(), [](const std::wstring &a, const std::wstring &b) { return a.size() > b.size(); });
        for (const std::wstring &n : names)
            for (const std::string &e : encodings(n))
                replaceWord(out, e, "<name>");
        return out;
    }

    std::string kindOf(const std::string &log, unsigned long exitCode)
    {
        const std::vector<std::string> lines = linesOf(log);
        bool crash = false, quit = false;
        for (const std::string &l : lines)
        {
            crash = crash || starts(l, "[crash]") || starts(l, "[terminate]");
            quit = quit || starts(l, "[launcher] quit");
        }
        if (quit)
            return {};
        // 0xCFFFFFFF: Windows closed it because it did not answer. 0xC000013A, 0x40010004: Windows is shutting down.
        if (exitCode == 0xCFFFFFFFul || openStall(lines) != std::string::npos)
            return "freeze";
        if (exitCode == 0xC000013Aul || exitCode == 0x40010004ul)
            return "session";
        if (crash || exitCode >= 0xC0000000ul)
            return "crash";
        if (exitCode == 0)
            return "session";
        for (const std::string &l : lines)
            if (starts(l, "[main] fatal") || starts(l, "Could not") || starts(l, "Failed to"))
                return "error";
        return "closed by force"; // the Task Manager, mostly because it hung
    }

    std::string sessionLog(Choice c, const Session &s, const Private &p, bool example)
    {
        if (c != Choice::Errors && c != Choice::Problems && c != Choice::Always)
            return {};
        std::string kind = kindOf(s.log, s.exitCode);
        if (kind.empty() && !example)
            return {};
        const bool wrong = kind != "session" && !kind.empty();
        if (example)
            kind = "example";
        char code[40];
        std::snprintf(code, sizeof(code), s.exitCode > 0xFFFFul ? "ended with: 0x%08lX\n" : "ended with: %lu\n", s.exitCode);
        const std::vector<std::string> lines = sessionLines(s.log);
        const std::string first = head(kind, s.version, c) + code;
        if (c == Choice::Errors)
        {
            std::vector<std::string> errors;
            const size_t stall = openStall(lines);
            for (size_t i = 0; i < lines.size(); ++i)
                if (isError(lines[i]) || (i >= stall && starts(lines[i], "[stall]")))
                    errors.push_back(withoutOtherFiles(lines[i]));
            if (!wrong && errors.empty() && !example)
                return {};
            std::string text = "\n== Error lines ==\n" + (errors.empty() ? std::string("(none)\n") : join(fewer(errors)));
            // Stop 82: a crash, a freeze or a forced close with "errors" chosen also says on what PC and how it ended:
            // two "closed by force" logs said nothing else. Other programs' files still go.
            if ((wrong || example) && !s.errorsAsBefore)
            {
                std::vector<std::string> tail;
                for (size_t i = lines.size() > kTail ? lines.size() - kTail : 0; i < lines.size(); ++i)
                    tail.push_back(withoutOtherFiles(lines[i]));
                return finish(first, pcLines(s.pc) + fieldsLine(lines) + text + "\n== Last lines of the log ==\n" +
                                         (tail.empty() ? std::string("(no log)\n") : join(tail)), p);
            }
            return finish(first, withoutParts(text, p), p);
        }
        if (c == Choice::Problems && !wrong && !example)
            return {};
        const std::string text = pcLines(s.pc) + fieldsLine(lines) + "\n== Settings (settings.ini when the game ended; the log's [display] lines are what it started with) ==\n" + settingsOf(s.settings) + "\n== Log ==\n" +
                (lines.empty() ? std::string("(no log)\n") : join(fewer(lines)));
        return finish(first, text, p);
    }

    std::string buildLog(Choice c, const std::string &step, const std::string &error, const std::string &log,
                         const std::string &version, const Pc &pc, const Private &p)
    {
        if (c != Choice::Errors && c != Choice::Problems && c != Choice::Always)
            return {};
        const size_t last = log.rfind("##### DoC Recomp launcher");
        std::vector<std::string> keep;
        for (const std::string &l : linesOf(last == std::string::npos ? log : log.substr(last)))
        {
            // The compiler quotes the code it stopped at ("  68 |   switch (x)"): it can be the recompiled game's.
            const size_t t = l.find_first_not_of(" 0123456789");
            if (t != std::string::npos && l[t] == '|')
                continue;
            // The hardware check's other lines: more about the PC than the player was told.
            if (l.empty() || has(l, " Memory: ") || has(l, " Free space: ") || has(l, "warning:") || has(l, "note:") || starts(l, "In file included") || starts(l, "  ") ||
                (starts(l, "[") && has(l, "/") && has(l, "] Building")))
                continue;
            if (c != Choice::Errors || isError(l))
                keep.push_back(l);
        }
        std::string text = "step: " + step + "\nerror: " + cut(error) + "\n";
        if (c == Choice::Errors)
            text = withoutParts(text + "\n== Error lines ==\n" + join(fewer(keep)), p);
        else
            text += pcLines(pc) + "\n== Log of the build ==\n" + join(fewer(keep));
        return finish(head("build failed", version, c), text, p);
    }
}

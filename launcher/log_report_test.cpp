// Checks of log_report.cpp: built with the launcher (target log_report_test), run by hand. Prints what is wrong;
// exit code 0: all right. With two arguments it cleans a real log instead: log_report_test <last-run.log> <install folder>
#include <windows.h>

#include "log_report.h"

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace logs;

static int g_bad = 0;
#define CHECK(x) do { if (!(x)) { ++g_bad; std::printf("line %d: %s\n", __LINE__, #x); } } while (0)
static bool has(const std::string &s, const std::string &w) { return s.find(w) != std::string::npos; }

static Private anna()
{
    Private p;
    p.gameFolder = L"C:\\Users\\Anna M\u00FCller\\AppData\\Local\\Programs\\DoC Recomp";
    p.folders = {L"C:\\Users\\ANNAM~1\\AppData\\Local\\Programs\\DOCREC~1"};
    p.disc = L"D:\\Anna's games\\Dirge (USA).iso";
    p.names = {L"Anna M\u00FCller", L"Anna", L"M\u00FCller", L"ANNA-PC"};
    p.parts = {L"NVIDIA GeForce RTX 4070 SUPER"};
    return p;
}

static std::string cleaned(const std::string &s) { return clean(s, anna()); }

int main(int argc, char **argv)
{
    if (argc == 3)
    {
        std::ifstream f(argv[1], std::ios::binary);
        std::ostringstream ss;
        ss << f.rdbuf();
        Private p;
        p.gameFolder.assign(argv[2], argv[2] + std::string(argv[2]).size());
        Session s;
        s.log = ss.str();
        std::fputs(sessionLog(Choice::Always, s, p, true).c_str(), stdout);
        return 0;
    }

    // Folders and names.
    CHECK(cleaned("dir=C:\\Users\\Anna M\xC3\xBCller\\AppData\\Local\\Programs\\DoC Recomp\\textures;x=1") == "dir=<game folder>\\textures;x=1");
    CHECK(cleaned("c:/users/anna m\xC3\xBCller/appdata/local/programs/doc recomp/a.cpp:3:1: error: no") == "<game folder>/a.cpp:3:1: error: no");
    CHECK(cleaned("\"C:\\\\Users\\\\Anna M\xC3\xBCller\\\\AppData\\\\Local\\\\Programs\\\\DoC Recomp\\\\x\"") .rfind("\"<game folder>", 0) == 0);
    CHECK(!has(cleaned("C:\\Users\\Anna M\xFCller\\AppData\\Local\\Programs\\DoC Recomp\\x"), "Anna")); // ANSI
    CHECK(!has(cleaned("C:\\Users\\Anna M\xC3\xBCller\\AppData\\Local\\Programs\\DoC Recomp of Anna\\x"), "Recomp"));
    CHECK(cleaned("C:\\Users\\ANNAM~1\\AppData\\Local\\Programs\\DOCREC~1\\a.exe ok") == "<game folder>\\a.exe ok");
    CHECK(cleaned("open D:\\Anna's games\\Dirge (USA).iso") == "open <disc image>");
    CHECK(cleaned("open D:\\Anna's games\\Other (v1), new; x\\y z.iso") == "open <folder>");
    CHECK(cleaned("a \\\\NAS\\anna\\films b\nnext") == "a <folder>\nnext");
    CHECK(cleaned("Z:/home/anna/x") == "<folder>");
    CHECK(cleaned("at /home/anna/x") == "at <folder>");
    CHECK(cleaned("\\Users\\somebody\\x|") == "<folder>|");
    CHECK(cleaned("file:///C:/secret/x") == "file:///<folder>" || !has(cleaned("file:///C:/secret/x"), "secret"));
    CHECK(cleaned("\\\\?\\C:\\secret\\x") == "\\\\?\\<folder>");
    { // a tool's command line keeps its switches (0.1.3 logs showed "> <folder><game folder>\\tools...")
        wchar_t win[MAX_PATH]{};
        GetWindowsDirectoryW(win, MAX_PATH);
        std::string w;
        for (const wchar_t *c = win; *c; ++c)
            w += char(*c);
        CHECK(cleaned("> " + w + "\\system32\\tar.exe -xf \"C:\\Users\\Anna M\xC3\xBCller\\AppData\\Local\\Programs\\DoC Recomp\\tools\\a.zip\" -C x") ==
              "> <windows>\\system32\\tar.exe -xf \"<game folder>\\tools\\a.zip\" -C x");
    }
    CHECK(cleaned("hi anna, on ANNA-PC: Annalena stays") == "hi <name>, on <name>: Annalena stays");
    CHECK(cleaned("cdrom0:\\SLUS_214.19;1 and https://github.com/a/b \\\\.\\DISPLAY2") == "cdrom0:\\SLUS_214.19;1 and https://github.com/a/b \\\\.\\DISPLAY2");
    {
        Private drive;
        drive.gameFolder = L"D:\\";
        CHECK(clean("D:\\Bob\\x", drive) == "<folder>");
        Private doc;
        doc.names = {L"doc"};
        Session s;
        s.exitCode = 1;
        CHECK(sessionLog(Choice::Problems, s, doc).rfind("DoC Recomp log 1\nkind: closed by force\n", 0) == 0);
    }

    // What kind of end it was.
    const std::string begin = "[log] DoC Recomp, started 2026-12-10 20:14:01 (run 12-34)\r\n";
    const std::string stall = "\r\n[stall] no runnable EE thread for 5.0s  eeCycle=1\r\n[stall]  thread  1 WAIT\r\n";
    const std::string frozen = "[stall] frozen for 15 s\r\n", over = "[stall] over after 6.1 s\r\n";
    const std::string closed = "[pcsx2-gs] shutdown complete: renderer and texture worker closed\r\n";
    const std::string crash = "[crash] 0xC0000005 reading 0x0, thread 12, at  doc_recomp.exe+0x1234\r\n[crash]   1  RTSSHooks64.dll+0x99\r\n";
    CHECK(kindOf(begin + "[launcher] quit\r\n", 0).empty());
    CHECK(kindOf(begin + stall + over + closed, 0) == "session");
    CHECK(kindOf(begin + stall + closed, 0) == "session"); // closed during a load
    CHECK(kindOf(begin + stall + frozen + closed, 0) == "freeze");
    CHECK(kindOf(begin + stall + frozen + over + closed, 0) == "session");
    CHECK(kindOf(begin, 0xCFFFFFFFul) == "freeze");
    CHECK(kindOf(begin, 0xC0000005ul) == "crash");
    CHECK(kindOf(begin + crash, 1) == "crash");
    CHECK(kindOf(begin + "Failed to load ELF file: x\r\n", 1) == "error");
    CHECK(kindOf(begin, 1) == "closed by force");
    CHECK(kindOf(begin, 0xC000013Aul) == "session");

    // The four choices.
    Session good;
    good.version = "0.1.2";
    good.pc = {"Windows 11, build 26300, 64-bit", "Test CPU", "NVIDIA GeForce RTX 4070 SUPER, 11.7 GB"};
    good.settings = "# text\nsend_logs=problems\nwidescreen=1\niso=D:\\Anna's games\\Dirge (USA).iso\ntextures=\nmonitor=\\\\.\\DISPLAY2\npad_game_tables=2500\npad_zoom=hold\n";
    good.log = begin + "[pcsx2-gs] GPU: NVIDIA GeForce RTX 4070 SUPER (setting: auto)\r\n[ps2xIOP] [IOP Kprintf] game words\r\nmore game words\r\n\r\n[gs] on\r\n" + closed;
    Session bad = good;
    bad.exitCode = 0xC0000005ul;
    bad.log += "[pcsx2-gs] failed on NVIDIA GeForce RTX 4070 SUPER: C:\\x\\y\r\n" + crash;
    const Private p = anna();
    for (Choice c : {Choice::NotAsked, Choice::Off})
        for (const Session &s : {good, bad})
        {
            CHECK(sessionLog(c, s, p).empty());
            CHECK(sessionLog(c, s, p, true).empty());
            CHECK(buildLog(c, "build", "x failed", "error: x", "1", s.pc, p).empty());
        }
    CHECK(sessionLog(Choice::Errors, good, p).empty());
    CHECK(sessionLog(Choice::Problems, good, p).empty());
    const std::string all = sessionLog(Choice::Always, good, p);
    CHECK(has(all, "kind: session\nversion: 0.1.2\nchosen: always\n") && has(all, "Windows 11") && has(all, "Test CPU") && has(all, "[gs] on"));
    CHECK(has(all, "widescreen=1") && has(all, "iso=(chosen)") && has(all, "textures=\n") && has(all, "pad_zoom=hold"));
    CHECK(!has(all, "game words") && !has(all, "2500") && !has(all, "(run ") && !has(all, "Dirge") && !has(all, "DISPLAY2"));
    const std::string errors = sessionLog(Choice::Errors, bad, p);
    CHECK(has(errors, "kind: crash") && has(errors, "0xC0000005") && has(errors, "doc_recomp.exe+0x1234"));
    CHECK(!has(errors, "NVIDIA") && !has(errors, "Test CPU") && !has(errors, "Windows 11") && !has(errors, "widescreen") && !has(errors, "RTSS") && !has(errors, "[gs] on"));
    CHECK(has(sessionLog(Choice::Problems, bad, p), "RTSSHooks64.dll"));
    CHECK(has(sessionLog(Choice::Problems, good, p, true), "kind: example"));

    // A failed build.
    const std::string build = "##### DoC Recomp launcher 0.1.1\nold run error: zzz\n##### DoC Recomp launcher 0.1.2, 2026\nFolder: C:\\Users\\Anna M\xC3\xBCller\\AppData\\Local\\Programs\\DoC Recomp\n"
                              "OK       Memory: 31.8 GB\nWARNING  Free space: 2 GB free\nOK       Graphics: NVIDIA GeForce RTX 4070 SUPER, 11.7 GB\n[1/9] Building CXX object a.obj\n"
                              "C:/Users/Anna M\xC3\xBCller/AppData/Local/Programs/DoC Recomp/src/generated/sub_1.cpp:3:1: error: bad\n   68 |   game_code(ctx);\n      |   ^~~\nFAILED after 105 s: cmake.exe failed (exit code 1)\n";
    const std::string b3 = buildLog(Choice::Problems, "build", "cmake.exe failed (exit code 1)", build, "0.1.2", good.pc, p);
    CHECK(has(b3, "kind: build failed\n") && has(b3, "step: build") && has(b3, "<game folder>/src/generated/sub_1.cpp:3:1: error: bad") && has(b3, "Test CPU"));
    CHECK(!has(b3, "game_code") && !has(b3, "zzz") && !has(b3, "31.8") && !has(b3, "Free space") && !has(b3, "Anna") && !has(b3, "[1/9]"));
    const std::string b2 = buildLog(Choice::Errors, "build", "cmake.exe failed", build, "0.1.2", good.pc, p);
    CHECK(has(b2, "error: bad") && !has(b2, "NVIDIA") && !has(b2, "Test CPU") && !has(b2, "game_code"));

    // Long logs stay under the mailbox's limit, and keep their end.
    Session big = bad;
    for (int i = 0; i < 60000; ++i)
        big.log += "[x" + std::string(1, char('a' + i % 26)) + std::string(1, char('g' + i / 26 % 20)) + std::string(1, char('g' + i / 520 % 20)) + "] a different line each time\r\n";
    big.log += "[crash] the end\r\n";
    const std::string l = sessionLog(Choice::Always, big, p);
    CHECK(l.size() < 210 * 1024 && has(l, "left out)") && has(l, "[crash] the end") && has(l, "kind: crash"));

    std::printf(g_bad ? "%d wrong\n" : "all right\n", g_bad);
    return g_bad != 0;
}

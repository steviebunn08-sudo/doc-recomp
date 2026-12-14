// Test tool for unpack.cpp (see CMakeLists.txt):
//   unpack_test unpack <archive> <folder>            the launcher's own unpacker, as used when there is no tar.exe
//   unpack_test move <from> <to> [hold|lock] [seconds]  moveFolder while a file in <from> is held open the way a
//                                                    virus scanner does (hold: no delete sharing; lock: no sharing),
//                                                    let go after <seconds> (default: held through the whole move)
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>

#include "unpack.h"

namespace fs = std::filesystem;

int wmain(int argc, wchar_t **argv)
{
    if (argc >= 4 && std::wstring(argv[1]) == L"unpack")
    {
        std::error_code ec;
        fs::create_directories(argv[3], ec);
        std::string err;
        const auto t0 = std::chrono::steady_clock::now();
        const bool ok = unpack::archive(argv[2], argv[3], nullptr, nullptr, err);
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("%s in %.1f s%s%s\n", ok ? "unpacked" : "FAILED", s, ok ? "" : ": ", err.c_str());
        return ok ? 0 : 1;
    }
    if (argc >= 4 && std::wstring(argv[1]) == L"move")
    {
        const fs::path from = argv[2], to = argv[3];
        HANDLE held = INVALID_HANDLE_VALUE;
        std::thread letGo;
        if (argc >= 5)
        {
            fs::path file;
            for (const auto &e : fs::recursive_directory_iterator(from))
                if (e.is_regular_file())
                {
                    file = e.path();
                    break;
                }
            const bool lock = std::wstring(argv[4]) == L"lock"; // nobody may even read it: the copy fails too
            held = CreateFileW(file.c_str(), GENERIC_READ, lock ? 0 : FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0,
                               nullptr);
            std::printf("holding %ls: %s\n", file.c_str(), held != INVALID_HANDLE_VALUE ? "yes" : "no");
            if (argc >= 6)
            {
                const int ms = int(_wtof(argv[5]) * 1000);
                letGo = std::thread([&held, ms] {
                    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
                    CloseHandle(held);
                    held = INVALID_HANDLE_VALUE;
                    std::printf("let go\n");
                });
            }
        }
        std::string err;
        const bool ok = unpack::moveFolder(from, to, [](const std::string &l) { std::printf("log: %s\n", l.c_str()); },
                                           err);
        std::printf("%s%s%s\n", ok ? "moved" : "FAILED", ok ? "" : ": ", err.c_str());
        if (letGo.joinable())
            letGo.join();
        if (held != INVALID_HANDLE_VALUE)
            CloseHandle(held);
        return ok ? 0 : 1;
    }
    std::printf("unpack_test unpack <archive> <folder> | move <from> <to> [hold] [seconds]\n");
    return 2;
}

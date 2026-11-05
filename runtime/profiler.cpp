// Sampling profiler for the game thread (Windows). PS2TK_PROFILE=<start s>,<seconds>
// waits <start> seconds, then pauses the thread named "GameThread" about 1000 times a
// second for <seconds> and records where it was, as an offset into the exe. Every minute
// (and at the end) it writes that minute's samples to profile_<s>.txt (<s> = seconds since
// start at the end of the minute) and everything so far to profile.txt, next to the exe,
// so a play session closed early still leaves its data. tools/profile_report.py names the
// functions using the linker map (doc_recomp.map). Samples outside the exe (Windows and C
// runtime DLLs: locks, waits, memcpy) are named here from the DLLs' exports, as
// "dll!function". Unset: nothing runs.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <timeapi.h>
#include <dbghelp.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <thread>
#include <unordered_map>

namespace
{
    HANDLE findThreadByName(const wchar_t *name)
    {
        using GetThreadDescriptionFn = HRESULT(WINAPI *)(HANDLE, PWSTR *);
        const auto getDescription = reinterpret_cast<GetThreadDescriptionFn>(
            ::GetProcAddress(::GetModuleHandleW(L"kernel32.dll"), "GetThreadDescription"));
        if (!getDescription)
            return nullptr;
        HANDLE snapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return nullptr;
        HANDLE found = nullptr;
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        const DWORD pid = ::GetCurrentProcessId();
        for (BOOL ok = ::Thread32First(snapshot, &entry); ok && !found; ok = ::Thread32Next(snapshot, &entry))
        {
            if (entry.th32OwnerProcessID != pid)
                continue;
            HANDLE thread = ::OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION,
                                         FALSE, entry.th32ThreadID);
            if (!thread)
                continue;
            PWSTR description = nullptr;
            if (SUCCEEDED(getDescription(thread, &description)) && description)
            {
                if (std::wcscmp(description, name) == 0)
                    found = thread;
                ::LocalFree(description);
            }
            if (found != thread)
                ::CloseHandle(thread);
        }
        ::CloseHandle(snapshot);
        return found;
    }

    struct Samples
    {
        std::unordered_map<uint32_t, uint32_t> inside;  // offsets into the exe
        std::unordered_map<uint64_t, uint32_t> outside; // addresses outside the exe
        uint32_t total = 0;

        void add(const Samples &other)
        {
            for (const auto &[rva, count] : other.inside)
                inside[rva] += count;
            for (const auto &[address, count] : other.outside)
                outside[address] += count;
            total += other.total;
        }
    };

    void writeSamples(const char *path, const Samples &samples)
    {
        std::FILE *out = std::fopen(path, "w");
        if (!out)
            return;
        for (const auto &[rva, count] : samples.inside)
            std::fprintf(out, "%08x %u\n", rva, count);
        HANDLE process = ::GetCurrentProcess();
        static bool symbolsReady = false;
        if (!symbolsReady)
        {
            ::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
            ::SymInitialize(process, nullptr, TRUE);
            symbolsReady = true;
        }
        std::unordered_map<std::string, uint32_t> named;
        for (const auto &[address, count] : samples.outside)
        {
            char moduleName[MAX_PATH] = "?";
            HMODULE module = nullptr;
            if (::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                     reinterpret_cast<LPCSTR>(address), &module))
            {
                char modulePath[MAX_PATH];
                if (::GetModuleFileNameA(module, modulePath, MAX_PATH))
                {
                    const char *slash = std::strrchr(modulePath, '\\');
                    std::snprintf(moduleName, sizeof(moduleName), "%s", slash ? slash + 1 : modulePath);
                }
            }
            alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256] = {};
            auto *symbol = reinterpret_cast<SYMBOL_INFO *>(buffer);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;
            DWORD64 displacement = 0;
            const bool known = ::SymFromAddr(process, address, &displacement, symbol) != FALSE;
            named[std::string(moduleName) + "!" + (known ? symbol->Name : "?")] += count;
        }
        for (const auto &[name, count] : named)
            std::fprintf(out, "dll %s %u\n", name.c_str(), count);
        std::fclose(out);
    }

    void sampleGameThread(int startSeconds, int seconds)
    {
        const auto programStart = std::chrono::steady_clock::now();
        std::this_thread::sleep_for(std::chrono::seconds(startSeconds));
        // PS2TK_PROFILE_THREAD=<name> samples another named thread (e.g. PCSX2GS, the PCSX2 GS worker).
        std::wstring threadName = L"GameThread";
        if (const char *v = std::getenv("PS2TK_PROFILE_THREAD"); v && *v)
            threadName.assign(v, v + std::strlen(v));
        HANDLE thread = findThreadByName(threadName.c_str());
        if (!thread)
        {
            std::fprintf(stderr, "[profile] thread %ls not found\n", threadName.c_str());
            return;
        }
        const auto base = reinterpret_cast<uintptr_t>(::GetModuleHandleW(nullptr));
        // The exe's extent, read once from its headers (no loader call per sample).
        const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
        const uintptr_t imageEnd = base + nt->OptionalHeader.SizeOfImage;
        Samples all, minute;
        ::timeBeginPeriod(1);
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        auto nextWrite = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        auto flush = [&]()
        {
            const long long at = std::chrono::duration_cast<std::chrono::seconds>(
                                     std::chrono::steady_clock::now() - programStart).count();
            char name[64];
            std::snprintf(name, sizeof(name), "profile_%lld.txt", at);
            writeSamples(name, minute);
            all.add(minute);
            writeSamples("profile.txt", all);
            std::fprintf(stderr, "[profile] %u samples (%u in total) written to %s and profile.txt\n", minute.total,
                         all.total, name);
            minute = Samples{};
        };
        while (std::chrono::steady_clock::now() < end)
        {
            // Only the context read happens while the game thread is suspended. Anything that takes a lock there (the
            // heap through a map insert, the loader lock through GetModuleHandleEx) deadlocks if the game thread was
            // suspended holding that lock; that froze the game at the start of DoC's prologue (2026-11-05).
            uintptr_t rip = 0;
            bool sampled = false;
            if (::SuspendThread(thread) != static_cast<DWORD>(-1))
            {
                CONTEXT context{};
                context.ContextFlags = CONTEXT_CONTROL;
                if (::GetThreadContext(thread, &context))
                {
                    rip = static_cast<uintptr_t>(context.Rip);
                    sampled = true;
                }
                ::ResumeThread(thread);
            }
            if (sampled)
            {
                if (rip >= base && rip < imageEnd)
                    ++minute.inside[static_cast<uint32_t>(rip - base)];
                else
                    ++minute.outside[rip];
                ++minute.total;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            if (std::chrono::steady_clock::now() >= nextWrite)
            {
                flush();
                nextWrite += std::chrono::seconds(60);
            }
        }
        ::timeEndPeriod(1);
        ::CloseHandle(thread);
        flush();
    }

    struct ProfilerStarter
    {
        ProfilerStarter()
        {
            const char *setting = std::getenv("PS2TK_PROFILE");
            if (!setting)
                return;
            int startSeconds = 0, seconds = 0;
            if (std::sscanf(setting, "%d,%d", &startSeconds, &seconds) != 2 || seconds <= 0)
                return;
            std::thread(sampleGameThread, startSeconds, seconds).detach();
        }
    } profilerStarter;
}
#endif

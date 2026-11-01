// Sampling profiler for the game thread (Windows). PS2TK_PROFILE=<start s>,<seconds>
// waits <start> seconds, then pauses the thread named "GameThread" about 1000 times a
// second for <seconds> and records where it was, as an offset into the exe. The result
// goes to profile.txt next to the exe; tools/profile_report.py names the functions
// using the linker map (doc_recomp.map). Samples outside the exe (Windows and C runtime
// DLLs: locks, waits, memcpy) are named here from the DLLs' exports, as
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

    void sampleGameThread(int startSeconds, int seconds)
    {
        std::this_thread::sleep_for(std::chrono::seconds(startSeconds));
        HANDLE thread = findThreadByName(L"GameThread");
        if (!thread)
        {
            std::fprintf(stderr, "[profile] GameThread not found\n");
            return;
        }
        const auto base = reinterpret_cast<uintptr_t>(::GetModuleHandleW(nullptr));
        std::unordered_map<uint32_t, uint32_t> counts;
        std::unordered_map<uint64_t, uint32_t> outside; // addresses outside the exe
        uint32_t samples = 0;
        ::timeBeginPeriod(1);
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        while (std::chrono::steady_clock::now() < end)
        {
            if (::SuspendThread(thread) != static_cast<DWORD>(-1))
            {
                CONTEXT context{};
                context.ContextFlags = CONTEXT_CONTROL;
                if (::GetThreadContext(thread, &context))
                {
                    const uintptr_t rip = static_cast<uintptr_t>(context.Rip);
                    HMODULE module = nullptr;
                    ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                         reinterpret_cast<LPCWSTR>(rip), &module);
                    if (reinterpret_cast<uintptr_t>(module) == base)
                        ++counts[static_cast<uint32_t>(rip - base)];
                    else
                        ++outside[rip];
                    ++samples;
                }
                ::ResumeThread(thread);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        ::timeEndPeriod(1);
        ::CloseHandle(thread);

        std::FILE *out = std::fopen("profile.txt", "w");
        if (out)
        {
            for (const auto &[rva, count] : counts)
                std::fprintf(out, "%08x %u\n", rva, count);
            HANDLE process = ::GetCurrentProcess();
            ::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
            ::SymInitialize(process, nullptr, TRUE);
            std::unordered_map<std::string, uint32_t> named;
            for (const auto &[address, count] : outside)
            {
                char moduleName[MAX_PATH] = "?";
                HMODULE module = nullptr;
                if (::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                         reinterpret_cast<LPCSTR>(address), &module))
                {
                    char path[MAX_PATH];
                    if (::GetModuleFileNameA(module, path, MAX_PATH))
                    {
                        const char *slash = std::strrchr(path, '\\');
                        std::snprintf(moduleName, sizeof(moduleName), "%s", slash ? slash + 1 : path);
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
        std::fprintf(stderr, "[profile] %u samples over %d s written to profile.txt\n", samples, seconds);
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

// Stop 80: a crash writes what and where into the log (last-run.log) before Windows ends the game:
//
//   [crash] 0xC0000005 reading 0x10, thread 1234, at  doc_recomp.exe+0x12ab30
//   [crash]   1  doc_recomp.exe+0x12aa10
//
// The files and places in them, no contents of memory. tools: llvm-symbolizer --obj=doc_recomp.exe names them (its .pdb).
// Only errors nothing else handles come here. PS2TK_TEST_CRASH=<seconds>: crash on purpose after that long, for tests.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace
{
    void place(char *out, size_t size, DWORD64 address)
    {
        HMODULE module = nullptr;
        wchar_t path[MAX_PATH * 2] = L"";
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(address), &module) ||
            !GetModuleFileNameW(module, path, MAX_PATH * 2))
        {
            std::snprintf(out, size, "(no file)"); // code made while running, like the VU1 recompiler's
            return;
        }
        const wchar_t *name = wcsrchr(path, L'\\');
        char utf8[260] = "";
        WideCharToMultiByte(CP_UTF8, 0, name ? name + 1 : path, -1, utf8, sizeof(utf8), nullptr, nullptr);
        std::snprintf(out, size, "%s+0x%llx", utf8, static_cast<unsigned long long>(address - reinterpret_cast<DWORD64>(module)));
    }

    LPTOP_LEVEL_EXCEPTION_FILTER g_before = nullptr;

    LONG WINAPI crashed(EXCEPTION_POINTERS *e)
    {
        static std::atomic<bool> once{false};
        if (!once.exchange(true) && e && e->ExceptionRecord)
        {
            const EXCEPTION_RECORD &r = *e->ExceptionRecord;
            char where[320], what[64] = "";
            if (r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r.NumberParameters >= 2)
                std::snprintf(what, sizeof(what), " %s 0x%llx", r.ExceptionInformation[0] == 0 ? "reading" : r.ExceptionInformation[0] == 1 ? "writing" : "running",
                              static_cast<unsigned long long>(r.ExceptionInformation[1]));
            place(where, sizeof(where), reinterpret_cast<DWORD64>(r.ExceptionAddress));
            std::fprintf(stderr, "\n[crash] 0x%08lX%s, thread %lu, at  %s\n", r.ExceptionCode, what, GetCurrentThreadId(), where);
            std::fflush(stderr);
            if (e->ContextRecord && r.ExceptionCode != EXCEPTION_STACK_OVERFLOW)
            {
                CONTEXT c = *e->ContextRecord;
                for (int i = 1; i <= 30 && c.Rip; ++i)
                {
                    DWORD64 base = 0;
                    if (PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr))
                    {
                        void *data = nullptr;
                        DWORD64 frame = 0;
                        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr);
                    }
                    else
                    {
                        // A function without unwind data calls nothing: the return address is on top. Code made while
                        // running has none either, and then this is a guess that may end the list.
                        DWORD64 back = 0;
                        SIZE_T got = 0;
                        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(c.Rsp), &back, sizeof(back), &got) || got != sizeof(back))
                            break;
                        c.Rip = back;
                        c.Rsp += 8;
                    }
                    if (!c.Rip)
                        break;
                    place(where, sizeof(where), c.Rip);
                    std::fprintf(stderr, "[crash] %3d  %s\n", i, where);
                }
                std::fflush(stderr);
            }
        }
        return g_before ? g_before(e) : EXCEPTION_CONTINUE_SEARCH;
    }

    struct CrashNote
    {
        CrashNote()
        {
            g_before = SetUnhandledExceptionFilter(crashed);
            if (const char *v = std::getenv("PS2TK_TEST_CRASH"); v && *v)
                std::thread([seconds = std::atof(v)] {
                    Sleep(static_cast<DWORD>(seconds * 1000.0));
                    *reinterpret_cast<volatile int *>(0x10) = 1;
                }).detach();
        }
    } g_crashNote;
}

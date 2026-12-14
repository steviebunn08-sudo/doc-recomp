// Stall watchdog: tells us *what* the game is waiting on when it stops making progress.
#include "doc_diag.h"

#include "ps2_runtime.h"
#include "runtime/ee_scheduler.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

// Stop 49: true while the in-game menu holds the game (defined here so the watchdog links without the GS bridge).
std::atomic<bool> g_ps2tkMenuOpen{false};
// Stop 80: counts what the game sends to be drawn (dod_pcsx2_gs.cpp), see watchDrawing.
std::atomic<uint64_t> g_ps2tkDrawing{0};
// Stop 82: counts DelayThread calls (delay_thread.cpp). A thread that polls with short DelayThreads (the boot logo
// loop, the main thread waiting for it) is waiting at every look, but it is running: see the stall check below.
extern std::atomic<uint64_t> g_ps2tkDelayCalls;

namespace
{
    const char *statusName(EeThreadStatus s)
    {
        switch (s)
        {
        case EeThreadStatus::Running: return "RUN";
        case EeThreadStatus::Ready: return "READY";
        case EeThreadStatus::Waiting: return "WAIT";
        case EeThreadStatus::WaitingSuspended: return "WAIT+SUSP";
        case EeThreadStatus::Suspended: return "SUSP";
        case EeThreadStatus::Dormant: return "DORMANT";
        }
        return "?";
    }

    const char *waitName(EeWaitReason r)
    {
        switch (r)
        {
        case EeWaitReason::None: return "-";
        case EeWaitReason::Sleep: return "sleep";
        case EeWaitReason::Semaphore: return "sema";
        case EeWaitReason::EventFlag: return "eventflag";
        case EeWaitReason::VSync: return "vsync";
        case EeWaitReason::External: return "external(delay/movie)"; // DelayThread or an MPEG wait
        case EeWaitReason::Mpeg: return "mpeg";
        }
        return "?";
    }

    bool anyRunnable(const EeKernelSnapshot &s)
    {
        for (const auto &t : s.threads)
            if (t.status == EeThreadStatus::Running || t.status == EeThreadStatus::Ready)
                return true;
        return false;
    }

    void dump(const EeKernelSnapshot &s, double stalledFor)
    {
        if (stalledFor < 0) // a timed dump (PS2TK_THREAD_DUMP), not a stall
            std::fprintf(stderr, "\n[stall] timed thread dump  eeCycle=%llu nextEvent=%llu running=%d\n",
                         (unsigned long long)s.eeCycle, (unsigned long long)s.nextEventCycle, s.runningThreadId);
        else
            std::fprintf(stderr, "\n[stall] no runnable EE thread for %.1fs  eeCycle=%llu nextEvent=%llu running=%d\n",
                         stalledFor, (unsigned long long)s.eeCycle, (unsigned long long)s.nextEventCycle, s.runningThreadId);
        for (const auto &t : s.threads)
        {
            std::fprintf(stderr,
                         "[stall]  thread %2d %-9s wait=%-17s id=%-3d pc=%08x ra=%08x sp=%08x entry=%08x prio=%d wakeups=%u depth=%u\n",
                         t.id, statusName(t.status), waitName(t.waitReason), t.waitId, t.pc, t.ra, t.sp, t.entry,
                         t.currentPriority, t.wakeupCount, t.invocationDepth);
        }
        for (const auto &sema : s.semaphores)
            if (sema.waiters)
                std::fprintf(stderr, "[stall]  sema %3d count=%d/%d waiters=%u\n", sema.id, sema.count, sema.maxCount, sema.waiters);
        for (const auto &ef : s.eventFlags)
            if (ef.waiters)
                std::fprintf(stderr, "[stall]  eventflag %3d bits=%08x waiters=%u\n", ef.id, ef.bits, ef.waiters);
        std::fflush(stderr);
    }

    // EE timers T0..T3 (COUNT/MODE/COMP/HOLD) and the interrupt controller.
    // MODE bits: 0-1 clock, 7 count-enable (CUE), 8 compare-irq (CMPE),
    // 9 overflow-irq (OVFE), 10 compare flag, 11 overflow flag.
    void dumpHardware(PS2Runtime &runtime)
    {
        auto &mem = runtime.memory();
        static const uint32_t bases[4] = {0x10000000u, 0x10000800u, 0x10001000u, 0x10001800u};
        for (int t = 0; t < 4; ++t)
        {
            const uint32_t b = bases[t];
            const uint32_t mode = mem.readIORegister(b + 0x10);
            std::fprintf(stderr, "[stall]  T%d count=%04x mode=%04x comp=%04x hold=%04x  %s%s%s\n", t,
                         mem.readIORegister(b + 0x00) & 0xFFFF, mode & 0xFFFF,
                         mem.readIORegister(b + 0x20) & 0xFFFF,
                         t < 2 ? (mem.readIORegister(b + 0x30) & 0xFFFF) : 0u,
                         (mode & 0x80) ? "counting " : "stopped ",
                         (mode & 0x100) ? "cmp-irq " : "",
                         (mode & 0x200) ? "ovf-irq" : "");
        }
        const uint32_t stat = mem.readIORegister(0x1000F000u);
        const uint32_t mask = mem.readIORegister(0x1000F010u);
        std::fprintf(stderr, "[stall]  INTC stat=%04x mask=%04x  (TIM0..3 = bits 9..12: mask %c%c%c%c)  next timer irq in %llu cycles\n",
                     stat & 0xFFFF, mask & 0xFFFF,
                     (mask & (1u << 9)) ? '0' : '-', (mask & (1u << 10)) ? '1' : '-',
                     (mask & (1u << 11)) ? '2' : '-', (mask & (1u << 12)) ? '3' : '-',
                     (unsigned long long)mem.cyclesUntilNextEeTimerInterrupt());
        std::fflush(stderr);
    }
}

namespace
{
    // Stop 80: the watchdog below sees a game whose threads all wait. A game that loops or hangs elsewhere has runnable
    // threads but draws nothing, so this says that too, for the log's end. (Display flips would not do: the title screen has
    // none.) Its own thread: the scheduler's snapshot can hang along with the game. Counts looks, not time, so a PC that
    // slept does not look like a freeze.
    void watchDrawing()
    {
        constexpr int kLooks = 40; // of 500 ms
        uint64_t last = 0;
        int still = 0;
        for (;;)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            const uint64_t drawn = g_ps2tkDrawing.load(std::memory_order_relaxed);
            if (drawn == 0 || drawn != last || g_ps2tkMenuOpen.load(std::memory_order_relaxed))
            {
                if (still >= kLooks)
                    std::fprintf(stderr, "[stall] over after %d s without drawing\n", still / 2), std::fflush(stderr);
                last = drawn;
                still = 0;
            }
            else if (++still == kLooks)
                std::fprintf(stderr, "[stall] frozen: nothing drawn for %d s\n", still / 2), std::fflush(stderr);
        }
    }
}

namespace doc_diag
{
    void startStallWatchdog(PS2Runtime &runtime, int stallSeconds, int repeatSeconds)
    {
        std::thread(watchDrawing).detach();
        std::thread([&runtime, stallSeconds, repeatSeconds]()
                    {
                        using clock = std::chrono::steady_clock;
                        clock::time_point stalledSince{};
                        clock::time_point lastDump{};
                        bool stalled = false;
                        bool frozen = false; // stop 80: said once that it lasts, so a log's end tells a freeze from a load
                        // Stop 39: PS2TK_THREAD_DUMP=<seconds> also prints the snapshot every that many seconds,
                        // stalled or not: a game that waits in a polling loop always has a runnable thread.
                        const char *everyText = std::getenv("PS2TK_THREAD_DUMP");
                        const int every = everyText ? std::atoi(everyText) : 0;
                        clock::time_point lastTimed = clock::now();
                        uint64_t lastDelays = 0;
                        for (;;)
                        {
                            std::this_thread::sleep_for(std::chrono::milliseconds(500));
                            const EeKernelSnapshot s = runtime.eeScheduler().snapshot();
                            if (every > 0 && clock::now() - lastTimed >= std::chrono::seconds(every))
                            {
                                lastTimed = clock::now();
                                dump(s, -1.0);
                                // PS2TK_THREAD_DUMP_PEEK=<hex address>:<words>/... (or commas) adds guest memory words to each
                                // timed dump (read from another thread: a snapshot, not exact).
                                if (const char *peek = std::getenv("PS2TK_THREAD_DUMP_PEEK"))
                                {
                                    const uint8_t *const rdram = runtime.memory().getRDRAM();
                                    while (rdram && *peek)
                                    {
                                        char *end = nullptr;
                                        const uint32_t address = static_cast<uint32_t>(std::strtoul(peek, &end, 16));
                                        uint32_t words = 1;
                                        if (end && *end == ':')
                                            words = static_cast<uint32_t>(std::strtoul(end + 1, &end, 10));
                                        std::fprintf(stderr, "[stall]  peek %08x:", address);
                                        for (uint32_t i = 0; i < words && i < 64u; ++i)
                                        {
                                            const uint32_t at = (address + i * 4u) & PS2_RAM_MASK & ~3u;
                                            uint32_t value = 0;
                                            std::memcpy(&value, rdram + at, sizeof(value));
                                            std::fprintf(stderr, " %08x", value);
                                        }
                                        std::fprintf(stderr, "\n");
                                        if (!end || end == peek)
                                            break;
                                        peek = (*end == ',' || *end == '/') ? end + 1 : end;
                                    }
                                    std::fflush(stderr);
                                }
                            }
                            // Stop 82: a DelayThread since the last look is progress. The boot logo holds for 480
                            // passes (about 8 s) with its thread and the main thread each in a short DelayThread
                            // nearly all the time, so every look found no runnable thread and a 5-6 s "stall" was
                            // reported at each boot, though the game ran on.
                            const uint64_t delays = g_ps2tkDelayCalls.load(std::memory_order_relaxed);
                            const bool delayed = delays != lastDelays;
                            lastDelays = delays;
                            // Stop 49: the Insert menu holds the game on purpose (ingame_menu.cpp).
                            if (s.threads.empty() || anyRunnable(s) || delayed ||
                                g_ps2tkMenuOpen.load(std::memory_order_relaxed))
                            {
                                if (stalled && lastDump != clock::time_point{})
                                {
                                    std::fprintf(stderr, "[stall] over after %.1f s\n",
                                                 std::chrono::duration<double>(clock::now() - stalledSince).count());
                                    std::fflush(stderr);
                                }
                                stalled = frozen = false;
                                continue;
                            }
                            const auto now = clock::now();
                            if (!stalled)
                            {
                                stalled = true;
                                stalledSince = now;
                                lastDump = {};
                                continue;
                            }
                            const double secs = std::chrono::duration<double>(now - stalledSince).count();
                            if (secs >= stallSeconds &&
                                (lastDump == clock::time_point{} ||
                                 now - lastDump >= std::chrono::seconds(repeatSeconds)))
                            {
                                dump(s, secs);
                                dumpHardware(runtime);
                                lastDump = now;
                            }
                            if (!frozen && secs >= 20.0)
                            {
                                frozen = true;
                                std::fprintf(stderr, "[stall] frozen for %.0f s\n", secs);
                                std::fflush(stderr);
                            }
                        }
                    })
            .detach();
    }
}

// Stall watchdog: tells us *what* the game is waiting on when it stops making progress.
#include "doc_diag.h"

#include "ps2_runtime.h"
#include "runtime/ee_scheduler.h"

#include <chrono>
#include <cstdio>
#include <thread>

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
        case EeWaitReason::External: return "external(rpc/dma)";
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
}

namespace doc_diag
{
    void startStallWatchdog(PS2Runtime &runtime, int stallSeconds, int repeatSeconds)
    {
        std::thread([&runtime, stallSeconds, repeatSeconds]()
                    {
                        using clock = std::chrono::steady_clock;
                        clock::time_point stalledSince{};
                        clock::time_point lastDump{};
                        bool stalled = false;
                        for (;;)
                        {
                            std::this_thread::sleep_for(std::chrono::milliseconds(500));
                            const EeKernelSnapshot s = runtime.eeScheduler().snapshot();
                            if (s.threads.empty() || anyRunnable(s))
                            {
                                stalled = false;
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
                                lastDump = now;
                            }
                        }
                    })
            .detach();
    }
}

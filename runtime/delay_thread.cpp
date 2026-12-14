// Runtime handler for the SDK's DelayThread(usec).
//
// libkernl 2.3's DelayThread sets a software timer alarm on EE Timer 1 and
// waits on a semaphore that the alarm handler signals. Under PS2Recomp the
// Timer 1 interrupts are delivered (thousands of them) but the SDK's alarm
// queue never sees the DelayThread alarm as due, so the caller sleeps forever
// (see docs in ps2-recomp-toolkit: lessons.md, "DelayThread never returns").
// Until the timer model is fixed, sleep the guest thread for the requested
// time with the scheduler's own timed wake instead.
#include "ps2_runtime.h"
#include "ps2_stubs.h"
#include "runtime/ee_scheduler.h"

#include <atomic>
#include <cstdint>

// Stop 82: read by the stall watchdog (stall_watchdog.cpp): a thread polling with DelayThread is not stalled.
std::atomic<uint64_t> g_ps2tkDelayCalls{0};

namespace ps2_stubs
{
    void DelayThread(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        (void)rdram;
        const uint32_t microseconds = getRegU32(ctx, 4);
        g_ps2tkDelayCalls.fetch_add(1u, std::memory_order_relaxed);
        runtime->eeScheduler().delayCurrentThread(microseconds);
    }
}

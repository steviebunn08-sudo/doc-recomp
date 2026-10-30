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

namespace ps2_stubs
{
    void DelayThread(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        (void)rdram;
        const uint32_t microseconds = getRegU32(ctx, 4);
        runtime->eeScheduler().delayCurrentThread(microseconds);
    }
}

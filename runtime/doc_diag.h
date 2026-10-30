// Runtime diagnostics for the DoC port.
#pragma once

class PS2Runtime;

namespace doc_diag
{
    // Starts a background watchdog. If no guest thread is runnable for
    // `stallSeconds`, it prints the EE kernel snapshot (every thread's state,
    // wait reason and PC, plus semaphores/event flags with waiters) to stderr,
    // then again every `repeatSeconds` while the stall lasts.
    void startStallWatchdog(PS2Runtime &runtime, int stallSeconds = 5, int repeatSeconds = 30);
}

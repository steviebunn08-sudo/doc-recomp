#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

// Host scheduling only: none of these helpers advances an EE/IOP/SPU clock.
namespace ps2host
{
using Clock = std::chrono::steady_clock;

class GsWaitTime
{
    std::atomic<uint64_t> nanoseconds{0};

public:
    // Producer thread only. An already-satisfied predicate contributes no time.
    template <class ConditionVariable, class Lock, class Predicate>
    void wait(ConditionVariable& cv, Lock& lock, Predicate pred)
    {
        if (pred())
            return;
        const auto start = Clock::now();
        cv.wait(lock, pred);
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        if (elapsed > 0)
            nanoseconds.fetch_add(static_cast<uint64_t>(elapsed), std::memory_order_relaxed);
    }

    uint64_t take() { return nanoseconds.exchange(0, std::memory_order_relaxed); }
};
}

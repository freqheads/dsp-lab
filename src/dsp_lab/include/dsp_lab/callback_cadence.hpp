#pragma once
// Optional experiment scheduling; never included by the audio runtime.
#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <thread>
#include <type_traits>

namespace dsp_lab { namespace benchmark {

struct CallbackRelease {
    using Clock = std::chrono::steady_clock;
    std::uint64_t index = 0;
    Clock::time_point scheduled{}, actual{}, deadline{};
    Clock::duration lateness{};
};

// Single-owner, non-reentrant absolute release schedule. Waiting is separate
// from the caller's measured operation. Late calls retain every release/index;
// only an explicit rebase changes the next scheduled timestamp.
class CallbackCadence {
public:
    using Clock = std::chrono::steady_clock;
    using Duration = Clock::duration;
    using TimePoint = Clock::time_point;
    static_assert(std::is_integral<Duration::rep>::value &&
                  std::is_signed<Duration::rep>::value,
                  "CallbackCadence requires signed integral steady-clock ticks");

    explicit CallbackCadence(Duration period, TimePoint firstScheduled)
        : period_(period), next_(firstScheduled) {
        if (period <= Duration::zero())
            throw std::invalid_argument("Callback period must be positive");
        checkedDeadline(next_);
    }
    CallbackCadence(const CallbackCadence&) = delete;
    CallbackCadence& operator=(const CallbackCadence&) = delete;

    CallbackRelease wait() {
        return wait([] { return Clock::now(); },
                    [](TimePoint target) { std::this_thread::sleep_until(target); });
    }

    // now() returns native TimePoint values from one monotonic clock epoch. The
    // waiter may wake early; retry the same target, never a relative interval.
    // Exceptions leave this object's state unchanged (external effects remain).
    template<class Now, class WaitUntil>
    CallbackRelease wait(Now&& now, WaitUntil&& waitUntil) {
        static_assert(std::is_same<typename std::decay<decltype(now())>::type,
                                   TimePoint>::value,
                      "Cadence clock must return native Clock::time_point");
        if (index_ == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("Callback release index exhausted");
        const auto deadline = checkedDeadline(next_);
        auto actual = now();
        while (actual < next_) {
            waitUntil(next_);
            actual = now();
        }
        const auto scheduledTicks = next_.time_since_epoch();
        const auto actualTicks = actual.time_since_epoch();
        if (scheduledTicks < Duration::zero() &&
            actualTicks > Duration::max() + scheduledTicks)
            throw std::overflow_error("Callback lateness is not representable");
        const CallbackRelease release{index_, next_, actual, deadline, actual - next_};
        next_ = deadline;
        ++index_;
        return release;
    }

    // Explicitly abandon the old next-release timestamp after a planned pause.
    // The caller records the pause/rebase; the release index is not reset.
    void rebase(TimePoint nextScheduled) {
        checkedDeadline(nextScheduled);
        next_ = nextScheduled;
    }
    Duration period() const noexcept { return period_; }
    TimePoint next_scheduled() const noexcept { return next_; }
    std::uint64_t next_index() const noexcept { return index_; }

private:
    TimePoint checkedDeadline(TimePoint scheduled) const {
        if (scheduled > TimePoint::max() - period_)
            throw std::overflow_error("Callback deadline is not representable");
        return scheduled + period_;
    }
    Duration period_;
    TimePoint next_;
    std::uint64_t index_ = 0;
};

}} // namespace dsp_lab::benchmark

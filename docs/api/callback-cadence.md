# Explicit steady-clock callback cadence (C++17)

`<dsp_lab/callback_cadence.hpp>` is an optional experiment scheduler, separate
from runtime DSP and operation timers. It waits on the caller's thread before
releasing one operation. It opens no audio device, starts no thread, chooses
no priority and resets no processing state. Include it explicitly;
`runtime.hpp` and `benchmark.hpp` do not enable it.

```cpp
namespace dsp_lab::benchmark {
struct CallbackRelease {
    using Clock = std::chrono::steady_clock;
    std::uint64_t index;
    Clock::time_point scheduled, actual, deadline;
    Clock::duration lateness;
};
class CallbackCadence {
public:
    using Clock = std::chrono::steady_clock;
    using Duration = Clock::duration;
    using TimePoint = Clock::time_point;
    explicit CallbackCadence(Duration period, TimePoint firstScheduled);
    CallbackRelease wait();
    template<class Now, class WaitUntil>
    CallbackRelease wait(Now&& now, WaitUntil&& waitUntil);
    void rebase(TimePoint nextScheduled);
    Duration period() const noexcept;
    TimePoint next_scheduled() const noexcept;
    std::uint64_t next_index() const noexcept;
};
}
```

`period` is a **positive integral number of steady-clock ticks**. The platform
must use signed integral steady-clock ticks. Select conversion/rounding before
construction and retain the actual tick period and unit. No rate/block
conversion or hidden rounding occurs. For example, 128/44100 seconds is not an
integral number of nanoseconds: its ceiling is 2,902,495 ns per release. Keep
an exact rational callback-cost budget separate from this rounded scheduling
period; do not change an existing acceptance threshold. Fixed tick rounding
accumulates relative to the ideal rational timeline and must remain declared.

Each successful `wait` returns exactly one release, beginning at index zero
and the supplied first timestamp. `deadline=scheduled+period`. The default
waiter uses `std::this_thread::sleep_until` on the same absolute target until
a clock observation reaches it. `actual` is that observation before the
operation, and `lateness=actual-scheduled` is nonnegative. The next call uses
the old scheduled timestamp plus one period, independent of completion time.

**Overdue releases are retained.** When already late, `wait` returns immediately
for that one old release. Repeated calls drain every overdue release with its
original timestamp and positive lateness. Nothing is dropped, retried,
coalesced, resampled or automatically rebased. The caller owns stopping and
overrun policy and retains every returned record. This is best-effort elapsed
scheduling, without a bound on wake latency or operation completion.

After an intentional interval with no callbacks, call `rebase(Clock::now())`
explicitly before the next release. This changes only the next scheduled
timestamp; the monotonically increasing next index survives. Retain the old
and new next timestamps, actual pause interval and reason. The helper owns no
history/log buffer and cannot record that discontinuity for the caller.
Continuous zero-input callbacks, an interval with no calls, and a processing
state reset are different conditions.

## Measure the operation separately

```cpp
#include <dsp_lab/benchmark.hpp>
#include <dsp_lab/callback_cadence.hpp>
using dsp_lab::benchmark::CallbackCadence;
using Clock = CallbackCadence::Clock;

CallbackCadence cadence(std::chrono::milliseconds{5}, Clock::now());
const auto release = cadence.wait(); // Outside measure_batch.
const auto cost = dsp_lab::benchmark::measure_batch(operation, 0, 1);
const auto completed = Clock::now();  // Separate absolute observation.
```

Keep release/completion records alongside unchanged operation-only wall and
process-CPU timing. `release.actual + cost.wallSeconds` omits intervening work
and is not an absolute completion timestamp. The scheduled deadline does not
automatically determine whether operation cost is acceptable.

Timestamps use the unspecified monotonic `steady_clock` epoch, not UTC. Retain
the native tick unit or explicitly converted units; do not compare these
epochs across hosts. Thirty seconds of fast-forwarded samples is not thirty
seconds of elapsed idle; retain actual elapsed observations when it matters.

## Ownership, failures and testing

Use one noncopyable cadence object on one thread without reentrant calls.
There is no worker, lock, dynamic storage, background operation or reset of
the caller-owned processor. Successful helper bookkeeping allocates no memory;
injected closures and the platform wait implementation own their behavior.
The blocking default wait belongs outside a production audio callback.

Zero/negative periods throw `std::invalid_argument`. Unrepresentable deadline,
lateness or exhausted release index throws `std::overflow_error`; deadline
addition failure is detected before invoking clock/wait closures. A failing
`rebase` is rejected before mutation. Closure exceptions propagate with cadence
state unchanged; external elapsed time and side effects cannot be rolled back.
Constructing a new object starts a new index sequence.

The injected overload takes `now() -> Clock::time_point` with the native clock
representation, and `waitUntil(Clock::time_point) -> void`. They must use one
monotonic epoch. Early wakes recheck the same absolute target. A waiter that
never advances time can wait indefinitely. No busy-spin, timeout or
cancellation policy is added.

The [runnable synthetic example](../../examples/cpp_callback_cadence.cpp)
prints index, scheduled/actual/lateness/deadline/completion nanoseconds, then
operation wall/process-CPU seconds. Values demonstrate the API and are not
benchmark or audio evidence:

```sh
c++ -std=c++17 -O2 -I"$(dsp-lab cpp --include-dir)" \
  examples/cpp_callback_cadence.cpp -o /tmp/dsp-lab-callback-cadence
/tmp/dsp-lab-callback-cadence
```

The executable needs no Python. CMake consumers can use `DSPLab::analysis`.
With repository examples enabled, build `dsp-lab-callback-cadence-example`.

```sh
python -m unittest discover -s tests -p test_callback_cadence.py -v
```

Tests inject clocks for absolute targets, early wakes, overdue backlog, rebase,
allocation observation, closure failures and overflow. One roughly 12 ms
wall-clock smoke checks default-wait ordering only; it has no performance upper
bound or device/audio acceptance claim.

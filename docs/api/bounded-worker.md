# Optional bounded worker transport (C++17)

`<dsp_lab/rt_bounded_worker.hpp>` provides two fixed-capacity SPSC queues and
one explicitly started polling worker. It is optional and is not included by
`runtime.hpp`. It has no Python dependency, device access, priority or affinity
policy. Link the consumer's platform thread support (`-pthread` where needed).

```cpp
#include <dsp_lab/rt_bounded_worker.hpp>
#include <chrono>
#include <thread>

struct Request { unsigned sequence = 0, value = 0; };
struct Response { unsigned sequence = 0, value = 0; };
struct Processor {
    bool operator()(const Request& input, Response& output) noexcept {
        output = {input.sequence, input.value * 2};
        return true;
    }
};

int main() {
    using Worker = dsp_lab::rt::BoundedWorker<Request, Response, Processor, 4, 4>;
    Worker worker{Processor{}, std::chrono::microseconds{100}};
    // Construction and start occur while both callback actors are suspended.
    if (!worker.start()) return 1;
    const auto submitted = worker.trySubmit(Request{1, 21});
    if (submitted != Worker::SubmitResult::accepted) return 2;
    Response response;
    // This wait is a CONTROL-THREAD demonstration, never an audio callback.
    while (worker.tryReceive(response) == Worker::ReceiveResult::empty)
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    worker.stop(); // Both callback actors are quiescent before stop/join.
    return response.sequence == 1 && response.value == 42 ? 0 : 3;
}
```

`BoundedWorker<Request, Response, Processor, InputCapacity, OutputCapacity>` owns
its processor **by value** and invokes it exclusively on the worker thread.
The callable signature is `bool(const Request&, Response&) noexcept`. Returning
`true` offers a completed response for publication; `false` counts one processor
error and publishes nothing. Processing continues with the next request. A
processor must initialize its complete response before returning `true`. It
must not retain references to request/response slots after returning. No callable
accessor permits callback mutation of its state; references inside a callable
remain the consumer's synchronization/lifetime responsibility.

Both payloads must be trivially copyable and nothrow default constructible. They are
copied as `sizeof(T)` bytes, including padding, without invoking assignment
operators. Prefer plain value records. Raw pointers do not transfer pointee
ownership; their contents, lifetime and concurrent access are external contracts.
Input and output capacities are nonzero powers of two and every slot is usable.
Queue storage and counters are embedded in the worker object; only lifecycle
thread creation/destruction uses the platform thread implementation.

## Callback and worker operations

Exactly one producer calls `trySubmit(const Request&) noexcept`, and exactly one
consumer calls `tryReceive(Response&) noexcept`. These roles may share a single
audio callback thread. Neither role may be reentrant or shared by multiple
threads. Each call makes one queue attempt, with no retry, dynamic allocation,
lock, wait, thread creation/join or syscall wake. A successful call performs one
fixed-size payload copy. Cursor/state/statistic atomics use always-lock-free
`std::atomic<std::size_t>`; unsupported targets fail compilation. Callback
counters use single-writer relaxed load/store, not CAS or RMW retry loops.
This bounds the source-level work for fixed payload sizes; preemption, cache
contention and platform execution time have no hard upper bound.

`trySubmit` returns `SubmitResult::accepted`, `inputFull` or `stopped`. A full or
stopped attempt leaves queue contents unchanged. The worker keeps the active
request's slot until the processor returns, so that slot counts against input
capacity. `tryReceive` returns `ReceiveResult::received` or `empty`; an empty
attempt leaves the caller's response unchanged. Published responses can be read
after stop. Neither operation retries or creates a fallback value.

The worker services requests in FIFO order. After a successful processor call it
makes **one** output reservation attempt. If output is full, it drops the newly
computed response, counts `outputFullDrops`, consumes that input, and continues.
It never waits for the response consumer, overwrites an unread response or keeps
a hidden pending response. Failures and drops can therefore create sequence gaps
which the consumer must handle explicitly.

When no input is available, the worker counts one idle poll and sleeps for the
configured `std::chrono::microseconds` interval (default 100 microseconds).
A zero interval yields the worker thread instead. Negative intervals throw
`std::invalid_argument` during construction. Polling is best effort: neither a
sleep nor a yield has a guaranteed wake time. No callback-side wake syscall is
performed. Processor cost and poll scheduling can cause unbounded response age.

`statistics() noexcept` returns independent relaxed counter observations:

| Field | Meaning |
| --- | --- |
| `submitted`, `inputFull`, `stoppedSubmissions` | Producer outcomes |
| `received`, `emptyReceives` | Consumer outcomes; an empty receive observes starvation, not elapsed age |
| `processed` | Completed processor calls, including errors and output drops |
| `published`, `outputFullDrops`, `processorErrors` | Worker outcomes |
| `idlePolls` | Worker found no input |

Counters are cumulative and wrap modulo `std::size_t`; a live snapshot is not a
transaction and transient equalities need not hold. Snapshotting is bounded and
does not reset counters. No wall clock, sample clock, epoch, deadline or audio
latency policy is inferred from a counter.

## Suspended lifecycle and floating-point ownership

Construction, `start`, `requestStop`, `join`, `stop`, `discardPending` and
destruction require **both callback roles quiescent**. Merely calling stop from a
non-audio thread while callbacks continue violates the contract. Do not call
lifecycle methods concurrently, from the processor, or from either callback.
The object and all callable dependencies must outlive the worker and both
callback roles. It is noncopyable and nonmovable.

`start()` returns `false` if a thread is still joinable, including after a stop
request but before join. Thread-creation exceptions propagate with the worker
stopped. `requestStop() noexcept` requests exit; `join()` joins and can block
indefinitely without a stop request or if the processor never returns. `stop()`
requests exit then joins. Destruction performs stop/join and therefore belongs
outside callbacks, with a returning processor. Repeated stop is harmless. A
stop does not cancel the active processor: its response/error may still publish
before exit, and pending inputs are not drained. Shutdown latency includes the
current processor and polling/scheduler delay.

Queues, processor state and counters survive stop/start. After stop **and join**,
`discardPending() noexcept` empties both queues and preserves counters and
processor state. It returns `false` without changing queues if a thread is still
joinable. Its bounded queue-draining loops belong only in suspended lifecycle
code. Reconstruct the object while suspended when processor state/counters also
need resetting. An adapter must explicitly accept retained work or discard it;
transport restart does not establish a new sample epoch.

The transport does not set, normalize, copy, restore or promise inheritance of
the worker's floating-point environment. The processor owns explicit per-thread
or per-job rounding, exception/trap, denormal/FZ and arithmetic policy for the
complete job; an SDK callback FZ guard does not configure this new thread.
Maintain any required environment scope inside the worker-owned callable and
restore it according to that callable's contract. Do not infer RNE or matching
results from a caller's FP state. Payload copies and integer bookkeeping do not
perform audio arithmetic. Compiler contraction and complete-consumer numerical
qualification remain the consumer's responsibility.

This transport guarantees neither zero algorithmic audio delay nor callback
deadline admission. Queueing an audio block can add delay even when callback
execution is short. Keep source sample coordinates, epochs, maximum result age,
stale-result fallback, pitch/formant acceptance and audio rendering policy in the
plugin adapter. Qualify the complete 44.1-kHz/128-frame callback separately;
functional transport tests do not establish audio quality or target throughput.

## Provenance and focused checks

The queue header is copied **unchanged** from the maintained DSP Lab snapshot at
published pin `567bd58a` (Virion workspace `dsp-lab-engine-worker`), source
`src/dsp_lab/include/dsp_lab/rt_spsc_queue.hpp`.
Its SHA-256 is
`122cfddaa6a6bb87eaa6a6fdba75d2f706473da03f29d7c4fd83beb1dad8c70a`.
The new worker composes that queue API; no plugin-local queue copy is required.

```sh
python -m unittest discover -s tests -p test_rt_bounded_worker.py -v
```

The C++ contracts cover ordered/wrapped payloads, full input/output, a deliberately
paused processor and starved consumer, processor failures, explicit worker FP
ownership, stopped/restarted/discarded queues, invalid polling and observed zero
allocations/deletions on successful/full/empty/stopped callback paths. Watchdogs
only prevent test hangs and are not performance acceptance thresholds. The
Python wrapper also compiles/runs the complete example above. Tests need C++17
threads, respect `CXX`/`CXXFLAGS`, and delete their disposable binaries afterward.

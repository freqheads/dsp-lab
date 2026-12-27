# Optional worker CPU placement

Include `<dsp_lab/runtime_thread_placement.hpp>` and use C++17. GNU Linux ARM64
with `_GNU_SOURCE` supports the affinity operations; other platforms expose an
empty/false fallback. Use platform thread linkage such as `-pthread`.

This setup API does not start a worker, change a host callback thread
automatically, reserve CPUs, alter priorities/governors, or establish a
performance result. The consumer owns its threads, optional placement policy,
concurrent-project workload, fallback and acceptance gates.

## Discovery and masks

`captureThreadCpuMask()` snapshots the caller. The GNU Linux ARM64 overload
accepts a known-live `pthread_t`. Read failure returns an empty `ThreadCpuMask`.
`count()`, `contains(cpu)` and `intersected(other)` inspect/intersect snapshots
without system calls. Logical CPU IDs are bounded by GNU `CPU_SETSIZE`.

`discoverDedicatedCpus<MaxWorkers>(requested[, allowed])` retains the existing
requested-count plan. `discoverPerformanceCpuPool([allowed])` returns every
eligible logical CPU in the unambiguous preferred group. Both read sysfs only
during discovery, leave masks unchanged, and use the same topology policy:
complete differing scheduler capacities select the highest group; a known
common model or the A76/A55 model ordering resolves otherwise inconclusive
capacity. Ambiguous or unavailable topology returns an empty result. A
manually constructed `DedicatedCpuPlan` does not validate IDs or uniqueness.

Repeated singleton discovery calls can choose the same first CPU in every
instance. A complete pool lets the OS balance each placed worker across that
group while other instances, tracks, effects and processes can also use it.
No load balance, exclusivity, throughput or callback deadline is guaranteed.

## Lease and restoration

`ScopedThreadCpuAffinity::pin(cpu)` retains singleton placement.
`restrictTo(const ThreadCpuMask& pool)` applies a pool. The GNU Linux ARM64
overloads accept the `pthread_t` of a known-live target. The first successful
placement retains its original eligibility; later assignments cannot retarget
another thread until restoration. A pool is intersected with that original
mask. An empty/disjoint result fails; a supplied pool never expands inherited
eligibility. Success requires exact effective-mask readback.

Each lease has one serialized owner. Keep work quiescent during discovery,
assignment and restoration and keep the target live until its lease is fully
restored/destroyed. Do not race another affinity policy on the same target.
Read/syscall failure returns false; call and check `restore()` after a failed
assignment before accepting ordinary scheduling. `restore()` is idempotent
when no change remains, and reports denied/incomplete restoration, including
cpuset changes. Destruction attempts restoration but cannot report failure;
do not count destruction alone as accepted restoration.

Discovery can allocate through stdio and block on sysfs. Capture, assignment
and restoration use system calls. All operations belong outside the audio
callback. They add no audio queue and prove no consumer latency or sound gate.

```cpp
#include <dsp_lab/runtime_thread_placement.hpp>
#include <thread>

int main() {
    bool restored = true;
    std::thread worker([&] {
        const auto pool = dsp_lab::rt::discoverPerformanceCpuPool();
        dsp_lab::rt::ScopedThreadCpuAffinity lease;
        const bool placed = lease.restrictTo(pool);
        const bool mayRun = placed || lease.restore();
        if (mayRun) { /* Run the worker's bounded work here. */ }
        restored = lease.restore() && mayRun;
    });
    worker.join();
    return restored ? 0 : 1;
}
```

For coordinator-controlled placement, first capture/intersect the workers'
original masks, discover a pool inside their shared eligibility, and use one
lease per explicit worker target. The coordinator's own mask remains unchanged.
Place the worker only through an explicit consumer opt-in; qualify the actual
callback, worker/whole-process CPU, delivery coverage/age and competing current
project before considering a default. Single-instance or per-CPU-selected
results do not qualify a concurrent project.

## Checks and limits

With `DSP_LAB_BUILD_TESTS=ON`, CTest's `dsp-lab-runtime-thread-placement` covers
topology selection and portable fallback. On GNU Linux ARM64 the same source
also exercises live worker singleton/pool readback, no-retarget rules,
restricted/disjoint inherited masks, explicit/destructor restoration and an
unchanged coordinator. A portable pass or ARM cross-compile does not establish
execution of those native affinity paths. No test reserves or isolates a CPU.

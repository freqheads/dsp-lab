# Actual callback thread observations

`<dsp_lab/runtime_thread_observation.hpp>` is an optional C++17 diagnostic header
in namespace `dsp_lab::profile`. It complements the existing
[`ThreadClock` and `Session`](../RUNTIME_PROFILE.md); it adds no clocks, queue,
report/file lifecycle, worker, audio processing, buffering or scheduler changes.
It is not included by the aggregate runtime header and changes no default.

## Callback-side capture

`ThreadObservation observe_current_thread() noexcept` captures the thread that
actually calls it. Place it at the real host callback boundary; a standalone
test host's result is not evidence about an installed application's audio thread.

| Field | Meaning |
| --- | --- |
| `thread_id` | Exact native unsigned 64-bit TID; zero when unavailable. No PID is substituted. |
| `cpu_id` | Current native logical CPU index; -1 when unavailable. |
| `thread_id_valid`, `cpu_id_valid` | Independent explicit validity. CPU0 is a valid successful observation, never an unavailable fallback. |
| `thread_id_error`, `cpu_id_error` | Zero on success; positive platform error code on failure or `ENOTSUP` when unsupported. |

Linux reads the actual `gettid` syscall and `sched_getcpu`. macOS uses
`pthread_threadid_np`; current CPU identification is unsupported and remains
invalid with `ENOTSUP`. Other platforms return unavailable fields, rather than
inventing IDs. Linux CPU/affinity support requires the native scheduler API
declarations/macros to be exposed by the toolchain (normally GNU feature APIs).
The header does not change the application's feature-test macros.

Capture uses fixed values and performs no C++ allocation/deletion, application
locking, retry, file I/O, thread creation or clock reads. Caller `errno` is
preserved. OS queries can enter the kernel or runtime and add diagnostic cost
with no bounded completion guarantee. This is **not a hard real-time primitive**
and belongs in explicitly enabled diagnostic builds. The C++ allocation hook
tests do not intercept every C allocator or kernel operation.

Before/after observations can reveal different endpoint CPUs or TIDs. Equal
endpoint CPUs do not prove the thread never migrated inside the callback;
invalid endpoints establish neither migration nor placement. IDs are native
observations, not cross-platform identities or lifetime tokens. Keep explicit
unknown and changed-thread/context buckets rather than classifying unknown as
CPU0. Record validity/failure totals alongside all callback samples.

## Worker-only scheduling lookup

`LinuxThreadSchedule observe_linux_thread_schedule(std::uint64_t observed_tid)
noexcept` reads scheduling policy, priority and affinity for the **explicit
observed Linux TID**. It never uses the worker's own TID as a fallback and never
sets priority, policy or affinity. Zero is rejected, because Linux's zero-TID
scheduler APIs would otherwise inspect the calling worker. Inputs outside the
positive signed-32-bit Linux `pid_t` range are rejected with `EINVAL`.

| Field | Meaning |
| --- | --- |
| `thread_id` | The exact requested ID, including invalid inputs for diagnostics. |
| `policy`, `priority` | Raw Linux scheduler policy and `sched_priority`; -1 when unavailable. |
| `policy_valid`, `priority_valid`, `affinity_valid` | Independent per-query availability. |
| `policy_error`, `priority_error`, `affinity_error` | Zero or the independent query's positive error code. |
| `allowed_cpus`, `allowed_cpu_count` | Complete ascending CPU list only when affinity is valid. Capacity is 1,024 entries. |

The lookup calls `sched_getscheduler`, `sched_getparam` and `sched_getaffinity`.
An unavailable, exited or inaccessible TID returns each actual query error.
macOS and other platforms report `ENOTSUP`. A native affinity mask too small
for the kernel fails with its actual error; a list exceeding capacity fails
with `EOVERFLOW`. Neither case is reported as a complete truncated mask.
Failed affinity has zero published list entries.

These are separate read-only queries, not an atomic scheduling snapshot. The
thread can exit, its ID can be reused, or external policy can change between
observation and lookup or between queries. Preserve the original callback ID
and timestamps via the existing profiler, lookup validity and errors; this API
does not authenticate thread lifetime or historical scheduling. Even though
the fixed-storage function is `noexcept`, every scheduling lookup belongs on
the worker, never on the audio callback.

## Serialization and composition

Worker-only `write_thread_observation_json(std::ostream&, const
ThreadObservation&)` and `write_linux_thread_schedule_json(std::ostream&, const
LinuxThreadSchedule&)` use the existing profile JSON helpers and a caller-owned
classic-locale stream. They can invoke allocating stream operations and must
never run on the callback. They create no files and no independent reports.
Invalid values are `null`, accompanied by validity and errors. Native integers,
including TIDs above 2^53, are emitted exactly as integers.

An existing `Session` worker can persist the resulting one-object metadata via
`writeSidecarJson(text)`; its fixed, bounded `<session-id>-metadata.jsonl`
sidecar reuses the existing atomic report writer. It does not create another
reporting subsystem. `sessionIdentifier()` and `reportErrorCount()` support
binding and complete failure accounting. See the [profiler contract](../RUNTIME_PROFILE.md)
for the 1 MiB bound, caller JSON responsibility and worker-only lifetime.

Use `ThreadClock::now()` and `Session` audio/core scopes for actual thread CPU
and elapsed wall time. Process CPU remains a separate whole-host quantity.
Diagnostic query/clock overhead is included where placed; do not subtract an
estimated cost or infer an audio scheduler from a process name. Consumer-owned
placement, setting/context mapping, installed-host admission and measurement
policy remain explicit.

[`examples/cpp_thread_observation.cpp`](../../examples/cpp_thread_observation.cpp)
shows capture followed by worker lookup/serialization. It observes `main()`;
it does not claim to run in an actual audio callback. Run the contracts with:

```sh
python -m unittest discover -s tests -p test_runtime_thread_observation.py -v
```

Tests cover actual native IDs, injected large IDs/CPU0, unsupported and failing
queries, explicit observed-TID routing, independent/partial query failures,
affinity capacity, caller errno, no callback C++ allocation/deletion, JSON nulls
and composition with existing `Session`. Actual Linux scheduling execution is
platform-specific; cross-compilation alone is not execution evidence.

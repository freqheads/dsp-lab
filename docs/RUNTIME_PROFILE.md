# Diagnostic runtime CPU profiling

`<dsp_lab/runtime_profile.hpp>` provides opt-in measurements; it does not change
any consumer until that consumer adds explicit scopes. These clocks may enter
the OS and are **not hard real-time production primitives**. Use test builds.

The separate optional [thread-observation API](api/thread-observation.md)
captures actual native callback TID/current CPU with explicit validity, plus
worker-only read-only Linux scheduling/affinity lookup for that observed TID.
It reuses these clocks and sessions; it adds no queue, reports or scheduler
changes. An observed standalone thread is not evidence about the installed
host's audio callback.

## Ownership and lifetime

`dsp_lab::profile::Session<Contexts, Settings, Capacity=1024, Clock=ThreadClock>`
owns a fixed, power-of-two SPSC ring (capacity below 2^31), cumulative/window
statistics and report configuration. `Values` is `array<double, Settings>`.
All actors must stop before destruction. One audio actor calls `audio(frames,
rate)` and the returned scope's `context(id, values)`, `beginCore()`, `endCore()`
and `finish()`. Scope destruction calls finish once. Zero frames/rate records
are ignored; invalid contexts and full queues are counted, never retried.
Queue indices are lock-free uint32 atomics. Audio hooks allocate/free nothing,
take no application locks and do no file I/O. Clock overhead is still real.

One serialized worker owns everything else: `configure(Config)` once,
`worker(Role, context)`, `externalCounter(index,value)`, `drain()`, `service()`
and final `finish()`. Worker scope `finish(events=0)` records a span/event count;
destruction finishes once. `stats(role,context)` returns a worker-owned row;
indices must be valid. `json(recent=false, final=false)` returns finite JSON.
It can allocate and must never run on audio. There is no concurrent reset API.
Use heap storage for large Session instances. No audio delay is introduced.

## Clocks, units and aggregation

The default clock reads monotonic wall and thread CPU nanoseconds on POSIX;
worker-only `processNow()` reads whole-process CPU/wall. Unavailable or backward
clocks produce null percentages and explicit valid/failure counts, never a
fabricated zero CPU result. An injected Clock must expose the same Stamp API.

Roles are audio_callback, nested dsp_core, ui_worker, nested analyzer_update and
profiler_service. Do not sum overlapping roles. CPU/frame budget is 100 * summed
CPU nanoseconds / summed(frames * 1e9 / sample_rate) for valid samples, so variable
block sizes are weighted by duration. Wall deadline overruns and CPU budget
exceedances are distinct. Whole-process CPU includes unrelated host/plugin/UI
work, can exceed 100% of one core, and is not an instance-only measurement.

Raw timings include clock overhead with no subtraction. A callback with nested
core uses eight clock reads. Empty-scope calibration is the mean of 128 pairs
of stamps on the worker; it is a scale indication, not an audio-thread
calibration or a correction. Callback timing excludes final ring publication
and the final CPU-clock-read tail. Window assignment is by worker drain time,
not an exact audio timestamp; a drain holds the read index until the batch is
finished. Queue drops invalidate the representativeness of aggregates.

## Reports and limits

Config owns directory/tag, context/setting/counter labels, interval nanoseconds
(default 5 seconds), retained windows (default 64; maximum 1024), service context.
Invalid configuration throws; service/file errors are caught and counted.
Writes use temporary files + rename on the worker, without fsync. Unsupported
or read-only storage cannot interrupt audio. The previous report remains after
failure. A summary and rotating numbered windows are retained **per session**;
new instances create new session IDs. Export and delete old sessions when no
longer needed. Files from multiple sessions are not automatically deleted.

Reports include build/session IDs, sequence, interval, raw rows, last settings
per bucket, queue/session bytes, drops, errors, clock availability, three caller
counters and deltas. Last settings are not an exact automation trace. Reporting
cost is added after the current report and appears later; the final self-report
tail is excluded. Process snapshots also exclude the current report writer.
No file-size/latency/CPU guarantee substitutes for target-device measurement.

For bounded worker-owned diagnostic metadata, `sessionIdentifier()` returns a
const reference to the configured session ID (empty before configuration), and
`reportErrorCount()` returns the current worker-owned error count.
`writeSidecarJson(const std::string& text) noexcept` atomically overwrites **one**
fixed `<session-id>-metadata.jsonl` file through the existing report writer.
There is no caller filename, path or suffix and no new file rotation. Its limit
`maximumSidecarBytes` is 1 MiB including the newline the writer appends.
Empty/oversized input, a call before configuration, allocation or file failures
return false and increment the existing report-error count. A failed write
does not turn an unavailable observation into valid data. These operations are
serialized-worker-only and may allocate or enter the filesystem; never call
them from audio scopes.

The caller supplies one already serialized **finite JSON object without a
terminating newline**. The writer enforces the nonempty byte bound and adds
the newline; it does not parse or validate JSON. Compose metadata using the
existing serializers, including the optional thread-observation helpers, and
bind it to the session/build. Ordinary reports, clocks, queue behavior and
arithmetic are unchanged. The `.jsonl` extension deliberately keeps the
existing direct `*.json` profile reader compatible; collect and validate this
single metadata object separately instead of relabeling it as a timing row.

```cpp
#include <dsp_lab/runtime_profile.hpp>
#include <memory>
int main(int argc, char** argv) {
    if (argc != 2) return 1; // caller-owned output directory
    using Session = dsp_lab::profile::Session<2, 1, 64>;
    auto p = std::make_unique<Session>();
    Session::Config c; c.directory = argv[1]; c.buildTag = "example";
    c.contextNames = {{"audio", "service"}}; c.settingNames = {{"gain"}};
    c.serviceContext = 1; p->configure(c); // worker
    { auto a = p->audio(128, 48000); a.context(0, {{1.}});
      a.beginCore(); /* owned DSP */ a.endCore(); } // audio actor
    p->finish(); // after audio actor stops
}
```

Runnable: `examples/cpp_runtime_profile.cpp`. Tests cover independent CPU/wall
clocks, weighted budgets, unavailable clocks, SPSC overflow/wrap/concurrency,
no audio allocations, bounded rotation and failed writes.

## Reading exported profiles

`dsp_lab.profiling.read_profile_zip(path, prefix=..., max_files=256,
max_file_bytes=2097152, max_total_bytes=33554432)` reads only direct JSON members
under the caller's explicit relative POSIX directory. No extraction occurs.
It rejects unsafe selected paths, symlinks, duplicate names/keys, nonfinite
numbers, malformed envelopes, empty selections and exceeded bounds. Returned
source/member hashes accompany unmodified parsed reports. This is transport
validation, not proof of report authenticity or experiment quality. Keep the
build manifest with the export to identify binaries/source.

```python
from dsp_lab.profiling import read_profile_zip
from dsp_lab.provenance import write_json
write_json('measurements.json', read_profile_zip(
    'export.zip', prefix='My Plugin/Content/CPU Profiles'))
```

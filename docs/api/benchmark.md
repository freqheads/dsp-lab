# Serial native timing and paired summaries

The existing `<dsp_lab/benchmark.hpp>` helper is for non-real-time experiment
programs. It is deliberately separate from `runtime.hpp` and never changes a
plugin's compiler flags, DSP arithmetic, callback scheduling or latency.
Reusable measurement/statistics live here; workloads, fixtures, reset rules,
hardware transport and acceptance thresholds belong to the consumer.

For an explicitly paced experiment, use the separate optional
[callback cadence API](callback-cadence.md). Its wait precedes measurement;
absolute release timestamps/lateness and an explicit rebase describe elapsed
scheduling. Ordinary batch timing remains unpaced and unchanged.

## Native raw batches

```cpp
#include <dsp_lab/benchmark.hpp>
#include <iostream>

// Configure and allocate the engine/input/output first.
const auto timing = dsp_lab::benchmark::measure_batch(
    [&] { process_one_preallocated_block(); }, 32, 1000);
// Validate finite output and consume its checksum outside the measured batch.
std::cout << timing.wallSeconds << ' ' << timing.cpuSeconds << '\n';
```

`measure_batch(operation, warmup=32, iterations=1000) -> BatchTiming` invokes
the nullary operation `warmup + iterations` times without resetting its state.
Warmup precedes the measured interval. The caller chooses/reset state and
whether automation, silence, preroll, tails or multiple channels are included.
`iterations` must be positive; invalid dimensions throw `std::invalid_argument`
before invoking the operation. Warmup may be zero. Operation exceptions
propagate; the helper never fabricates a successful partial sample.

`BatchTiming` contains raw **total elapsed seconds**, not per-operation means:

| Member | Unit and meaning |
| --- | --- |
| `wallSeconds` | Positive monotonic elapsed seconds from `steady_clock` |
| `cpuSeconds` | Nonnegative process CPU seconds; it can exceed wall time for multithreaded work |
| `iterations` | Positive operation count inside the interval |
| `warmupIterations` | Operation count before the interval |

The CPU clock uses `clock_gettime(CLOCK_PROCESS_CPUTIME_ID)` where available;
otherwise it uses the C++ library's `std::clock` semantics/resolution.
`process_cpu_clock_name()` identifies that choice, and `process_cpu_seconds()`
reads its cumulative seconds. Record the backend and platform; do not equate
different clock implementations. Clock failures, negative/nonfinite elapsed
values and zero-resolution wall time throw `std::runtime_error`. Zero CPU time
is possible for tiny batches on coarse clocks and is retained. Use enough
iterations for the selected clock; no fitted overhead correction is applied.

The wrapper performs no allocation, sorting, reset, locking or I/O in the
measured loop. The supplied operation owns its buffers and can still allocate
or lock; that remains the caller's responsibility. Timer/call/compiler-fence
overhead is included. Compiler fences follow every operation; additionally
consume externally observed output so whole-program optimization cannot remove
the intended workload. No header helper proves a callback's worst-case deadline.
If callback tails matter, record individual callback samples separately.

The original `measure(operation, warmup=32, iterations=1000, repeats=7)` remains
unchanged. It allocates repeat storage outside its measured loops and returns
min/median/max **nanoseconds per operation averaged across each repeat** in a
`Timing` object, plus `iterations` and `repeats`. This differs from the raw
batch seconds above; do not mix those units or mistake repeat averages for
individual callback percentiles.

The complete [synthetic C++ example](../../examples/cpp_benchmark.cpp) compiles
independently and emits one raw JSON sample, consuming and checking its output
after timing. Its workload is a demonstration, not a plugin performance claim:

```sh
c++ -std=c++17 -O2 -I"$(dsp-lab cpp --include-dir)" examples/cpp_benchmark.cpp -o /tmp/dsp-lab-benchmark
/tmp/dsp-lab-benchmark
```

## Python validation and ABBA ordering

The standard-library-only `dsp_lab.benchmark` module starts no command, thread,
timer, host or device. The consumer supplies a serial local/remote runner:

```python
from dsp_lab.benchmark import paired_order, summarize_pairs
from dsp_lab.provenance import write_json, toolchain

pairs = []
for order in paired_order(6):
    # run_once is the consumer's existing explicit local/remote adapter.
    observed = {label: run_once(label) for label in order}
    pairs.append({**observed, 'order': order, 'case': 'declared-case-id'})
report = summarize_pairs(pairs)
write_json('reports/cpu.json', {'dsp_lab': toolchain(), **report})
```

`paired_order(pair_count)` requires a positive integer, excluding bool. It
returns A/B then B/A alternately, using canonical labels `reference` and
`candidate`: two pairs form ABBA. It does not execute those runs or randomize
their order. Keep other CPU-heavy work out of a declared measurement window.

Each run returns a mapping accepted by `validate_sample(sample)`:

```python
sample = {
    'wall_seconds': 0.25, 'cpu_seconds': 0.24, 'iterations': 1000,
    'warmup_iterations': 32,
    'checksum': 'caller-validated-output-sha256',
    'compiler_flags': ['-O2', '-ffp-contract=off'],
}
```

Required fields are positive finite `wall_seconds`, nonnegative finite
`cpu_seconds` and positive integer `iterations` (bool is rejected). Optional
`warmup_iterations` must be a nonnegative integer. Additional metadata and
checksums must be finite JSON values; the result is a detached copy, so changes
cannot mutate the original record. Missing/malformed/nonfinite fields raise
`ValueError`. This validates timing/JSON, not whether output is correct: the
consumer independently validates finite workload output, checksums/quality,
compiler and target identities, comparable inputs and numerical settings.

## Summaries and limits

`summarize_pairs(pairs)` requires at least one explicit pair. Each mapping has
`reference` and `candidate` samples with equal iteration counts and equal
declared warmup counts. Optional `order` names both labels exactly once; other
finite JSON pair metadata is preserved. Mismatches and nonfinite/underflowed
derived wall timings raise `ValueError`, rather than comparing unlike work.

The returned `dsp-lab-paired-timing-v1` mapping retains every raw pair and its
metadata. It divides total seconds only by the explicit iteration count. For
each pair, speedup is `reference / candidate`, and CPU reduction percent is
`100 * (1 - candidate / reference)`; negative reductions expose slowdowns.
The `statistics.wall` and `statistics.cpu` objects each summarize normalized
reference/candidate costs, speedup and reduction percent with count, minimum,
median, maximum and median absolute deviation (`mad`). They supply no confidence
interval, significance test, trimming, retry or pass/fail threshold.

If either CPU total is zero in any pair, the raw pair remains and its CPU
ratio/reduction is `None`; the corresponding summary has `undefined_count > 0`
and `None` statistics. It never silently filters out that pair to improve a
headline result. Wall records remain available. A speedup report alone is not
audio-quality, latency, listening, target-device or deadline acceptance.

Record source/build/input/output hashes, production compiler flags, target/OS,
clock backend, rates/blocks/channels, reset/warmup/automation/tails, process order
and any system load or affinity policy alongside these descriptive statistics.
Use existing `dsp_lab.cpp` build/comparison and `provenance` APIs rather than
reimplementing their mechanisms. Compare complete consumers as well as kernels.

This runnable Python example uses **synthetic records**, without executing a
benchmark or claiming that a candidate is faster:

```python
from dsp_lab.benchmark import paired_order, summarize_pairs

fixtures = {
    'reference': {'wall_seconds': 2.0, 'cpu_seconds': 1.8, 'iterations': 1000},
    'candidate': {'wall_seconds': 1.5, 'cpu_seconds': 1.4, 'iterations': 1000},
}
rows = [{**{name: fixtures[name] for name in order}, 'order': order}
        for order in paired_order(2)]
assert summarize_pairs(rows)['pair_count'] == 2
```

Contract checks (synthetic records and a tiny native API/allocation check;
they do not establish a performance improvement):

```sh
python -m unittest discover -s tests -p test_benchmark.py -v
```

For executable examples using pinned external code generation and FFT libraries,
see the [optional Faust/Signalsmith study](faust.md). It retains failed numeric
gates alongside timings and explains why kernel speedup alone does not qualify
a consumer replacement.

# Exact arithmetic and idle-work helpers

These are opt-in building blocks. They change no existing runtime kernel or
consumer automatically. A faster microbenchmark does not establish audio parity
or target-device deadlines. Keep coefficient design, control cadence and
suspension policy in the consumer.

## Two independent double lanes

Header: `<dsp_lab/runtime_pair.hpp>`; namespace `dsp_lab::runtime`.

`DoublePair()` initializes two zeros. `DoublePair(value)` broadcasts a double;
`DoublePair(left, right)` supplies independent values. Index 0 or 1 reads a
lane (other indices are invalid). Binary `+`, `-`, `*`, `/` operate independently.
`maximum(a,b)` implements `a < b ? b : a` per lane, matching `std::max` ties and
unordered comparisons, including signed zero and NaN payload selection.
Arithmetic NaN payload propagation otherwise follows the platform.

Clang/GCC use a 16-byte compiler vector; other compilers or
`DSP_LAB_FORCE_SCALAR_PAIRS` use scalar lane equations. This does not guarantee a
particular instruction on every target: ARM32 can lower double lanes to scalar
operations. No caller alignment, heap allocation, locks, I/O, state or latency
is introduced. Preserve compiler contraction, reassociation and denormal flags.
Operator boundaries matter: composing separate multiply/add operators does not
promise the same contraction as a single scalar compound expression. Compare
the complete consumer at its production settings.

## Exact zero-input fixed points

Header: `<dsp_lab/runtime_idle.hpp>`.

`ExactZeroInputCache<Input, Result=Input>` accepts a floating-point Input and a
trivially copyable Result. Construction is invalid. `observe(input, before,
after, result)` certifies a fixed point only for positive zero input and
byte-identical trivially copyable State objects. All recurrence state must be
included; indeterminate padding can prevent a useful certificate. `canReuse(x)`
reports whether that same positive-zero input can reuse `output()` without
changing state. `output()` is meaningful only after a certificate; `valid()`
reports it. `invalidate()` clears the certificate.

The caller **must invalidate** after nonzero input is processed or whenever
state, coefficients, sample rate, arithmetic/denormal policy or any other
recurrence dependency changes. This helper does not observe those changes.
Never certify from output amplitude alone. There is no dB threshold, tolerance,
tail truncation, state extrapolation or assumed bypass behavior. A filter that
continues to evolve remains active, even when inaudible. All methods are
bounded, noexcept, allocate nothing, perform no I/O and add no latency. One
serialized owner must manage each cache.

```cpp
#include <dsp_lab/runtime_pair.hpp>
#include <dsp_lab/runtime_idle.hpp>
#include <array>
#include <cassert>
int main() {
    using namespace dsp_lab::runtime;
    const DoublePair gain(0.5, 0.25), signal(0.8, -0.8);
    const auto output = gain * signal;
    assert(output[0] == 0.4 && output[1] == -0.2);
    ExactZeroInputCache<double> idle;
    const std::array<double, 2> before{{0., 0.}}, after{{0., 0.}};
    idle.observe(0., before, after, 0.);
    assert(idle.canReuse(0.) && idle.output() == 0.);
    idle.invalidate(); // Before any dependency/state change.
}
```

The runnable copy is `examples/cpp_runtime_performance.cpp`. Tests exercise
vector/scalar policies, independent lane equations, signed zero/NaN selection,
changed state and invalidation; they do not qualify every consumer.

## Serial A/B process timings

`dsp_lab.cpp.benchmark_programs(source, reference_includes, candidate_includes,
compiler='c++', flags=..., arguments=(), repetitions=5, warmups=1, timeout=120)`
compiles one finite deterministic workload against two include sets. By default only
include paths differ; explicit candidate_flags can select another compiler recipe. It discards warmups, alternates measured run order and
returns every wall duration/order, medians, reference/candidate median speedup,
stdout hashes, build commands and compiler/source provenance. Counts must be
integers (at least three repetitions, nonnegative warmups); timeout is positive
finite seconds per compile/run. Nondeterministic stdout is rejected. Compiler,
process and timeout failures propagate; scratch binaries/output are cleaned.

```python
from pathlib import Path
from dsp_lab.cpp import benchmark_programs
report = benchmark_programs(
    Path('my_finite_workload.cpp'), ['/path/to/reference/include'],
    ['/path/to/candidate/include'], flags=['-std=c++17', '-O3', '-ffp-contract=off'],
    arguments=['10000'], repetitions=7)
print(report['speedup'], report['stdout_equal'])
```

Run without concurrent workloads. Wall time includes process startup, teardown
and scheduling; it is not per-callback CPU, worst-case deadline, or MPC timing.
`stdout_equal` only compares the caller's deterministic result stream. Use a
separate full-output/observer oracle and actual target-device measurements.

## Explicit compiler-policy comparisons

`compare_programs` and `benchmark_programs` accept optional `candidate_flags`.
Omitting it preserves the existing behavior: identical flags on both builds.
Supplying it replaces the candidate's entire flag list, and both exact compiler
argv arrays remain in the report. Preserve the intended floating-point rules in
both lists. A timing gain is independent of full audio/observer equality.

`run_mpc_build(..., optimization=None)` preserves the SDK's flags. Optional
`O1`, `O2`, `O3`, `Os` or `Oz` selects release optimization after
`Builder.common_flags()` assembles its flags, so an SDK-appended `-O2` cannot
silently override the request. Debug remains the SDK's `-O0` recipe. Unknown
policies, missing Builder interfaces and unsafe assembled math flags fail.
Only the freshly imported module is adapted; no SDK file is edited. This is a
setup-time API with no runtime state, audio delay or native dependency. Measure
on the target device: larger optimized code can hurt instruction-cache behavior.

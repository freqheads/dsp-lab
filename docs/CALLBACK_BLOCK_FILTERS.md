# Experimental delayed-last block biquad

`<dsp_lab/runtime_filters.hpp>` adds this in-place recurrence kernel:

```cpp
template<class T>
void biquadDf1DelayedLastBlock(
    T* samples, std::size_t count,
    T b0, T b1, T b2, T a1, T a2,
    T& previousInput, T& delayedInput,
    T& delayedOutput, T& previousOutput) noexcept;
```

The five coefficients are normalized (`a0 = 1`), dimensionless and held for this
call. Sample and history units belong to the caller. Each step evaluates:

```text
delayed = b2*x2
direct = b0*x
previous = b1*x1
feedback = a2*y2 + a1*y1
y = ((direct + previous) - feedback) + delayed
x2 = x1; x1 = x; y2 = y1; y1 = y
```

This explicit delayed-term-last arithmetic is distinct from the existing
`grouped` biquad law. It does not factor, fuse or reassociate these operations.
Compile the complete consumer with strict floating point, contraction disabled
and its established denormal policy. Clang also receives a local contraction-off
pragma. Scalar `double` and the existing independent-lane `DoublePair` are used
and tested by this candidate; no arbitrary numeric backend is qualified.

`samples` contains at least `count` writable elements. History references must
refer to distinct initialized objects and must not alias the sample storage.
A null sample pointer is allowed only for `count == 0`, which preserves history.
Caller-owned coefficients/history persist between callbacks; prepare/reset and
coefficient update cadence remain with the caller. The kernel neither allocates
nor frees memory, locks, throws, sanitizes nonfinite values, suppresses tails,
clamps results or introduces buffering latency. Invalid/overflow containment
remains the consumer's explicit policy. Instances/state are serialized by the
caller. Coefficients and every history/intermediate retain `T` precision.

```cpp
#include <dsp_lab/runtime_filters.hpp>
#include <array>
int main() {
    std::array<double, 3> samples{.25, -.5, .125};
    double x1=0., x2=0., y2=0., y1=0.;
    dsp_lab::runtime::biquadDf1DelayedLastBlock(
        samples.data(), samples.size(),
        .5, -.8, .3, -.6, .2, x1, x2, y2, y1);
}
```

Build against this candidate's headers with C++17 and `-fno-fast-math
-ffp-contract=off`. This is local experimental source, not a published immutable
pin. Focus retains its crossover topology, section coefficients, 32-sample local
tile limit, exact idle certificate, pointer-overlap fallback and callback clocks.
Its local arrays are discarded at return; there is no persistent audio buffer.

The preserved e01 scalar/kernel and full-bank state probes, later DoublePair
full-bank/full-engine probes, 16-case control grid, ASan/UBSan and actual native
checks are separate evidence. Their complete source/compiler hashes are retained
in the CPU campaign. These checks qualify the declared cohort rather than every
compiler, arbitrary nonfinite SIMD payload behavior or MPC CPU savings.

# Same-support period residuals (experimental C++17)

Include `<dsp_lab/runtime_period_residual.hpp>` explicitly. This stateless
comparison evaluates two caller-supplied positive periods against exactly the
same reference samples. It does not select a period, estimate a fundamental,
filter audio, adjust gain, fit a delay or own a history/interpolator. Existing
runtime headers and ordinary defaults are unchanged.

```cpp
namespace ex = dsp_lab::runtime::experimental;

enum class PeriodResidualStatus {
    usable, invalidArguments, readFailure, nonfiniteSample,
    numericalFailure, zeroReferenceEnergy
};

struct PeriodResidualComparison {
    PeriodResidualStatus status;
    double referenceEnergy, shortSquaredError, longSquaredError;
    double normalizedShort, normalizedLong;
    std::size_t completedPairs, readCalls;
    bool usable() const noexcept;
};

template<std::size_t MaximumPairs, class Read>
PeriodResidualComparison comparePeriodResiduals(
    Read& read, const double* referenceAges, std::size_t pairCount,
    double shortPeriodSamples, double longPeriodSamples,
    double maximumReadableAge) noexcept;
```

## Coordinates, input lifetime and work bound

All ages and periods use **samples**, not seconds. Age increases into the past.
`Read` must implement exactly `bool(double age, double& output) noexcept`.
Returning true promises that it wrote a finite scalar at the requested age;
the scorer checks finiteness itself. It never rounds, clamps or advances a
requested age. Both periods must be finite and strictly positive; their order
is not constrained or silently sorted.

`MaximumPairs` is a positive compile-time bound no greater than
`SIZE_MAX/3`; `pairCount` is in `[1, MaximumPairs]`. `referenceAges` points to at
least that many finite, nonnegative doubles. Their order and spacing are
explicit caller policy: repeated or unsorted ages are allowed and retain their
weight. The pointer, its values, reader and referenced signal must stay alive
and unchanged for the whole call. Serialize any history mutation with scoring.
The reader may update diagnostic counters; it must independently satisfy any
real-time allocation, blocking and I/O requirements.

`maximumReadableAge` is a finite, nonnegative **geometric bound**. Every
reference age and each age-plus-period must lie within it. Each rounded
age-plus-period must also be finite and strictly greater than its reference
age. All coordinates are preflighted before any reader call. This does not
prove that interpolation support is written, an owner/epoch is current, or the
reader's minimum age is valid. Those checks remain in `Read`, which must refuse
unsupported reads. A declared bound must never substitute for observed history.

On valid geometry the order is reference, short-delayed, long-delayed for each
pair in caller order. There are at most `3*pairCount` reader calls. Processing
stops at the first read, sample or arithmetic failure. `readCalls` includes the
failed attempt; `completedPairs` counts pairs with all three finite samples and
finite accumulated sums. Input validation is `O(pairCount)`; scoring is
`O(pairCount)` plus the caller reader's cost. Reader work is not bounded by this
helper beyond the call count.

## Arithmetic and errors

With `x=read(age)`, `xs=read(age+shortPeriodSamples)` and
`xl=read(age+longPeriodSamples)`, sequential binary64 accumulations in caller
order compute:

```text
E  = sum(x*x)
Es = sum((x-xs)*(x-xs))
El = sum((x-xl)*(x-xl))
normalizedShort = Es / (2*E)
normalizedLong  = El / (2*E)
```

The **same** reference energy appears in both denominators. Neither candidate
receives its own delayed-signal energy normalization. There is no mean/DC
removal, gain, phase or time fitting, compensated reduction or score clamping.
A score may exceed two. A common amplitude scale ideally cancels in the
normalized scores; the returned unnormalized energies still record that scale.
Caller rounding/contraction and ordinary double underflow affect arithmetic.
Fast/finite-only math is rejected at compile time. The function does not change
rounding/denormal modes; ordinary operations can change FP exception flags.

- `invalidArguments`: null/empty/oversized span, invalid period/bound or any
  unsupported geometric coordinate. No source reads occur.
- `readFailure`: a reader returned false, including unwritten interpolation
  support or an invalidated history owner.
- `nonfiniteSample`: a reader returned true with NaN/infinity or without writing
  the initialized NaN output.
- `numericalFailure`: accumulated energy/error, the common denominator or a
  normalized score is nonfinite.
- `zeroReferenceEnergy`: reference energy is zero, including square underflow.
- `usable`: all reads and arithmetic succeeded with a finite positive reference
  energy and finite common denominator/scores.

Every numeric energy/score field stays NaN on **any** failure. Only status and
work counts are meaningful then. Failed reads are not zero-error evidence, and
there is no automatic fallback. There is no state, preparation or reset within
the scorer, allocation, locking, I/O or output queue. The caller resets its own
reader/history and handles unavailable comparisons.

## Runnable analytic example

```cpp
#include <dsp_lab/runtime_period_residual.hpp>
#include <array>
#include <cmath>
#include <cstdio>

int main() {
    namespace ex = dsp_lab::runtime::experimental;
    std::array<double, 3> ages{{0., 1., 2.}};
    auto read = [](double age, double& out) noexcept {
        out = std::exp2(age);
        return true;
    };
    const auto r = ex::comparePeriodResiduals<3>(
        read, ages.data(), ages.size(), 1., 2., 4.);
    if (!r.usable()) return 1;
    std::printf("%.1f %.1f\n", r.normalizedShort, r.normalizedLong);
    return r.normalizedShort == .5 && r.normalizedLong == 4.5 ? 0 : 2;
}
```

Save as `example.cpp`, then compile using installed headers:

```sh
c++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off \
  -I"$(python -m dsp_lab cpp --include-dir)" example.cpp -o example
./example
```

The output is `0.5 4.5`: different delayed gains are not fitted away.
The authored contract test includes this analytic calculation, fractional
sinusoids, source/read bounds, failure transactions and allocation observations.

## Interpretation limits

This mechanism adds no audio buffering, but that is not zero acquisition or
monitoring latency. Older interpolation support can increase evidence age.
Choosing support/cadence, interpolation, thresholds, source readiness and voice
or other signal-specific decisions remains consumer policy. Finite support,
interpolation error, noise, time variation, aliasing and inaccurate candidate
periods can change both residuals. The helper supplies **no physical
interpolation-error or unmodeled-contamination bound**. A small residual at an
integer multiple of a true period does not prove a lower fundamental. Kernel
contract tests do not establish consumer accuracy, sound quality, callback
deadlines or host/device behavior.

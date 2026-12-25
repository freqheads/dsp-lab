# Bounded crossing-period evidence (C++17)

Header: `<dsp_lab/runtime_period_hints.hpp>`; namespace: `dsp_lab::runtime`.
Include it explicitly and link `DSPLab::runtime`, or use the include directory
described in [the C++ guide](../CPP.md). This is an optional evidence helper,
not a fundamental-frequency detector. Existing headers and Rolling YIN do not
change. There is no audio output, audio queue, channel policy, input filter,
pitch-family selector, automatic level tracking or latency compensation.

Repeated crossings can belong to harmonics, noise or a waveform's internal
structure. A perfectly repeated waveform also repeats at integer multiples of
its period. The helper exposes separate crossing consistency and waveform
agreement for several candidates, including those multiples. Neither score is
a voiced decision, calibrated probability, octave-certainty measure or sound
quality claim. The consumer chooses input shaping, bounds, support thresholds,
candidate interpretation, smoothing and any resulting audible behavior.

## Runnable example

```cpp
#include <dsp_lab/runtime_period_hints.hpp>
#include <cmath>
#include <cstdio>

int main() {
    namespace rt = dsp_lab::runtime;
    rt::CrossingPeriodConfig config;
    config.sampleRate = 48000.;
    config.minHz = 65.;
    config.maxHz = 1000.;
    config.maxCrossingHz = 4000.;
    config.center = 0.;
    config.hysteresis = .01; // Absolute input units, selected by the caller.
    rt::CrossingPeriodHints hints;
    hints.prepare(config); // Validation and allocation outside processing.
    for (int n = 0; n < 2400; ++n)
        hints.push(.2 * std::sin(6.283185307179586 * 800. * n / 48000.));
    const auto& evidence = hints.result();
    for (std::size_t i = 0; i < evidence.candidateCount; ++i) {
        const auto& c = evidence.candidates[i];
        std::printf("multiple %zu: %.3f Hz; crossing %d; waveform %d / %.6f\n",
            c.periodMultiple, c.frequencyHz, c.crossingSupported,
            c.waveformReady, c.normalizedDifference);
    }
}
```

Compile as C++17 with the consumer's established floating-point settings.
Fast-math/unsafe reassociation are not supported. Ordinary Clang contraction
`off` and `fast` recipes are covered by behavioral tests; the helper makes no
bit-parity claim across compilers or platforms. It changes no compiler flags
outside itself and does not alter the consumer's denormal policy.

## Configuration and ownership

`prepare(const CrossingPeriodConfig&)` validates and allocates before replacing
existing configuration/history. Invalid arguments throw `std::invalid_argument`;
an overflowing or over-budget history throws `std::length_error`; ordinary
vector allocation/length errors propagate. Failure preserves the previous
prepared state. Successful preparation resets the stream. There are no runtime
configuration setters. The class is neither copyable nor movable; each instance
exclusively owns its storage. Serialize all calls on an instance.

| Field (default) | Units and bounds |
| --- | --- |
| `sampleRate` (`48000`) | Positive finite input samples/second; no rate conversion. |
| `minHz`, `maxHz` (`65`, `1000`) | Candidate-frequency bounds, `0 < minHz < maxHz <= sampleRate/2`. Candidates span `sampleRate/maxHz .. sampleRate/minHz` input samples. |
| `maxCrossingHz` (`4000`) | Maximum accepted same-polarity crossing rate, `maxHz .. sampleRate/2`. Faster intervals clear support; the helper does not accept every Nth crossing to manufacture an allowed period. A fast crossing period may still propose in-range integer multiples. |
| `center` (`0`) | Finite crossing center in input units. No DC estimate is inferred. |
| `hysteresis` (`.01`) | Strictly positive finite input excursion from `center`. A rising crossing must first visit `center-hysteresis`, cross the center and then reach `center+hysteresis`. Falling reverses the signs. Signals below this excursion cannot produce evidence. |
| `polarity` (`CrossingPolarity::rising`) | `rising` or `falling`. Both endpoints of an interval use the same polarity. |
| `intervalHistory` (`3`) | Number of newest accepted intervals retained, `1..64`. |
| `requiredIntervals` (`2`) | Required retained intervals for `crossingSupported`, `1..intervalHistory`. Two intervals require three accepted crossings. |
| `relativeIntervalTolerance` (`.1`) | Largest relative deviation from the retained mean for crossing support, finite `(0,1]`. This is caller policy, not a learned certainty threshold. |
| `periodBoundToleranceSamples` (`.001`) | Explicit input-sample margin around crossing/candidate period bounds, finite `[0,1]`. It accommodates fractional-crossing interpolation error at a configured endpoint. Candidates within the margin are snapped to the exact bound; larger violations are rejected. |
| `maxPeriodMultiple` (`4`) | Test multipliers `1..N`, where `N` is `1..8`. All in-range candidates are returned in multiplier order; none is selected as F0. |
| `verifyWaveform` (`true`) | Enable bounded past-waveform comparison. False allocates no waveform ring and leaves waveform evidence unavailable. |
| `comparisonPeriods` (`1`) | Desired comparison-window length in candidate periods, finite `(0,64]`. |
| `minComparisonPairs`, `maxComparisonPairs` (`16`, `1024`) | Comparison-pair window caps, `2 <= min <= max <= 4096`. Required pairs are `clamp(ceil(periodSamples*comparisonPeriods), min, max)`. |
| `maxHistorySamples` (`16384`) | Explicit storage/history budget, at least 4 and no greater than `SIZE_MAX/4`. Preparation rejects a required extent over this budget rather than silently shortening support. |

With verification, storage contains exactly
`ceil(sampleRate/minHz) + maxComparisonPairs` doubles. Crossing-only mode stores
no waveform samples but still validates its longest crossing history against
`maxHistorySamples`. A fixed 64-double array retains intervals. Defaults allocate
1763 waveform samples at 48 kHz. `historyCapacity()` returns the actual waveform
ring length; it is zero when unprepared or verification is disabled.

## Optional caller-owned verification scratch

The distinct opt-in entry point can reuse intermediate values within each waveform
verification; ordinary `push(double)` remains the default. It adds no class
storage, configuration, input/history delay or persistent cache:

```cpp
struct CrossingVerificationPair { double newest; double delayed; };
struct CrossingVerificationScratch {
    CrossingVerificationPair* pairs = nullptr;
    std::size_t capacity = 0; // Pair records, not doubles or bytes.
};
const CrossingPeriodResult& pushWithVerificationScratch(
    double sample, CrossingVerificationScratch scratch) noexcept;
```

Allocate at least `config.maxComparisonPairs` writable pair records during setup
and pass the view on each call that should use it. A null pointer or a capacity
below that configured maximum selects the complete literal verifier for the
whole call, even when an individual candidate would fit. Support is never
shortened. Alternating ordinary, cached and fallback calls is permitted. A
disabled verifier or an unprepared helper does not access scratch.

GCC-compatible non-Clang compilation selects the complete literal verifier and
leaves scratch untouched even when its capacity is sufficient. This fallback
retains the established arithmetic after the cached implementation failed exact
Linux GCC qualification; supplying scratch does not guarantee its use.

```cpp
std::vector<dsp_lab::runtime::CrossingVerificationPair> pairs(config.maxComparisonPairs);
hints.prepare(config);
const dsp_lab::runtime::CrossingVerificationScratch scratch{pairs.data(), pairs.size()};
hints.pushWithVerificationScratch(.1, scratch);
```

The [complete runnable example](../../examples/cpp_crossing_verification_scratch.cpp)
uses 44.1 kHz and performs no processing allocation. The caller must keep the
storage aligned, live, writable, exclusive and nonoverlapping with the helper,
its history and its result for the whole call. An advertised capacity must be
real. The helper retains no pointer, so reprepare/reset requires no scratch
clearing; every used pair is written before reading. Scratch contents after any
call are unspecified and must not be interpreted as history or evidence. Sharing
one view concurrently is invalid even across otherwise independent helpers.
`historyCapacity()` continues to report only the waveform ring. Pair payload is
two doubles per configured maximum: 16 KiB at the default 1024, up to 64 KiB at
4096 on a binary64 target. Allocation failures belong to caller setup and do not
change the helper's transactional `prepare` contract.

For each candidate on the cached backend, the scale pass stores raw
newest/interpolated pairs. The mean pass stores their normalized values; the final pass uses the completed
common mean. The interpolation expression, integer-lag extra-read guard,
ascending reduction order, normalizing divisions, differences, energies and
readiness/early returns retain their original order. No values survive across
candidates or pushes. No reciprocal approximation, vector reduction, FP control
change, clock, reset work or automatic enablement is introduced.

The cached final reduction uses a Clang-local vectorization/interleaving hint
to retain the scalar recurrence's contraction tree. The caller's production
contraction setting, including `off`, remains in force; no explicit FMA is
substituted. GCC-compatible non-Clang frontends use the literal fallback rather
than this cached reduction. Other compilers require their own exact qualification.

Materializing doubles changes compiler context and reduces repeated arithmetic.
Same-platform exact contract tests do not imply cross-compiler equality,
identical FP trap/event sequences, consumer sound preservation or throughput.
Preserve the consumer's contraction/denormal settings and qualify its complete
algorithm before promotion. No timing or callback deadline is established by
this API.

## Fractional crossings and evidence updates

`push(double)` accepts each chronological sample and returns a const reference
to the cached `CrossingPeriodResult`. Copy the result if it must survive another
push. `result()` returns the same cache; `prepared()` reports configuration.
Unprepared pushes do nothing. All accepted input samples, including silence,
advance the one-based `samplesSeen` counter; an invalid-input reset discards the
invalid sample. At the practically unreachable `UINT64_MAX` count, the next
valid push resets history/counters before accepting the sample.

The Schmitt excursion arms one crossing. At a center sign change the helper
records linear interpolation of the adjacent samples. It publishes that timing
only after the opposite hysteresis excursion confirms it, potentially several
samples later. A return to the arming excursion discards an unconfirmed center
crossing. No future sample is accessed; confirmation is an explicit additional
wait. The interval uses the fractional center times, not confirmation times.

`crossingEndingSample` is the one-based count of the later sample bracketing
the most recent confirmed center crossing. Its zero-based fractional sample
coordinate is `crossingEndingSample - 2 + crossingFraction`. Fraction is `[0,1]`.
The integer/fraction representation avoids subtracting large floating absolute
timestamps. These crossing fields retain their last event when evidence expires;
`crossingDetected` is true only on the push that confirms a crossing.

`lastIntervalSamples` is the latest valid interval. `meanIntervalSamples` is the
arithmetic mean of up to `intervalHistory` newest intervals, `intervalCount`
their count, and `relativeIntervalSpread` their maximum absolute deviation
divided by the mean. Out-of-rate or overly long intervals clear interval and
candidate support and establish a fresh crossing baseline. With no confirmed
crossing for more than `ceil(sampleRate/minHz)+1` samples since the last
confirmation, cached interval/candidate evidence expires. Crossing arming may
continue; stale candidates cannot persist through indefinite silence.

`updated` is true only when a confirmed crossing or expiry changes evidence.
Between those events, candidate values, waveform scores and readiness retain
their last-update values; `samplesSeen` continues advancing. Waveform evidence
is computed on the most recent samples available at confirmation, not at the
earlier fractional center timestamp. Callback boundaries have no effect.

## Candidates and adaptive past support

`candidateCount` is `0..8`; only that prefix of the fixed `candidates` array is
meaningful. For each in-bounds `meanIntervalSamples * periodMultiple`:

| Candidate field | Meaning |
| --- | --- |
| `periodSamples`, `frequencyHz`, `periodMultiple` | Candidate period, `sampleRate/periodSamples`, and the original crossing-interval multiplier. |
| `supportingIntervals` | Number of retained base crossing intervals. This is not a count of independently observed multiple-length periods. |
| `crossingSupported` | `supportingIntervals >= requiredIntervals` and relative spread `<= relativeIntervalTolerance`. It says nothing about waveform agreement, voicing or F0. |
| `crossingConfidence` | `min(1, intervalCount/requiredIntervals) * max(0, 1-spread/tolerance)`. A deterministic support/consistency score, also exposed before enough intervals exist. |
| `requiredComparisonPairs` | Capped adaptive comparison-window length in pairs. Zero when verification is disabled. |
| `requiredHistorySamples` | `requiredComparisonPairs + ceil(periodSamples)`. Zero when disabled. This full past support must already have arrived before comparison. |
| `comparedPairs` | Zero until full support is available, then the exact required pair count. It can be nonzero with `waveformReady=false` if the compared samples have zero AC energy. |
| `waveformReady` | The full past support exists and the AC-normalized difference has finite nonzero normalization energy. It is not a match decision. False when disabled or unavailable. |
| `normalizedDifference` | Sum of squared pair differences divided by the two windows' joint AC energy, bounded `[0,2]`. NaN when unavailable. |
| `waveformConfidence` | `max(0,1-normalizedDifference)` when ready; otherwise zero. Waveform agreement alone leaves integer-multiple ambiguity. |

For period `p = floor(p)+f`, each newest sample `x[n-j]` is compared with the
linear interpolation of already observed `x[n-j-floor(p)]` and (only for `f>0`)
`x[n-j-floor(p)-1]`. There are no zero-padded/unwritten comparisons or future
reads. Values are scaled by the largest magnitude in both windows and then a
single common mean is removed before accumulating differences and energies.
This prevents a constant DC offset from falsely raising waveform agreement;
it does not change the caller-configured center or crossing acquisition.
Fractional linear interpolation is approximate and can leave error on a
stationary noninteger-period waveform.

Verification length is adaptive within the caller's caps. It does not require
the whole lowest-frequency window before considering a short period, nor prove
that a short observation has captured a missing fundamental. A `maxComparisonPairs`
cap smaller than a long period reduces waveform support, explicitly visible in
the returned fields. Integers times a pure sine period can all score highly.

At 48 kHz with defaults, synthetic 1000-Hz sine probes first obtained supported
crossing and waveform evidence after 104–146 observed samples across the tested
phases/levels/DC/polarities; 65-Hz probes required 1577–2229. These are synthetic
test observations, not universal acquisition deadlines or audio latency. By
comparison, the unchanged Rolling YIN API requires `W+lastLag+1` observed
samples before its complete configured curve is ready (1251 for `W=512`,
65–1000 Hz at 48 kHz). Lower tones need longer repeated-cycle evidence here.

## Reset, numeric and processing bounds

`reset()` clears ring contents, crossings, intervals, counters and results while
retaining configuration and all storage. It allocates nothing. Nonfinite input,
nonfinite `sample-center`, or either magnitude exceeding `sqrt(DBL_MAX)/16`
causes the same reset and discards that input; ordinary samples are not clipped.
Scaling before verification arithmetic limits intermediate range; extremely
small samples remain subject to the consumer's underflow/denormal behavior.

Ordinary push without a crossing is `O(1)`. At a crossing, work is bounded by
`O(intervalHistory + maxPeriodMultiple*maxComparisonPairs)`; verification makes
three bounded passes and includes linear interpolation. Reset and invalid-input
reset cost `O(historyCapacity+64)`. Prepare uses the same bounded storage plus
temporary replacement storage. Processing, reset and queries allocate no memory,
acquire no locks, perform no I/O and throw no exceptions. Bounded work is not a
CPU measurement or a real-time deadline guarantee. Test the complete consuming
algorithm and preserve its established arithmetic settings.

## Behavioral checks

Run `python -m unittest discover -s tests -p test_runtime_period_hints.py -v`,
or enable `DSP_LAB_BUILD_TESTS` in CMake and run the
`dsp-lab-runtime-period-hints` CTest. Contracts cover 65/80/110/220/400/800/1000-Hz
sines, phase/DC/amplitude/polarity changes, explicit threshold and crossing-rate
rejection, fractional confirmation timing, insufficient past history, missing
fundamentals, noise and integer-multiple ambiguity, an independent full-history
long-double waveform oracle after many ring wraps, reset/rate changes,
nonfinites, 1/37/128/511-sample callback partitioning and no processing allocation.
No commercial input, vocal recording, plugin rendering, listening or target-device
qualification is used in these contracts.

The optional scratch gate runs with
`python -m unittest discover -s tests -p test_runtime_period_hints_cache.py -v`.
It reconstructs and hashes the unchanged v29 header, then compares default,
cached, null, short and alternating calls against that compiled reference.
Checks include all eight candidate slots and raw double bits, complete private
state, FP boundaries, FZ0/FZ1 on native ARM, pair caps, integer/fractional reads,
allocation/failure controls and the runnable example. An injected inactive-slot
bit fault must fail. The fixture reports `verification_backend` and
`verification_uses_scratch`: the cached backend must demonstrate positive scratch
writes, while `literal-gcc-fallback` must leave scratch untouched. A backend
selection report alone does not establish compiler qualification. These are
kernel preservation checks, with no timing or complete-consumer admission.

Return to [runtime APIs](../RUNTIME_DSP.md).

The [validation record](../validation/period-hints.json) retains source hashes,
the synthetic acquisition observations, checks and qualification limits.

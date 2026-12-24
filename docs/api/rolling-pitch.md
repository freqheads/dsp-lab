# Rolling YIN pitch analysis (C++17 prototype)

Header: `<dsp_lab/runtime_pitch.hpp>`; namespace: `dsp_lab::runtime`.
This is an opt-in analysis block. Include its header explicitly; existing
runtime classes and plugin defaults do not change. It has no audio output,
audio queue, automatic input filter, resampler, channel mixer or pitch corrector.
In particular, an analysis band beginning at 600 Hz does not imply a 600 Hz
fundamental: a harmonic signal can have a lower missing fundamental.

The block maintains squared differences incrementally on every sample rather
than recomputing a complete comparison window at each estimate. A caller may
request a fresh estimate every sample, but update cadence is distinct from
history acquisition, pitch accuracy and any consuming audio algorithm's delay.
It does not guarantee acquisition or correct audible processing within 1 ms
or 2 ms.

## Prepare and use

```cpp
#include <dsp_lab/runtime_pitch.hpp>
#include <cmath>
#include <cstdio>

int main() {
    namespace rt = dsp_lab::runtime;
    rt::RollingYinConfig config;
    config.sampleRate = 48000.;
    config.minHz = 65.;
    config.maxHz = 1000.;
    config.windowSamples = 256;
    config.threshold = .15;
    config.silenceRms = 1.e-6;
    config.estimateCadence = 1;
    rt::RollingYin tracker;
    tracker.prepare(config); // Validation/allocation: outside the callback.
    for (int n = 0; n < 12000; ++n) {
        const double sample = .1 * std::sin(6.283185307179586 * 220. * n / config.sampleRate);
        tracker.push(sample); // All chronological samples, including silence.
    }
    const auto estimate = tracker.result();
    if (!estimate.voiced) return 1;
    std::printf("%.3f Hz at sample %llu\n", estimate.frequencyHz,
                static_cast<unsigned long long>(estimate.estimateSample));
}
```

Link the existing `DSPLab::runtime` CMake interface target, or use the installed
include directory described in [the C++ guide](../CPP.md). Compile the example
as C++17 with Clang or GCC. A private rounded-square helper materializes each
squared term through a local volatile double before the compensated addition
or removal. This rounding barrier prevents fusion into TwoSum even when the
consumer requests `-ffp-contract=fast`; a Clang pragma alone was insufficient
under that explicit setting. Clang also requests function-local
`clang fp contract(off)` for rolling updates and compensated addition. GCC
scopes `fp-contract=off` to these class definitions with
`push_options`/`pop_options`. The header does not change the consumer's
contraction policy for code outside the block. The local volatile scalar is not
shared state, synchronization or an audio queue.
Materializing rounded terms can affect generated instructions and CPU cost;
numerical contract checks do not establish a performance improvement. Measure
the final header in the complete consumer before making a CPU claim.

Do not enable fast-math, unsafe reassociation or transformations that discard
compensated-arithmetic ordering. Local contraction controls do not make those
broader settings safe. Preserve the consumer's other floating-point and
denormal policies when recording measurements. MSVC and other compilers are
not supported by this prototype: the opt-in header rejects them until an
equivalent local arithmetic policy and its behavioral checks are qualified.

## Configuration

```cpp
struct RollingYinConfig {
    double sampleRate = 48000.;
    double minHz = 65.;
    double maxHz = 1000.;
    std::size_t windowSamples = 256;
    double threshold = .15;
    double silenceRms = 1.e-6;
    std::size_t estimateCadence = 1;
};
```

| Field | Meaning and bounds |
| --- | --- |
| `sampleRate` | Positive finite input sample rate in Hz. No rate conversion occurs. |
| `minHz`, `maxHz` | Finite search limits, `0 < minHz < maxHz <= sampleRate/2`. The interval must contain an integer lag. |
| `windowSamples` | At least two comparison pairs per lag. This is neither an FFT size nor a host block size. |
| `threshold` | Strict CMND crossing threshold in `(0,1)`; lower values require stronger periodicity. |
| `silenceRms` | Finite nonnegative linear RMS threshold on the newest comparison window; `rms <= silenceRms` is unvoiced. There is no implicit DC removal or amplitude normalization. |
| `estimateCadence` | Positive number of input samples between estimates after the first ready estimate; default one. Difference histories still update on every sample. |

`prepare(config)` validates and allocates all storage before replacing the
previous state. Invalid values throw `std::invalid_argument`; overflowing or
unsupported storage extents throw `std::length_error`, and allocation errors
propagate. A failed prepare leaves the prior prepared tracker and state intact.
A successful prepare resets history, sample counters and estimates. Changing
sample rate, frequency limits or window length requires another prepare outside
processing; there are no concurrent configuration setters.

The class is noncopyable. Explicit `noexcept` moves transfer its complete owned
state and leave the source default/unprepared; it may safely receive `push` or
be prepared again. Self-move is a no-op. Move assignment can release old
destination storage, so perform moves and destruction outside audio processing.

## Rolling window and acquisition

Let `W = windowSamples`, `first = ceil(sampleRate/maxHz)` and
`last = floor(sampleRate/minHz)`. For each lag `tau` from one through `last+1`,
after sample index `n` the maintained full-window statistic is

```text
D_tau[n] = sum(j=0..W-1) (x[n-j] - x[n-j-tau])²
D_tau[n] = D_tau[n-1]
           + (x[n]   - x[n-tau])²
           - (x[n-W] - x[n-W-tau])²
```

Only pairs whose samples have actually arrived are added or removed. No
unwritten history is read as though it were real signal. A result becomes
`ready` only after `W + last + 1` accepted samples: every lag has its complete
comparison window, including the right neighbor used by interpolation. There
is one additional ring slot for safe removal after the newest write.

At 48 kHz, 65–1000 Hz and `W=256`, `first=48`, `last=738` and the first estimate
requires 995 samples (20.729 ms worth of observed samples). Acquisition may
take longer before a reliable threshold crossing occurs. Readiness is not
voicing or proof that a fundamental family is unambiguous. Shortening the
comparison window can reduce this history requirement but changes robustness;
raising `minHz` also discards lower fundamentals. These are caller choices.

An estimate computes the cumulative mean normalized difference
`CMND[tau] = tau*D_tau / sum(D_1..D_tau)`; zero denominator yields one.
Search starts at `first` and selects the first strict threshold crossing,
descending through smaller subsequent values up to `last`. It does not demand
a separate left-neighbor minimum at the frequency-range edges. A three-point
parabola refines the chosen lag by at most half a sample when its curvature is
positive; the final period is bounded to the configured frequency interval.
The right-neighbor statistic is available even when the selected lag is `last`.

This fixed newest-pair window differs in timing from a batch implementation
that takes a fixed older anchor and compares it with future lagged samples.
Do not claim equality with another YIN API merely because the name is shared.

## Results, cadence and observability

```cpp
struct RollingYinResult {
    bool ready, voiced, updated;
    double frequencyHz, periodSamples, confidence, rms;
    std::uint64_t samplesSeen, estimateSample;
};
```

`push(double)` returns the result by value; `result()` returns a const reference
to the same cached state. Before prepare, push is a no-op returning the default
unready result. Each valid sample updates the ring and all rolling differences.
The first estimate occurs on the sample that establishes readiness, then every
`estimateCadence` samples. `updated` describes only the latest push. With a
cadence greater than one, frequency, RMS, confidence and the normalized curve
retain their last-estimate values between updates; `samplesSeen` and readiness
describe the current history. Callback boundaries have no effect.

`samplesSeen` is the one-based count of accepted samples since reset, saturating
at `UINT64_MAX`; `estimateSample` records that count at the latest estimate.
Frequency is in Hz, period in input samples, and RMS in linear input units.
Unvoiced/unready frequency, period and confidence are zero. For voiced results,
confidence is `1-CMND` at the selected integer lag, bounded to `[0,1]`. It is a
periodicity measure, not an octave-certainty score or calibrated probability.
Harmonics, noise and nonstationary mixtures can produce false periods.

The following queries allocate nothing and throw nothing:

```cpp
bool prepared() const noexcept;
bool ready() const noexcept;
std::size_t minimumLag() const noexcept;
std::size_t maximumLag() const noexcept;
std::size_t requiredHistorySamples() const noexcept;
double differenceAtLag(std::size_t lag) const noexcept;
double normalizedDifferenceAtLag(std::size_t lag) const noexcept;
```

Unprepared sizes are zero. `differenceAtLag` exposes the **current**, complete
W-pair sum for lags `1..last+1`; invalid or incomplete access yields NaN.
`normalizedDifferenceAtLag` exposes the **last estimate's** curve for
`0..last+1`, with index zero conventionally one. It yields NaN before an
estimate or for invalid access. At cadence greater than one these two curves
can describe different sample times; use `estimateSample` and `updated`.
These queries support independent explicit batch-oracle checks without exposing
mutable implementation storage.

## Numeric, reset and real-time contracts

All samples, differences, energy and normalization use double precision.
Rolling sums retain a two-double compensated expansion to reduce cancellation
when loud history leaves a quiet current window. Exact nonzero-term counts
clear a sum to exactly zero when its current window contains no nonzero squared
terms, including flushed constant/silent regions. This is an exact structural
condition, not a tolerance or broad clamp on normalized pitch evidence.

Separately rounded squared terms and TwoSum operations are part of this
contract. Fusing a squared term into an accumulator can break the retained
error expansion after a loud-to-quiet transition even without fast-math.
The rounded-square barrier and local Clang/GCC controls preserve those rounding
boundaries; they introduce no new estimator settings or processing cadence.

Compensation reduces drift; it is not a formal bound for an unbounded stream
or arbitrarily extreme dynamic range. No periodic full-window rebuild hides
inside push. A negative/nonfinite accumulated sum conservatively rejects that
estimate: `voiced=false`, frequency/period/confidence/RMS zero and the normalized
curve NaN. `ready` continues to indicate valid history. Raw differences remain
observable. Reset at real stream discontinuities and qualify long-run drift
for the actual consumer's range and floating-point recipe.

A nonfinite sample or one exceeding the safe magnitude
`sqrt(DBL_MAX / (16*W*(last+1)))` resets history and is discarded. This protects
squared terms and cumulative normalization without clamping ordinary input.
The default result and zero counters are returned after that reset. Extremely
small squared terms remain subject to IEEE underflow and the consumer's
denormal mode. The block applies no DC blocker or automatic high-pass filter.

`reset()` preserves prepared storage/configuration but clears every ring,
accumulator, curve, result and sample/cadence counter. It allocates nothing.
Serialize prepare, reset, push, queries and moves for each instance; no operation
provides internal synchronization. Separate instances own separate histories.

Steady push costs `O(last)` work to update differences, plus `O(last)` on an
estimate sample; it does not perform `O(W*last)` batch difference work.
Memory and prepare/reset work are `O(W+last)`. Valid push, reset and queries
allocate no memory, acquire no locks, perform no I/O and throw no exceptions.
Invalid-input reset also takes `O(W+last)` work. These complexity statements
are not CPU measurements or audio-deadline guarantees.

## Consumer qualification

Keep input filtering, channel policy, rate/decimation, acquisition thresholds,
pitch-family decisions and voice-specific behavior in the consumer. Record
sample-by-sample cadence separately from cold/step acquisition and frequency
accuracy. Include low-level cancellation, reset/silence, missing fundamentals,
noise and callback partitioning. A faster pitch estimate does not remove an
existing STFT, PSOLA, dry-path or host buffer; measure actual audio timing in
the complete consuming plugin separately.

Return to [runtime APIs](../RUNTIME_DSP.md).

The [validation record](../validation/rolling-pitch.json) identifies the tested
source, arithmetic policies, package checks and remaining qualification limits.

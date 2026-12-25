# Experimental blocked rolling YIN

Include `<dsp_lab/runtime_blocked_yin.hpp>` explicitly and use
`dsp_lab::runtime::experimental::BlockedRollingYin8`. This is an optional,
header-only C++17 pitch-analysis backend. Existing rolling classes, template
identities and backend enum values are unchanged. The class produces analysis
results, not audio.

This method deliberately changes summation order. It is **not** a bit-preserving
replacement for `RollingYin` or `NeumaierRollingYin`, and has no universal error
or CPU guarantee. Qualify the complete consuming processor before selecting it.
Filter design, stereo analysis, confidence policy, pitch/formant processing and
acceptance limits belong to the caller.

## Configuration and ownership

`void prepare(const RollingYinConfig& config)` prepares one instance. Units and
fields are the same as the [ordinary rolling API](rolling-pitch.md):

| Field | Contract |
| --- | --- |
| `sampleRate` | Finite, positive input samples per second. |
| `minHz`, `maxHz` | Finite positive search bounds, with `minHz < maxHz <= sampleRate/2`. |
| `windowSamples` | Number of current sample pairs per lag; at least eight and divisible by eight. |
| `estimateCadence` | Positive number of input samples between estimates after first readiness. |
| `threshold` | Finite YIN threshold strictly between zero and one. |
| `silenceRms` | Finite, nonnegative uncentered input-RMS threshold, in input-amplitude units. |

The lag interval is `ceil(sampleRate/maxHz)` through
`floor(sampleRate/minHz)`, inclusive. The extra right-neighbor lag is retained
for interpolation. Required history is
`windowSamples + floor(sampleRate/minHz) + 1` samples. Input and all histories,
squared differences, energy, compensation and normalized curves use `double`.
There is no input filter, normalization, decimation or automatic channel mix.

Preparation allocates instance-owned vectors with storage proportional to
window length plus maximum lag. It does not allocate a window-by-lag matrix.
Invalid configuration throws `std::invalid_argument`; an empty/overflowing lag
or history geometry throws `std::length_error`; allocation failure propagates
`std::bad_alloc`. Failed preparation preserves the previous complete instance.
Successful preparation starts with empty history and results.

`void prepareWithEstimateGrid(const RollingYinConfig& config,
BlockedYinEstimateGrid grid)` is a separate setup entry point with the same
allocation/transaction contract. Invalid grid values throw
`std::invalid_argument` without changing an existing owner. The original
single-argument `prepare` signature and behavior remain intact.

| Explicit grid | First publication | Subsequent publication schedule |
| --- | --- | --- |
| `sampleCadence` | At required history | Exactly the configured sample cadence; this is what `prepare` selects. |
| `nextBlockBoundary` | First eight-sample boundary at or after readiness | Fixed interval `8 * ceil(estimateCadence/8)` from each actual publication. A cadence of 29 becomes 32. |
| `nominalCadenceAtBlockBoundary` | First boundary at or after readiness | Nominal requests stay at `requiredHistory + k * estimateCadence`; pending requests publish at the next eight-sample boundary. Cadence 29 produces 24/32-sample gaps with average 29. Requests within one block coalesce into one estimate. |

An aligned request waits zero through seven extra input samples for its block
boundary. This is not a universal bound on estimate age, pitch acquisition,
transformed response or a comparison with the Nth fixed-interval estimate.
`estimateSample` records the actual publication/history sample, never the old
nominal request. The normalized curve is evaluated from the actual current
window, not held back and relabeled. A ready aligned owner can have an
uncomputed normalized curve until the first boundary. Raw current-window
queries retain their ordinary semantics at every phase. No audio samples are
queued by a grid selection.

Use `BlockedYinEstimateGrid estimateGrid() const noexcept` to inspect the mode.
Reset retains it and clears pending requests along with history/clocks; moves
transfer it. These intentional timing changes require complete-consumer
pitch, timbre, transient, stereo, mixed dry/wet and response checks. Passing
same-platform default-mode preservation does not qualify an aligned mode.

Serialize every operation on an instance. Prepare, move, destroy and release
storage while processing is suspended. Copying is disabled; moves transfer the
owner and leave the source unprepared. Move assignment can free the target's
old storage. Separate instances share no writable state or scratch.

## Processing API

All methods below are `noexcept`. Processing, reset and queries perform no I/O,
locks, thread creation or C++ allocation/free. They retain no input pointer.

| Signature | Meaning |
| --- | --- |
| `RollingYinResult push(double sample)` | Consume exactly one chronological sample and return the current result by value. |
| `const RollingYinResult& result() const` | Borrow the current instance-owned result without consuming input. |
| `void reset()` | Clear histories, sums, phase and result clocks; retain configuration, preparation and capacities. |
| `bool prepared() const` | Whether preparation succeeded. |
| `bool ready() const` | Whether complete required history is available. |
| `std::size_t minimumLag() const`, `maximumLag() const` | Prepared inclusive search limits, in samples; zero on an unprepared owner. |
| `std::size_t requiredHistorySamples() const` | Required input history; zero on an unprepared owner. |
| `std::size_t blockPhase() const` | Number of input samples since the last complete eight-sample block, from zero through seven. |
| `double differenceAtLag(std::size_t lag) const` | Current newest-window squared-difference sum for lag `1..maximumLag()+1`. Unready/invalid queries return NaN. |
| `double normalizedDifferenceAtLag(std::size_t lag) const` | Last estimate's normalized curve, including index zero and interpolation neighbor. Unready/uncomputed/invalid queries return NaN. |

`push` on an unprepared owner does not consume input. Nonfinite input, or input
exceeding the prepared finite-energy guard, resets the instance and discards
that sample. The guard is
`sqrt(DBL_MAX / (16 * windowSamples * (maximumLag()+1)))`. Reset is a history
discontinuity; the next accepted sample starts its clock at one.

The result uses the ordinary `RollingYinResult` fields: sample/estimate clocks
in samples, frequency in Hz, period in samples, confidence in `[0,1]` and RMS in
input-amplitude units. RMS includes DC. `updated` is true only on an estimate;
between estimates the previous estimate is held. The first estimate occurs at
readiness with ordinary `prepare`; later estimates follow `estimateCadence`.
The explicit grids above have their separately declared clocks. Querying never advances
an estimate, flushes another owner or moves the block grid.

Normalized index zero is conventionally one on a valid estimate. A numerical
rejection leaves the result unvoiced and the curve unavailable rather than
clamping a negative difference or silently rebuilding selected lags. Callers
must retain and classify unavailable/ambiguous estimates. The first threshold
trough and its parabolic refinement are an estimator policy, not proof that a
weaker fundamental is absent.

## Arithmetic, clocks and latency

The update grid starts at reset and advances with accepted samples independently
of callback boundaries and the saturating public sample counter. Every eight
samples, each lag forms positive incoming and outgoing block sums in chronological
order, then applies two double compensated updates. The outgoing block is
recomputed from the retained input history. Structural nonzero-block counts
clear a truly empty total.

A complete physical-history nonzero counter permits an exact-zero work shortcut.
It counts original samples rather than squared samples, because squares can
underflow. The energy window alone omits lag and partial-block support and is
insufficient proof. Only after every stored sample is exactly zero may redundant
lag commits be skipped; pending sums are cleared and the next scheduled
estimate publishes the ordinary all-ones normalized curve. Sample storage,
phase, readiness, energy and estimate clocks still advance. Any nonzero input
immediately resumes ordinary updates. No amplitude threshold, filter reset,
faint-input truncation or approximate silence classification is introduced.

At an estimate/query between block boundaries, a temporary sum removes the
whole oldest rounded block and rebuilds its surviving tail and the new head
from literal double pairs. This preserves the current newest-window support;
the query is not deferred until the next block. Summation, normalization and
scalar/SIMD results can nevertheless differ from other backends. There is no
blanket same-platform or cross-platform bit-equality claim.

`blockSize` is eight and `preservesAccumulatorSequence` is false.
`compiledLaneCount()` reports four on AArch64, where commits use two two-lane
NEON chains; other targets use the scalar path and report one. These are
implementation traits, not dynamic counters or performance measurements.

The qualified arithmetic scope is round-to-nearest with masked floating-point
exceptions. The class does not establish or restore caller FP control. Preserve
the consumer's compiler contraction, denormal policy and FP environment; qualify
each intended mode separately. Arithmetic can raise sticky inexact/underflow
flags. Do not infer unchanged exception timing from close output samples.

There is no audio output queue. Required signal history, first pitch acquisition,
estimate cadence, downstream transformed response, callback execution time and
physical monitoring latency remain separate. Eight-sample grouping shortens
neither the configured history nor the time needed to identify a new note.

## Example

```cpp
#include <dsp_lab/runtime_blocked_yin.hpp>
#include <cmath>

int main() {
    dsp_lab::runtime::RollingYinConfig config;
    config.sampleRate = 44100.;
    config.minHz = 65.;
    config.maxHz = 1000.;
    config.windowSamples = 704; // multiple of eight
    config.estimateCadence = 29;
    dsp_lab::runtime::experimental::BlockedRollingYin8 tracker;
    tracker.prepare(config); // outside processing
    for (unsigned n = 0; n < 4410; ++n)
        tracker.push(.2 * std::sin(6.283185307179586 * 220. * n / 44100.));
    const auto& result = tracker.result();
    return result.ready && result.voiced ? 0 : 1;
}
```

This synthetic example is not a voice, sound-quality or callback-headroom
qualification. Complete consumers must assess quiet cancellation, note/octave
errors, stereo policy, automation, reset, tails, production compiler settings,
natural material and their actual target callback deadline.

The maintained standalone example is
[`examples/cpp_blocked_yin.cpp`](../../examples/cpp_blocked_yin.cpp).
Run the bounded shared contracts with
`python -m unittest discover -s tests -p test_runtime_blocked_yin.py -v`.
These compare literal newest-window sums, curves and RMS, first-ready/query
phases, reset/move/failed preparation, processing allocation controls and the
declared native FP scopes under compiler-default and disabled contraction.
They are numerical and lifecycle tests, not a universal error certificate or
a consumer throughput qualification.

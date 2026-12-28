# Experimental causal FFT YIN

These additive C++17 headers live in `dsp_lab::runtime::experimental`:

- `runtime_compensated_sum.hpp`: `DoubleNeumaierSum`.
- `runtime_fft_yin_curve.hpp`: `CausalFftDifferenceCurve` and raw-curve policies.
- `runtime_yin_curve_resolver.hpp`: `resolveYinCurve` and `YinCurveResolverStatus`.
- `runtime_fft_yin.hpp`: `FftYinOptions`, setup helper and `FftYinTracker`.

Include them explicitly. They are absent from the runtime umbrella. Ordinary
`RollingYin` and `NeumaierRollingYin` declarations, methods, defaults and tests
are not redirected or refactored. This is an experimental arithmetic boundary,
without a numerical certificate, consumer sound acceptance or CPU claim.

## Setup and ownership

```cpp
template<std::size_t MaxFft, std::size_t MaxHistory, std::size_t MaxComputedLag>
bool configureFftYinOptions(const RollingYinConfig& config,
    const FftYinOptions& basePolicy, FftYinOptions& outputOptions) noexcept;

template<std::size_t MaxFft, std::size_t MaxHistory, std::size_t MaxComputedLag,
         class Accumulator = DoubleNeumaierSum>
class FftYinTracker;
```

`FftYinOptions` contains `FftYinCurveConfig curve` and
`FftYinUncertifiedCurveUse uncertified`, default `holdUnavailable`.
The helper copies the caller's W from `config.windowSamples`, derives
`lastLag=floor(sampleRate/minHz)+1`, the smallest power-of-two N covering
`W+lastLag`, and copies `estimateCadence`. It validates the public configuration,
capacities and complete base policy. It does not choose a signal-specific W,
rescale a literal budget or change a detector range. False preserves output
bytes; base/output may alias. No plan, history, allocation or FP-mode change
occurs. Units are source-rate samples, Hz, linear input magnitude and squared
input energy. Setup may raise ordinary arithmetic flags.

These caller-supplied fixture configurations fit capacities8192/8192/4096:

| Rate | Explicit W | Computed last lag | History | N | Explicit cadence |
| --- | ---: | ---: | ---: | ---: | ---: |
| 8000 | 128 | 124 | 252 | 256 | 5 |
| 44100 | 704 | 679 | 1383 | 2048 | 29 |
| 48000 | 768 | 739 | 1507 | 2048 | 32 |
| 96000 | 1504 | 1477 | 2981 | 4096 | 64 |
| 192000 | 2976 | 2954 | 5930 | 8192 | 128 |

The tracker requires an explicit options constructor, then
`void prepare(const RollingYinConfig&)`, which throws on invalid/unsupported
setup and preserves prior state on failure. Use a temporary owner and swap
after preparation when replacing a consumer instance. Its inline storage is
large; create it outside processing, often in a setup-owned `unique_ptr`.
It is noncopyable and has no move/ABI/sizeof compatibility promise.

`push(double)` returns the ordinary `RollingYinResult` by value. Public getters
are `result`, `options`, `prepared`, `ready`, `minimumLag`, `maximumLag`,
`requiredHistorySamples` and `normalizedDifferenceAtLag`. Reset discards all
evidence and keeps preparation; push/reset/getters allocate no memory and do
no I/O. Serialize every operation per instance. Invalid/nonfinite or declared
out-of-bound input resets the collector and discards that sample. No unwritten
history is counted. First publication is at W+lastLag samples, followed by the
configured cadence; there is no audio output, added queue or FFT-hop wait.

`diagnostics()` exposes state, resolution, current uncentered rolling energy
and input rejection. `rawObservation()` exposes raw status, clock, readiness,
rejection and complete query/work metadata. `lastQueryDifference`,
`lastQueryFftDifference` and `lastQueryFlags` retain effective/original FFT
values and flags after repair. They describe the last query, not current sums
between queries. No misleading current-window `differenceAtLag`, ordinary
rolling repair API or fake SIMD/backend traits are provided.

## Raw curve and numerical policy

`CausalFftDifferenceCurve<MaxFft,MaxHistory,MaxComputedLag,Accumulator>` owns
bounded sample history and explicit query-clock state. `configurationSupported`
and `prepare` validate `FftYinCurveConfig`; failed prepare preserves prior state.
The config fields are `window`, `lastLag` (including interpolation), `fftSize`,
`queryCadence`, `inputMagnitudeBound`, `centering`, `pairedMagnitudeRatio`,
`pairDecline`, `literalPolicy`, `literalPairBudget`, `nearZeroAbsolute` and
`nearZeroRelativeEnergy`. Defaults intentionally do not form valid setup.

For newest-first z[j]=x[n-j], use a[j]=z[j] for j<W and b[j]=z[j] for j<W+L,
zero-filled to N. `IFFT(conj(FFT(a))*FFT(b))[tau]` equals
sum(j=0..W-1)z[j]z[j+tau] for0<=tau<=L. N>=W+L suffices for these positive
outputs; full linear-correlation padding is unnecessary. The prepared inverse
already applies1/N. Existing prepared/paired double FFTs provide transforms.
Estimate-local compensated energy walks form D=E0+Etau-2C. This differs from
ordinary rounded pair-difference rolling sums. All lags1..L are retained.

`FftYinCentering::{none,newestSample}` selects a common source offset for FFT
correlation and shifted energies. Original uncentered energy stays separate.
Exactly constant complete history has exact zero pair differences and bypasses
transforms using equality, never an epsilon/RMS gate.
`FftYinPairDeclineAction::{independentTransforms,declineCurve}` declares paired
ratio rejection behavior. Independent fallback uses the same N, plan and scale.
History readiness is never falsified to hide unavailable correlation.

Negative/nonfinite/invalid-energy and configured small-positive residuals are
tagged, not clamped. The near-zero screens are diagnostics, not rigorous FFT
error bounds or audio tolerances. `FftYinLiteralPolicy::{none,suspiciousLags,
allLagsOnAmbiguity}` makes recomputation explicit. The entire prospective pair
count is checked against the uint64 budget before any literal work; decline
preserves raw values/flags, with no partial repair. No artificial budget maximum
or caller-specific scaling is imposed. Per-query copied/squared/energy-walk,
transform/product and literal lag/pair/budget counters are exposed.

`query.computed`, `numericallyAvailable`, `suspiciousLags` and `unresolvedLags`
are distinct. `approximationErrorCertified` remains false. Uncertified curves
are held by default; `diagnosticOptIn` is an explicit research trust decision.
Literal repair of selected neighbors cannot certify CMNDF cumulative prefixes,
competing troughs or a consumer's near-global policy. Preserve those failures.

## Resolution, unavailable queries and RMS

```cpp
template<class Accumulator = DoubleNeumaierSum>
YinCurveResolverStatus resolveYinCurve(const RollingYinConfig&,
    std::size_t minimumLag, std::size_t maximumLag,
    const double* raw, std::size_t rawAvailable,
    double* normalized, std::size_t normalizedAvailable,
    double uncenteredEnergy, RollingYinResult&) noexcept;
```

Caller arrays must be valid, disjoint and cover0..maximumLag+1; no overlap is
supported. The ready result supplies samplesSeen. Complete prefix normalization
includes lags below minimumLag and the +1 interpolation support. The generic
resolver applies first-threshold descent and clamped interpolation only; no
consumer-specific near-global, crossing, confirmation or sound policy is copied.
Invalid/not-ready calls clear stale updated/estimateSample. Numerical rejection
invalidates the entire normalized curve with NaN and never clamps negatives.

On each real tracker query, unavailable/ambiguous/held data keeps ready and
updated true at the original stamp, clears voiced/frequency/period/confidence,
and invalidates the complete normalized curve. **Valid original uncentered
rolling-window RMS is still published independently of voicing or availability.**
Centered/recomputed raw-builder RMS is diagnostic only and does not replace it.
Invalid energy remains rejected. This explicit experimental rejection behavior
does not claim all-field equality to ordinary trackers on numerical failures.

## FP context, provenance and qualification

`DoubleNeumaierSum` has noexcept `clear/add/value`, binary64 high/low state and
no allocation. Its written compensation comes from the prior private scalar
Neumaier sum. Compensation, resolver and tracker energy use local contraction
off: Clang function pragmas and balanced GCC push/optimize/pop scopes. The FFT
plan/correlation still follows caller compiler settings. Unsafe fast-math and
finite-only builds reject; no global compiler/FENV setting is changed. Caller
maintains RNE, masked traps and a stable denormal policy. Native ARM FZ0/FZ1
correctness scopes are tested; no arbitrary-mode or FP-status/trap parity is
promised. Other injected accumulators must satisfy noexcept/no-allocation and
their declared arithmetic contract. No exact-sum certificate is implied.

[Source provenance](fft-yin-provenance.json) binds prior sources and prototype
checkpoints. No ordinary method was extracted in place. Local-contraction
context and a finite dyadic trace are not a broad default-preservation proof.
The affected native tests compare independent direct-window arithmetic,
actual ordinary dyadic curve/selector/RMS traces, known F0, negative/skipped
controls, input/reset/unavailable/budget/ratio paths, multi-rate setup and RMS
on computed unavailable/held queries. Existing diagnostic bounds remain distinct
from consumer gates. The [complete example](../../examples/cpp_fft_yin.cpp)
prints `1383 2 0.25` for nonzero constant input.

Consumers must derive capacities/policies for each rate and explicitly map
incompatible legacy backend/startup/repair flags. Passing these contracts does
not qualify whole-curve approximation, actual shifting, a complete engine,
listening or device callbacks. Measure all guard/fallback/cold bursts under the
consumer's unchanged prospective gates before admission; no CPU claim is made.

## References

- A. de Cheveigne and H. Kawahara, "YIN, a fundamental frequency estimator for
  speech and music," *Journal of the Acoustical Society of America* 111(4),
  1917–1930 (2002), [doi:10.1121/1.1458024](https://doi.org/10.1121/1.1458024).
  This supplies the difference-function, cumulative normalization and pitch
  selection background.
- J. O. Smith III, *Mathematics of the Discrete Fourier Transform (DFT), with
  Audio Applications*, second edition, W3K Publishing (2007),
  [online text](https://ccrma.stanford.edu/~jos/mdft/). The correlation theorem
  supplies the transform identity used by the causal masked correlation.

The explicit history mask, positive-lag padding, update clock and fallback
policies are documented above. These references do not qualify this
implementation's numerical errors, consumer sound or callback cost.

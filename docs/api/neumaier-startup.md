# Optional rolling-pitch startup batching (C++17)

Header: `<dsp_lab/runtime_pitch_neumaier.hpp>`; namespace:
`dsp_lab::runtime`. The third template argument selects how the tracker
maintains lag sums before its first ready estimate. Existing two-argument
source use keeps eager startup. This analysis block has no audio output,
output queue, input filter or implicit channel policy.

Rebuild consumers when upgrading these header-only types, including libraries
that pass them across C++ boundaries. The extra default template argument
preserves source use; it does not preserve C++ mangled symbol names.

```cpp
enum class RollingYinBackend { scalar, neon4, neon4TwoSum, neon4SoA, neon4SoATwoSum };
enum class RollingYinLagUpdate { eager, deferred8 };
enum class RollingYinStartupLagUpdate { eager, deferred8 };

template<RollingYinBackend Backend = RollingYinBackend::scalar,
         RollingYinLagUpdate LagUpdate = RollingYinLagUpdate::eager,
         RollingYinStartupLagUpdate StartupUpdate = RollingYinStartupLagUpdate::eager>
class NeumaierRollingYin;
```

Select the policy before preparation:

```cpp
using Tracker = dsp_lab::runtime::NeumaierRollingYin<
    dsp_lab::runtime::RollingYinBackend::neon4SoA,
    dsp_lab::runtime::RollingYinLagUpdate::deferred8,
    dsp_lab::runtime::RollingYinStartupLagUpdate::deferred8>;

static_assert(Tracker::startupLagUpdatePolicy ==
    dsp_lab::runtime::RollingYinStartupLagUpdate::deferred8);
static_assert(Tracker::maximumPendingSamples == 7);
```

Explicit deferred startup requires `RollingYinLagUpdate::deferred8`.
Unknown startup enum values and deferred startup with eager lag updates fail
at template instantiation. The existing `neon4TwoSum` backend requires eager
lag updates, so it cannot select deferred startup. Policies cannot change on a
prepared instance, and there is no policy-to-policy state conversion.

The appended `neon4SoATwoSum` request can explicitly select deferred8/startup8
with separate storage and the existing paired TwoSum helper. Scalar startup
frontiers and current-query replay remain Neumaier. See the [composition,
pending-query qualification and method references](neumaier-policies.md#explicit-separate-storage-twosum-composition).
This adds no different startup or publication rule and claims no CPU benefit.

## Units, preparation and ownership

The API uses the existing `RollingYinConfig` and `RollingYinResult`. Sample rate
and frequency are in Hz; window length, lag, period, cadence and source clocks
are in input samples. Input and RMS use linear amplitude; threshold, confidence
and normalized differences are dimensionless. See the
[common API](../RUNTIME_DSP.md#runtime_pitch_neumaierhpp) and
[rolling-window contract](rolling-pitch.md) for the complete result semantics.

Require a finite positive sample rate and frequency range
`0 < minHz < maxHz <= sampleRate/2` containing an integer lag,
`windowSamples >= 2`, finite `0 < threshold < 1`, finite `silenceRms >= 0`
and `estimateCadence >= 1`. `prepare(config)` validates and allocates before
replacing the previous stream. Invalid arguments throw `std::invalid_argument`,
storage-size overflow throws `std::length_error`, and allocation errors
propagate. Failed preparation preserves the previous complete configuration
and state; successful preparation starts an empty stream.

Each instance owns its history and accumulators. Serialize prepare, push,
queries, reset and moves. Copying is deleted. Same-specialization `noexcept`
moves transfer the complete history and pending state and leave the source
safely unprepared. Move assignment may release destination storage; perform
moves and destruction outside processing.

The startup argument adds no member or history storage. With deferred lag
updates the existing owner retains eight extra binary64 samples and a pending
count. `requiredHistorySamples()` excludes those retention-only slots.
Preparation allocates; push, reset, pending flush and queries allocate nothing,
perform no locks or I/O, and throw no exceptions. Reset is proportional to
prepared storage, not constant time.

## Partial history and publication

Let `W = windowSamples` and `last = floor(sampleRate/minHz)`. Both startup
policies first become ready and publish an estimate after exactly
`W + last + 1` accepted samples. Later publication occurs every
`estimateCadence` input samples. Readiness is distinct from voicing or a
correct fundamental estimate. No shorter history, prefilled signal or extra
output delay is implied by deferred startup.

Eager startup performs each available lag update during its input push.
Deferred startup may retain up to seven chronological updates between pushes,
flushing at eight or before the first original estimate. The first estimate
therefore sees all required lag work. Energy, accepted-sample counters,
readiness, estimate cadence and publication remain on the original input clock.
After the first ready estimate, the existing deferred schedule applies.

Only actually observed pairs contribute. During a startup flush, let `N` be
the number of observed samples, `K` the pending count, and `a` the age of a
pending sample visited from `K` down to one. That sample has `N-a`
predecessors. Lag `t` adds a newest pair only when `t <= N-a`, and removes an
oldest pair only when `W+t <= N-a`. Unsupported pairs are skipped; reset zeros
are not treated as observed signal. Each lag retains chronological separately
rounded newest-add, oldest-remove, nonzero-count and exact zero-clear order.
Uniform support prefixes can use paired operations; boundary lags retain
guarded scalar operations. This schedule preserves the per-lag arithmetic
contract without a whole-window recomputation.

The public queries retain their meanings:

```cpp
const RollingYinResult& result() const noexcept;
bool ready() const noexcept;
std::size_t requiredHistorySamples() const noexcept;
double differenceAtLag(std::size_t lag) const noexcept;
double normalizedDifferenceAtLag(std::size_t lag) const noexcept;
void flushPendingLagSums() noexcept;
```

Before readiness, complete-difference queries return NaN. After readiness,
`differenceAtLag()` replays any pending work into a local sum and returns the
current complete difference without mutating or publishing tracker state.
`normalizedDifferenceAtLag()` describes the last estimate's curve, which may
be older than the current difference when cadence exceeds one. Invalid or
unprepared queries return NaN. `flushPendingLagSums()` commits pending work
without adding a sample, estimating or advancing a public clock. Calling it
at callback boundaries changes work scheduling and needs separate consumer
qualification.

`reset()` preserves storage and configuration, clears every history,
accumulator, pending count, curve and result, and restarts acquisition at zero.
An unprepared push remains a no-op. A nonfinite or square-unsafe input resets a
prepared tracker and discards that input, using the existing safe-magnitude
bound; ordinary input is not clamped. This option does not repair negative
rolling differences or change conservative numerical rejection.

## Floating-point and platform contract

Use Clang or GCC with the existing local contraction controls, without
fast-math, unsafe reassociation or transformations that discard compensated
arithmetic ordering. Other compilers are rejected by the underlying rolling
header until equivalent local controls are qualified. Preserve the consumer's
compiler, contraction, target and denormal policies when comparing outputs.

The qualified startup comparison uses round-to-nearest with masked
floating-point traps and a stable floating-point environment. The tracker
neither checks nor changes rounding, FPCR/MXCSR, exception masks or FTZ/DAZ.
Deferred work changes when exceptions and status flags can be raised within
pushes, explicit flushes and local query replay; general flag, trap and errno
parity is not promised. FZ-off and FZ-on are separate environments, not a
promise of equality between their outputs.

On AArch64, `neon4` and `neon4SoA` can use paired lag replay. Other targets use
the scalar fallback while retaining the requested storage and startup
policies. `compiledBackend()` reports the arithmetic backend; it reports
`neon4` for an AArch64 SoA request and `scalar` for all requests on other
targets. A backend report does not establish emitted SIMD instructions or a
performance gain. See the [backend and storage guide](neumaier-policies.md).

## Runnable example and qualification

[`cpp_neumaier_startup.cpp`](../../examples/cpp_neumaier_startup.cpp) prepares a
tracker, feeds chronological synthetic diagnostic samples and prints a small
text result. Build against the matching installed headers:

```sh
c++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off -I"$(dsp-lab cpp --include-dir)" examples/cpp_neumaier_startup.cpp -o /tmp/dsp-lab-neumaier-startup
/tmp/dsp-lab-neumaier-startup
```

Establish the stated floating-point environment before processing. The example
does not render audio or measure CPU time. Link `DSPLab::runtime` for a CMake
consumer, as described in [the C++ guide](../CPP.md).

The focused regression compares old two-argument/default, explicit eager
startup and explicit deferred startup on the current header. It checks public
results and complete curves, first readiness and cadence, tiny and partial
histories, reset/move, pending queries, allocation freedom and invalid template
combinations. On supported AArch64 compilers its scoped RNE tests exercise
FZ-off/FZ-on and restore the original floating-point environment; other
platforms test their compiled fallback and report that scope honestly.

These finite checks do not qualify a complete consumer, arbitrary input or FP
environment, long-run numerical behavior, physical monitoring delay or any
callback deadline. No CPU improvement or default change follows from the
schedule or operation counts. Qualify complete output, quiet tails,
automation, stereo, state and response with unchanged acceptance limits, and
measure full cold and steady callbacks on the intended target separately.

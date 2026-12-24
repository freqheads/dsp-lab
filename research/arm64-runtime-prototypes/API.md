# Paired independent-history prototype

Base: published DSP Lab `9f0ef1e3e25f8ff4f285fbb8b0792a1737a77644`
(dev14). This study changes no maintained source or installed package.

```cpp
template<std::size_t Channels>
bool WindowedSincReader<T,Taps,Phases>::readHistories(
    const std::array<const DelayLine<T>*, Channels>& histories,
    const std::array<std::size_t, Channels>& preparedCapacities,
    double age, std::array<T, Channels>& output) const noexcept;
```

`Channels` is a positive compile-time count. Every history pointer must name a
live delay object. Histories are read-only and may alias; age uses samples and
is shared by the channels. Every declaration satisfies the same support,
representability and coordinate checks as `readHistory`. Actual/declaration
mismatches keep the old fractional-read fallback. The old single-history API
is unchanged.

The reader computes phase once and coefficient once per tap. Each channel has
its own double accumulator, receiving the same arithmetic in the original tap
order. Its checked integral cursor retains the old zero-fraction interpolation.
Input validation, nonfinite sample/accumulation rejection, bounds and final
narrowing stay explicit. Failure leaves *all* output elements unchanged;
partial success is never committed. No caller history is mutated. Ownership,
reset and floating-point-environment requirements are the existing cursor
requirements. Calls allocate nothing, lock nothing, perform no I/O and add no
queue or audio delay. One reader bank supplies a common cutoff and phase
interpolation policy across channels.

```cpp
std::array<const dsp_lab::runtime::DelayLine<double>*,2> inputs{&left,&right};
std::array<std::size_t,2> capacities{left.capacity(),right.capacity()};
std::array<double,2> output{173.,173.};
if (!reader.readHistories(inputs,capacities,40.125,output)) {
    // Both sentinel values remain unchanged.
}
```

The separate private plugin patch fills both captured source/spectrum arrays
before running the existing per-channel FFT/envelope code. It does not change
F0, phase clocks, cadence, controls, gains or interpolation. If any batch sample
is rejected it retries the entire established per-channel `historySample`
path, preserving its ordinary failure counters. The preliminary batch is
read-only and updates no observation counters. An injected internal-NaN case
preserves729 filter failures and complete output/stems/observations exactly.
Unpublished invalid-generation scratch is filled in a different order;
general floating-exception trap order and all artificially corrupted states
are not claimed equivalent.

ARM64 assembly shares one coefficient register across two scalar `fmadd`s.
It does **not** use packed paired SIMD. No speed measurement has been made.
This candidate needs maintained API/docs/tests, cross-compiler/format/native
and actual MPC callback qualification before promotion.

## Archival status update

The earlier feasibility statements above precede the actual MPC CPU study.
That completed study is summarized in [README.md](README.md) and [study.json](study.json).
All measured rolling variants still exceed the declared callback deadline.
The API remains an unapplied research patch; no production qualification or
default change follows from these timings.

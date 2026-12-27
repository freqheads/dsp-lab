# Prepared fractional readers (C++17)

Include `<dsp_lab/runtime_resampling.hpp>` explicitly and link `DSPLab::runtime`.
`WindowedSincReader` uses the same prepared interpolation bank for past samples
in a `DelayLine` and for a caller-owned cyclic table. It owns coefficients, not
audio, and introduces no audio queue. Source acquisition, playback rate,
anti-alias policy, channel layout and latency acceptance belong to the caller.

```cpp
namespace rt = dsp_lab::runtime;
enum class SincPhaseInterpolation { nearest, linear };
template<class T = double, std::size_t Taps = 64, std::size_t Phases = 1024>
class WindowedSincReader {
public:
    static constexpr std::size_t taps = Taps;
    static constexpr std::size_t phases = Phases;
    static constexpr std::size_t leftSupport = Taps / 2 - 1;
    static constexpr std::size_t rightSupport = Taps / 2;
    bool prepare(double cutoff, SincPhaseInterpolation interpolation) noexcept;
    bool prepareHeapStaged(double cutoff, SincPhaseInterpolation interpolation) noexcept;
    bool readHistory(const rt::DelayLine<T>& history,
                     std::size_t preparedCapacity, double age,
                     T& output) const noexcept;
    bool readPeriodic(const T* table, std::size_t size, double position,
                      T& output) const noexcept;
};
```

`T` must be a floating-point type. The tap count is even and at least 4; the
phase count is positive and the coefficient-bank dimensions must fit
`std::size_t`. Default configuration uses 64 taps and 1024 phase intervals.

## Preparation and arithmetic

Call `prepare` during setup, before reading. `cutoff` is finite, greater than
zero and at most 1, expressed as a fraction of Nyquist. A cutoff of 1 requests
full-band interpolation. This API neither receives a sample rate nor infers
a cutoff from the source/playback rate ratio.

For a coordinate with fractional part `f`, tap `k` reads integer offset
`k-leftSupport` from its floor. At a prepared phase, with
`d=f+leftSupport-k`, the unnormalized coefficient is:

```text
cutoff * sinc(cutoff*d) * sinc(d/rightSupport), when abs(d)<rightSupport
0, otherwise
sinc(x) = sin(pi*x)/(pi*x), with sinc(0)=1
```

Each phase row is normalized by its coefficient sum to preserve DC. The bank
contains `Phases+1` rows, including both fractional endpoints. `nearest`
rounds to the nearest prepared row; `linear` interpolates coefficients between
adjacent rows. This choice is required at preparation. Coefficients and the
sequential multiply/accumulate use `double`; the final finite result is
converted to `T`. No gain fitting, clipping or amplitude normalization of
source samples occurs. Build without fast-math/reassociation when preserving
floating-point behavior matters; cross-toolchain bit equality is not promised.

The bank is fixed instance-owned storage of
`(Phases+1)*Taps*sizeof(double)` bytes: 524,800 bytes with defaults, excluding
small configuration fields. Preparation uses another bank of bounded temporary
storage and evaluates trigonometric functions; schedule it outside audio
processing. Neither preparation nor reading allocates memory, throws,
acquires a lock or performs I/O. This does not change `DelayLine::prepare`,
which separately allocates the source ring. Reads use `O(Taps)` work and are
const and stateless. There is no stream state to reset in the reader.
Serialize preparation against all reads; independently owned readers do not
share mutable state. A successfully prepared reader may serve concurrent const
reads when its source data is synchronized and preparation cannot run at the
same time. No source pointer or `DelayLine` reference is retained.

`prepareHeapStaged` is an explicit setup-only alternative for callers whose
setup thread cannot hold the temporary bank on its stack. It uses the same
literal coefficient design and commit path with one temporary nothrow heap
allocation. Invalid cutoff/interpolation returns false before allocation;
allocation or design failure returns false and preserves the complete previous
reader. Scratch is released before return. The ordinary `prepare` remains
allocation-free and still needs its documented setup stack. Neither method
changes reader layout, inline-bank ownership, read arithmetic or audio delay.
The [heap-staged setup guide](heap-staged-setup.md) covers the float reader and
projected-cache variants, their failure contracts and qualification limits.

Invalid cutoff/phase policy or nonfinite preparation arithmetic returns false
and preserves the complete previous bank and configuration. Reading before
successful preparation returns false. A finite-support Lanczos kernel is an
approximation: it has passband error and finite rejection. No universal
stopband, alias suppression or plugin-quality guarantee is implied. Measure
the selected support, cutoff, phase policy and actual rate trajectory in the
consumer.

## Measured bandwidth and limits

The native tests retain a strict analytic multisine gate through 0.3081 cycles
per sample. A separate single-tone cohort uses cutoff 1, linear phase-bank
interpolation, seven fractional offsets, 1,000 integer-phase positions per
offset, periodic wrapping and fully written wrapped history. Its declared
relative RMS error limit is 0.01 at 0.40 and 0.45 cycles per sample; higher
frequencies are descriptive. Representative local AppleClang results, without
gain, phase or time correction, are:

| Frequency (cycles/sample) | Fraction of Nyquist | Periodic/history relative RMS error |
| --- | --- | --- |
| 0.400 | 80% | 0.000745 |
| 0.450 | 90% | 0.000794 |
| 0.460 | 92% | 0.00518 |
| 0.475 | 95% | 0.0128 |

The finite kernel's error rises near Nyquist; full-band cutoff does not promise
perfect reconstruction there. These interpolation measurements do not qualify
the alias rejection of a rate-changing consumer. Downsampling, pitch changes
and time-varying reads can require source filtering, an appropriate cutoff and
separate complete-consumer measurements. No playback ratio or filtering policy
is inferred by either read method.

## Past-history coordinates and support

`age` is a finite number of samples before the source ring's current write
cursor. With read-before-write scheduling, age 1 denotes the previously
written sample. Every read uses the complete support, including taps whose
coefficient happens to be zero. For the default 64 taps, integer ages are:

```text
floor(age)-31 ... floor(age)+32
```

Every support age must lie in `[1, preparedCapacity-2]`. Consequently the
default valid floor ages are `[32, preparedCapacity-34]`; a capacity smaller
than 66 cannot satisfy them. The method rejects an out-of-range request
without clamping or moving its center. In addition, declared capacity must be
at most `2^min(numeric_limits<T>::digits, numeric_limits<double>::digits)`, so
integer ages remain representable in both the coordinate and sample types.

`preparedCapacity` is the **actual capacity previously prepared on this
DelayLine**. The reader cannot inspect the ring's private capacity, cursor or
write count. The caller must provide this value truthfully and ensure that
all support samples have already been written, or deliberately accept the
ring's zero-reset prehistory. Track the available-history count in the
consumer when unwritten history is invalid. Passing a larger declared
capacity cannot establish that samples exist and violates the contract.

The method performs checked support arithmetic before calling the existing
integer-age `DelayLine::read`; it does not use that method's fractional
interpolation or rely on its clamp. A nonfinite returned sample, nonfinite
accumulation or result outside `T`'s finite range fails. The source ring is
never modified. In a causal processor, the center must be far enough into
the past to cover the newer side of this support. The reader adds no fixed
transport delay itself; acquisition margins and any resulting processor
latency remain explicit caller decisions.

## Periodic-table coordinates

`table` addresses a caller-owned span of `size` samples, with `size>0` and
`size<=2^53`. The finite `position`, in sample-index units, wraps cyclically
using floating-point modulo. Position 0 addresses the first sample; negative
positions wrap from the end. Very large coordinates retain only the precision
available in `double`; callers should keep phase accumulators bounded when
fractional precision matters.

The same offset convention and kernel bank apply after wrapping. All support
indices wrap modulo `size`. A table shorter than the support is supported:
repeated wrapped indices intentionally contribute multiple times. The method
reads and validates each touched sample, leaves table contents unchanged and
retains no pointer. The caller owns the table lifetime, periodic continuity
and synchronization with writes. A null/empty table, invalid dimensions or
position, nonfinite touched sample, nonfinite accumulation or unrepresentable
result returns false.

For **both read methods**, failure leaves `output` unchanged. No silence,
reset, fallback or substitute coordinate is selected. The caller chooses any
fallback and diagnostic counters.

## Runnable example

[`examples/cpp_resampling.cpp`](../../examples/cpp_resampling.cpp) reads a
synthetic periodic multisine at fractional positions and reads DC from a
fully written history ring:

```sh
c++ -std=c++17 -O2 -I "$(python -c 'from dsp_lab.cpp import get_include; print(get_include())')" \
  examples/cpp_resampling.cpp -o /tmp/dsp-lab-resampling-example
/tmp/dsp-lab-resampling-example
```

The example reports its multisine interpolation error and confirms DC
preservation. It opens no device or audio file and establishes no plugin,
hardware-performance or listening result.

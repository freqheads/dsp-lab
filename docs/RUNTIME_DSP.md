# Runtime DSP API (C++17)

The additive [experimental causal FFT-YIN family](api/fft-yin.md) provides an
explicit binary64 accumulator, raw full-lag difference curves, generic
CMNDF/first-threshold resolver and configured tracker. Include
`runtime_fft_yin.hpp` explicitly. `configureFftYinOptions<MaxFft,MaxHistory,
MaxComputedLag>(config,base,output)` derives bounded geometry transactionally
from caller-selected W/range/cadence; it does not copy consumer tuning.
Uncertified/ambiguous data is explicit, with retained raw values and literal
work caps. A query may be ready and unvoiced with a NaN normalized curve while
still publishing valid original uncentered rolling RMS. Existing ordinary
RollingYin/Neumaier APIs and umbrella/defaults are untouched. No error
certificate, sound admission or CPU claim is implied; see the full contract,
source provenance, runnable example and affected native tests in that guide.

DSP Lab's header-only audio runtime provides reusable mechanisms for FFTs,
filters, smoothing, delays, compression, clipping, and lookahead limiting.
FATSTACK, Focus DX, Virion and VoxShift compose these primitives while retaining
their own sound design, coefficient design, control mappings, state and routing.

This is separate from DSP Lab's Python experiment APIs. A compiled plugin needs
neither Python nor an installed DSP Lab runtime library. Reuse the maintained
implementation through an immutable dependency; do not copy its headers into
individual plugins.

## Installation and compilation

Install the consuming project's `requirements-dsp-lab.txt` into its build Python,
or install the native CMake package as described in [CPP.md](CPP.md).

```cmake
find_package(DSPLab CONFIG REQUIRED)
target_link_libraries(MyPlugin PRIVATE DSPLab::runtime)
```

For Python-installed headers, supply
`-DDSPLab_DIR="$(python -c 'from dsp_lab.cpp import cmake_dir; print(cmake_dir())')"`.
For standalone C++, install DSP Lab with CMake and set `CMAKE_PREFIX_PATH`.
No source checkout path is inferred from a neighboring plugin directory.

```cpp
#include <dsp_lab/runtime.hpp> // All runtime blocks; individual headers also work.
namespace rt = dsp_lab::runtime;
```

Use the consumer's existing floating-point build recipe. Arithmetic policies
express operation order, but `-ffast-math`, reassociation, compiler contraction,
denormal modes, target instructions and math-library versions can still affect
results. Preserve those settings when checking an extraction. `DSPLab::runtime`
does not silently alter the entire plugin's compiler flags.

## Optional external Vital SIMD API

The separate `<dsp_lab/runtime_vital.hpp>` adapter exposes
`std::array<float,4> vitalInterpolate4(const std::array<float,4>& from,
const std::array<float,4>& to, const std::array<float,4>& fraction) noexcept`.
It performs four independent float32 interpolations, without allocation,
mutable state, implicit clamping, or added latency. It requires explicit
`DSP_LAB_ENABLE_VITAL=1` and a separately supplied, hash-pinned GPL Vital header;
the default runtime does not include it. [The complete contract and runnable
build](VITAL_RUNTIME.md) document precision, operation order, error behavior,
external ownership, architecture constraints and distribution licenses.

## Optional CMSIS-DSP NEON API

Optional AArch64 NEON block kernels are documented in
[CMSIS-DSP backends](CMSIS_DSP.md): `BiquadCascadeF64` and `multiplyF32`.
The portable paths remain header-only defaults; CMSIS requires an explicitly
built static target and, for biquads, an explicit fused-arithmetic policy.

## Common contracts

All runtime names are in `dsp_lab::runtime`. Template sample types are `float`
or `double`. Ordinary values are linear amplitudes or gain ratios unless stated
otherwise. No block automatically changes sample rate, normalizes audio, links
channels or adds latency beyond its documented state/algorithm. Callers own
coefficient design and control cadence (sample, hop or callback), and must
serialize access to each mutable state object.

Processing functions allocate no memory, acquire no locks, perform no I/O and
throw no exceptions. `DelayLine::prepare` allocates; limiter preparation checks
capacity and may throw. Perform preparation while audio is stopped. Stateless
functions have no reset; the caller resets their referenced histories. Separate
instances/state are required for independent channels. In-place sample/state
updates are supported in the forms shown; do not alias independent history
references to each other.

Invalid-input behavior is specified per API. Low-level FFT/filter/smoothing
kernels assume valid arguments rather than silently imposing plugin-specific
clamps. Nonfinite containment and reset policy remain explicit in the adapter.

## Optional exact unary value cache

`ExactUnaryCache<Float>` in `<dsp_lab/runtime_exact_unary_cache.hpp>` reuses the
exact finite result bits of one pure unary function when its complete input
bits repeat. Signed zeros are distinct. It never caches nonfinite input/output.
The caller dedicates each instance to an unchanged function/context and stable
floating-point environment, and explicitly resets it when any of those change.
It skips function side effects on hits and adds no audio queue. See the
[API, lifecycle, example and validation limits](api/exact-unary-cache.md).
No whole-consumer CPU improvement or default change is implied.

## Rolling pitch analysis (opt-in prototype)

Header: `<dsp_lab/runtime_pitch.hpp>`; include it explicitly. The
[rolling YIN API guide](api/rolling-pitch.md) documents prepared instance-owned
history, incremental add/remove differences, sample-online estimates, acquisition,
numerical drift, moves/reset and allocation-free processing. It is analysis only:
there is no audio output, automatic input filter or audio-latency guarantee.
Existing runtime blocks and consumer defaults are unchanged. A one-sample
estimate cadence does not imply one-sample fundamental acquisition or remove a
consumer's audio buffering.
The incremental update visits the available lag prefixes separately and loads
the oldest window sample once. Each lag retains its rounded newest-add then
oldest-remove order and compensated accumulator. This changes neither history,
cadence, precision nor the selected estimate; it does not add a SIMD backend.

## Experimental blocked rolling pitch

The separate experimental
[`BlockedRollingYin8` API](api/blocked-yin.md) groups positive eight-sample
difference sums while keeping current-window queries and estimate clocks.
It deliberately changes accumulation and adds no audio queue. It is not an
exact replacement or an accepted whole-consumer CPU optimization. An exact-zero
complete-history guard avoids redundant lag work without skipping sample,
history, readiness or estimate clocks. An energy-window-only silence test does
not qualify. `prepare` retains the original estimate schedule; explicit
`prepareWithEstimateGrid` policies may instead publish at eight-sample
boundaries, deliberately changing result timing. See the API's policy table.

## Optional bounded worker transport

For opt-in actual callback TID/current-CPU observations, see the separate
[thread-observation API](api/thread-observation.md). Scheduling/affinity lookup
is worker-only and read-only; existing profiling owns clocks, queues and reports.
Unavailable IDs remain explicit and no affinity or priority is changed.

The [SPSC queue](api/spsc-queue.md) and
[bounded polling worker](api/bounded-worker.md) are explicit includes, not
automatic audio-thread or renderer changes. Fixed-capacity request/response
copies do not wait, allocate, lock, retry or wake a thread from the callback.
Construction, start, stop, join, discard and destruction require both callback
actors quiescent. The callable is worker-owned and configures its own FP policy.
Full queues, output drops, errors and empty observations remain visible.
Consumers own epochs, result age, fallback, source timing and audio latency;
short callback copies alone do not establish complete-DSP deadline admission.

## Crossing period evidence (opt-in)

Include `<dsp_lab/runtime_period_hints.hpp>` explicitly. `CrossingPeriodHints`
retains caller-bounded, same-polarity Schmitt crossings with fractional center
timing, interval consistency and optional past-waveform comparison. Each
candidate's comparison support adapts to its observed period, within explicit
pair/history caps. Integer period multiples remain observable: neither a raw
crossing nor a low waveform error establishes a fundamental or octave family.
The [complete API and synthetic example](api/period-hints.md) specify units,
history/readiness, confidence definitions, reset, bounds and allocation. It
adds no input shaping, audio output or audio buffering. Rolling YIN and all
existing runtime APIs retain their previous behavior.

`pushWithVerificationScratch` optionally borrows caller-owned pair records for
one call. It reuses raw and normalized values within each verification, retains
no pointer or cross-call cache, and takes the full literal path on null or short
storage. Ordinary `push(double)`, configuration and class storage stay unchanged.
The API guide specifies setup/lifetime and strict arithmetic limits; kernel
preservation does not establish consumer quality or callback cost.

## Causal LPC source/filter primitives

Include `<dsp_lab/runtime_lpc.hpp>` explicitly. `LpcModel`, `analyzeLpc`,
`evaluateLpcInverse`, `LpcInverse` and `WarpedAllPole` provide bounded order-24
autocorrelation/Levinson analysis and sample-online inverse/warped all-pole
filtering. `AllpassDelayBasis`, `analyzeLpcBasis` and `evaluateLpcBasis` support
caller-owned lag-basis analysis and current-model evaluation of retained basis
history. They allocate no memory or audio queue. The [complete LPC API](api/lpc.md) specifies coefficient
signs, loading/reflection limits, failure transactions, state ownership, IIR
phase/stability limits and a runnable C++ example. Voice models, warp mappings,
update cadence and quality/latency acceptance stay with consuming applications.

`<dsp_lab/runtime_burg_lpc.hpp>` is a separate opt-in estimator.
`BurgLpcScratch<Capacity>` owns two fixed residual arrays; `analyzeBurgLpc`
returns the existing `LpcModel` using classical forward/backward recurrences
and an explicit reflection limit. `BurgLpcDiagnostics` optionally reports
input mean square, stage reflections and clipping. Analysis performs no heap
allocation, mean removal, windowing or amplitude normalization. The
[complete Burg API](api/burg-lpc.md) specifies capacity, energy/failure bounds,
recurrences, scratch ownership and the meaning of its recursion variance.
This alternative fit does not establish short-window formant preservation or
qualify a consumer. Existing autocorrelation/Levinson functions are unchanged.

`<dsp_lab/runtime_lpc_conditioning.hpp>` separately provides
`expandLpcBandwidth(input, poleRadiusScale, output)`. It scales coefficient `k`
by the caller's dimensionless scale to power `k`, preserving original fit-error
metadata and replacing output transactionally. It has no allocation, audio
history or implicit gain. The [complete API](api/lpc-conditioning.md) specifies
active-model validation, in-place use, arithmetic/underflow, complexity and a
runnable example. Radial pole movement in exact arithmetic is not a guarantee
of rounded-polynomial stability, bounded output gain or consumer quality.

## Uniform-grid cubic interpolation

The optional `<dsp_lab/runtime_spline.hpp>` header provides
`UniformNaturalCubicSpline<Capacity,Float>`, with owned bounded storage,
`O(count)` preparation and `O(1)` value/first/second-derivative queries. The caller
supplies explicit origin, positive spacing and finite scalar knots; natural
endpoint second derivatives are zero. Queries reject extrapolation and preserve
output on failure. Every preparation attempt invalidates the old model, so
callers retaining a live model prepare an inactive instance. See the
[complete API](api/spline.md) for units, arithmetic, overshoot, failure/reset,
ownership and a runnable example. This mechanism adds no audio queue or consumer
gain, envelope, smoothing or quality policy.

## Prepared fractional readers

Include `<dsp_lab/runtime_resampling.hpp>` explicitly. `WindowedSincReader`
prepares a fixed owned, DC-normalized Lanczos phase bank and reuses it for
checked `DelayLine` history reads and periodic-table reads. Default support is
64 taps with 1024 phase intervals; cutoff and nearest/linear phase policy are
explicit. All reads validate their full support and fail without changing the
output. The caller declares the true prepared ring capacity and tracks valid
history; no source pointer, audio queue or playback-rate policy is owned by the
reader. See the [API and runnable example](api/resampling.md) for coordinate
bounds, arithmetic, allocation, timing and finite-kernel quality limits.

## Smoothing and envelope API

Header: `<dsp_lab/runtime_smoothing.hpp>`.

```cpp
enum class SmoothingForm { delta, decay, fusedDecay };
enum class Settle { none, stagnation, absoluteTolerance };
template<class T, SmoothingForm Form = SmoothingForm::delta,
         Settle Finish = Settle::none>
T smooth(T state, T target, T coefficient, T tolerance = T(0)) noexcept;
template<class T> T elapsedDecay(T decay, std::uint64_t frames) noexcept;
template<class T>
T asymmetricEnvelope(T state, T input, T attack, T release) noexcept;
```

| Form | Arithmetic | Coefficient meaning |
| --- | --- | --- |
| `delta` | `state += coefficient*(target-state)`, one expression retaining caller contraction eligibility | Step weight; 0 holds, 1 reaches target |
| `decay` | `target + (state-target)*coefficient`, with separate delta/product | Retained fraction; 0 reaches target, 1 holds |
| `fusedDecay` | `fma(coefficient, state-target, target)` | Retained fraction, explicitly fused |

Coefficients should be finite in `[0,1]` for ordinary smoothing. The function
neither clamps nor designs them. `stagnation` returns the target when the next
value equals the previous state; `absoluteTolerance` returns the target when
`abs(target-next) < tolerance` (strict comparison; finite nonnegative tolerance).
`none` applies no settling rule. Output is the new state; callers store it.

`elapsedDecay` computes a retained fraction raised to an unsigned frame count
using exponentiation by squaring in `T`. Zero frames returns one. Its rounding
is intentionally different from executing the smoothing step repeatedly.
`asymmetricEnvelope` selects attack when `input-state > 0`, otherwise release,
and applies a delta step. Attack/release arguments are weights, not milliseconds.
It has no detector rectification, stereo linking or automatic invalid handling.

```cpp
// Same primitive, three different consumer contracts.
float vox = rt::smooth(0.f, 1.f, .01f);
float fat = rt::smooth<float, rt::SmoothingForm::fusedDecay,
                      rt::Settle::stagnation>(0.f, 1.f, .99f);
double synth = rt::smooth<double, rt::SmoothingForm::delta,
                         rt::Settle::absoluteTolerance>(0., 1., .01, 1e-12);
```

## FFT API

Header: `<dsp_lab/runtime_fft.hpp>`.

```cpp
template<class Values, class Roots>
void fftButterflies(Values& values, std::size_t size,
                    const Roots& roots, bool inverse = false) noexcept;
template<class Values, class Indices>
void fftBitReverse(Values& values, std::size_t size,
                   const Indices& reverse) noexcept;
```

`size` must be a power of two at least two and fit in `std::size_t` without
loop doubling overflow. `values` is caller-owned indexed complex storage with
at least `size` entries; `roots` has at least `size/2` forward twiddles
`exp(-2*pi*i*k/size)`. Both routines mutate only the active values. FFT tables
may be reused across independent transforms; mutable sample buffers may not.

`fftButterflies` expects bit-reversed input and returns natural-order,
**unnormalized** output. Inverse processing conjugates forward twiddles; callers
apply their own `1/size` normalization. `fftBitReverse` applies swaps from a
valid, caller-supplied bit-reversal permutation. Focus pre-permutes while packing
its stereo input; VoxShift calls this permutation function. Window design,
twiddle arithmetic, STFT overlap/add, scheduling and scaling stay in consumers.
The routines add no sample delay themselves; a surrounding STFT has its own
window/hop latency. Invalid lengths/tables are unchecked precondition violations.

### Fixed-size plan

```cpp
template<int Size, class T=float> class Radix2FFT {
 public:
  Radix2FFT();
  void run(std::array<std::complex<T>,Size>& values,
           bool inverse=false) const noexcept;
};
```

`Size` is a power of two at least two. Both the final loop doubling and the
twiddle-index product `Size*(Size/2-1)` must fit signed `int` (up to 65536
for a 32-bit int); invalid sizes are compile-time errors. The plan owns
fixed bit-reversal and forward-twiddle arrays; construction uses `T` arithmetic
and transcendental functions to prepare them without heap allocation. Prepare
plans before rendering. `run` accepts natural-order samples, applies bit reversal
and butterflies, and applies `1/Size` scaling only for inverse transforms.
It mutates only the supplied buffer. The plan has no signal history/reset and
can be shared between threads with independent buffers. It adds no audio delay.
`T=float` and `T=double` select storage/table/processing precision; no input
sanitization, windowing or overlap/add is implicit.

Clang builds of the fixed plan compute `half=len/2` and `stride=Size/len` once
per stage, then index twiddles as `j*stride`. This simplifies integer indexing
while preserving twiddle selection, butterfly order and inverse scaling in the
qualified Clang cohorts. GCC and other compilers retain the original combined
`j*Size/len` loop: a hosted GCC default-contraction preservation check differed
with the rewritten path, so its original numerical context is preserved without
changing floating-point flags or acceptance thresholds. This policy
does not promise division elimination on every compiler or target; some already
lower the original power-of-two division to shifts. The focused
`tests/test_runtime_fft.py` regression compares exact scalar output bytes with
the frozen combined body for float/double, sizes 2/4/32/128/2048, both transform
directions, signed zero, subnormal and nonperiodic inputs, under compiler-default
and disabled contraction. This standalone check supplements complete-consumer
validation; it establishes no CPU improvement by itself. Use the separate
[native timing and paired-summary API](api/benchmark.md) for measured workloads.

VoxShift uses `Radix2FFT<2048,float>`. Focus retains its existing table preparation
and uses the raw butterflies instead. These two interfaces retain different
planning and numerical call boundaries. GCC can lower complex arithmetic
differently after splitting a complete FFT method into separate calls, even
when an isolated transform test passes. The fixed plan therefore keeps its
combined permutation/butterfly/scaling method intact. Verify the complete
consumer under its production compiler flags, as well as standalone kernels.

### Prepared prefix plan (explicit opt-in)

Include `<dsp_lab/runtime_prepared_fft.hpp>` explicitly for
`PreparedRadix2FFT<MaxSize,T>`. One setup-time `prepare(MaxSize)` supports every
power-of-two prefix size from 2 through `MaxSize` during processing; logical
length changes do not regenerate tables. The plan owns fixed-capacity tables,
accepts a real complex pointer plus its available object count or a
`std::array<Complex,MaxSize>&`, and preserves every sample beyond the selected
prefix. It never reinterprets one `std::array` specialization as another.

Forward transforms are unnormalized and inverse transforms scale by the logical
prefix's `1/N`. Invalid preparation retains the previous valid plan; invalid or
unprepared transforms return `false` without changing the buffer. `reset()`
invalidates preparation. Setup and processing allocate no memory, and processing
performs no transcendental work. The [complete prefix-plan API and example](api/prepared-fft.md)
specify bounds, ownership, arithmetic, concurrency and validation. This separate
combined numerical boundary has no universal exact-parity or consumer-promotion
claim; existing FFT entry points retain their implementation.

## Filter API

Header: `<dsp_lab/runtime_filters.hpp>`.

```cpp
enum class BiquadArithmetic { sequential, grouped, fused };
template<BiquadArithmetic Form, class T>
T biquadValue(T x, T b0, T b1, T b2, T a1, T a2,
               T x1, T x2, T y1, T y2) noexcept;
template<class T>
T biquadTransposed(T x, T b0, T b1, T b2, T a1, T a2,
                    T& z1, T& z2, T zeroBelow = T(0)) noexcept;
template<class T>
T dcBlock(T input, T& previousInput, T& previousOutput, T pole) noexcept;
```

Coefficients are normalized with `a0=1`; feedback coefficients are subtracted.
`x1/x2` and `y1/y2` are the previous two inputs and outputs. `biquadValue` computes
one direct-form-I output without committing histories. This allows the adapter
to reject invalid output before changing state, or apply a current-input bias
without biasing the stored input history (FATSTACK's contract).

| Policy | Operation grouping |
| --- | --- |
| `sequential` | `b0*x+b1*x1+b2*x2-a1*y1-a2*y2` |
| `grouped` | `(b1*x1+b2*x2) - (a2*y2+a1*y1) + b0*x`, with named temporaries |
| `fused` | Initial `b0*x`, then four explicit `std::fma` operations in coefficient order |

`biquadTransposed` computes `y=b0*x+z1`, then updates
`z1=b1*x-a1*y+z2`, `z2=b2*x-a2*y`. Each updated state is set to zero when its
absolute magnitude is strictly below `zeroBelow`. Zero disables flushing.
The caller must supply finite, stable coefficients and reset its histories to
zero when appropriate. The kernels do not design EQ curves, stabilize an
unstable filter, clamp cutoff, or discard NaNs. Transfer-function phase is
preserved; neither adds a separate lookahead buffer.

`dcBlock` computes `input-previousInput+pole*previousOutput`, commits both
histories, and returns the result. A usual stable rejection pole is `[0,1)`.
Reset both histories to zero. VoxShift retains its own 10 Hz pole design and
its conditional mixing with the drive signal.

## Dynamics and saturation API

Header: `<dsp_lab/runtime_dynamics.hpp>`.

```cpp
template<class T> T finiteSaturate(T input) noexcept;
template<class T> T stereoPeak(T left, T right) noexcept;
template<class T, class Log2, class Exp2>
T compressorReduction(T level, T threshold, T inverseRatio,
                       Log2 log2, Exp2 exp2) noexcept;
template<class T> T softClip(T input, T knee) noexcept;
template<class T>
T rationalDrive(T x, T amount, T biasScale,
                 T driveScale, T compensationScale) noexcept;
template<class T>
T reciprocalControl(T x, T& envelope, T weight, T attack, T release,
                     T threshold, T knee, T floor) noexcept;
```

`finiteSaturate` leaves finite inputs unchanged, maps NaN to zero and maps either
infinity to the same-sign largest finite `T`. It does not constrain finite
audio to `[-1,1]`. `stereoPeak` returns `max(abs(left),abs(right))` with standard
`std::max` semantics; use finite inputs or contain them explicitly beforehand.

`compressorReduction` returns a **gain**, not processed audio. Below threshold
it returns one; otherwise it evaluates
`exp2(fma(inverseRatio, log2(level/threshold), -log2(level/threshold)))`.
`inverseRatio` in `[0,1]` selects limiting through unity ratio (`.1` is 10:1).
The log is evaluated once; supply compatible nonthrowing base-two callbacks.
FATSTACK passes its BSD-noticed fastapprox functions, not the standard library.
A NaN level or invalid/nonpositive threshold returns unity. Intermediate
infinities saturate; a nonpositive ratio returns zero. Negative ordinary levels
therefore pass unchanged below a positive threshold. Detection/rectification,
attack/release, makeup gain and stereo linking belong to the caller.

`softClip` preserves the region below `knee` and uses a tanh transition spanning
`knee..1`, with explicit fused magnitude calculation. Knee clamps to `[0,1]`;
a nonfinite knee becomes one. Knee one gives hard clipping. Input nonfinites
follow `finiteSaturate`. The transfer is odd and bounded to `[-1,1]`; it has no
oversampling, smoothing, state or latency of its own.

`rationalDrive` uses `bias=biasScale*amount`,
`v=x*(1+amount*driveScale)+bias`, then subtracts the biased rational-curve DC and
compensates by `1+amount*compensationScale`, before blending with `x` by `amount`.
For finite inputs use amount `[0,1]`, nonnegative bias/drive/compensation scales;
these ensure denominators stay positive. This function does not clamp or
contain invalid inputs. Amount zero is identity. VoxShift selects `.12,24,2`;
other callers can select symmetric bias zero or different drive/compensation.
It is not interchangeable with tanh clipping or an antialiased waveshaper.

`reciprocalControl` advances the supplied envelope with `asymmetricEnvelope`,
then returns `max(threshold/max(threshold,envelope*weight+threshold*knee),floor)`
using explicit comparison/temporary order. Use finite nonnegative detector
inputs, positive threshold, weights >=0, knee >=0, floor `[0,1]`, and attack/
release weights `[0,1]`. No log or hidden time constant is introduced. Focus's
per-band detector/weight/knee/coefficients stay local. This gain law remains
distinct from `compressorReduction`.

## Delay API

Header: `<dsp_lab/runtime_delay.hpp>`.

```cpp
template<class T = double> class DelayLine {
 public:
  explicit DelayLine(T zeroBelow = T(1e-20));
  void prepare(std::size_t capacity);
  void reset();
  T read(T delaySamples) const noexcept;
  class IntegralWindow {
   public:
    bool readNext(T& output) noexcept;
  };
  std::size_t capacity() const noexcept;
  bool integralWindow(std::size_t firstAge, std::size_t count,
                      IntegralWindow& output) const noexcept;
  void write(T sample) noexcept;
};
template<class Buffer, class T>
T exchangeDelay(Buffer& buffer, std::size_t position, T input) noexcept;
```

`DelayLine` owns a vector. `prepare` allocates at least four samples and resets
its write cursor/state; standard allocation/length errors propagate. `reset`
clears without resizing. Read before write for the documented minimum delay.
`read` uses linear interpolation, clamps requested delay to `[1,capacity-2]`
samples, and substitutes one for nonfinite requests. Wrapped positions that
round to capacity are handled before indexing. Unprepared reads return zero;
unprepared writes do nothing. Writes flush magnitudes strictly below the
constructor's nonnegative `zeroBelow`; zero preserves all finite magnitudes.
Nonfinite sample writes are not implicitly sanitized. Virion selects double
precision and `1e-20` flushing; each effect chooses capacity and modulation.
The successor index uses a bounded wrap comparison after the first index has
been checked, avoiding an integer remainder per read. The interpolation
expression, clamping, reset, allocation behavior and sample timing are
unchanged. This also applies when a sinc reader performs many history taps;
complete-consumer timing is required before claiming a plugin CPU improvement.

`capacity()` reports existing storage and is zero before preparation.
`integralWindow` is available for floating-point `T`. It validates a nonempty
window of integer sample ages, increasing by one from `firstAge >= 1` through
at most `capacity()-2`. Capacity must be exactly representable by `T`. Invalid
setup returns false without modifying the supplied cursor. A default or
exhausted cursor returns false from `readNext` without changing its sample
output. An accepted read reports availability, not sample finiteness.

The cursor borrows existing storage. Do not write, reset, prepare, move or
destroy that delay, or change the floating-point environment, until cursor use
finishes. Copies have independent read positions over the same immutable
history. Setup and reads allocate nothing, throw no exceptions, acquire no
locks and add no audio queue or latency. Each read retains the original
`a + fraction*(b-a)` interpolation with the integer-position fraction prepared
once; replacing it with a raw sample would change nonfinite and signed-zero
behavior. Ordinary fractional reads retain their original API and arithmetic.

```cpp
#include <dsp_lab/runtime_delay.hpp>
dsp_lab::runtime::DelayLine<double> history(0.);
history.prepare(128);
for (int i=0; i<128; ++i) history.write(double(i)/128.);
decltype(history)::IntegralWindow cursor;
if (history.integralWindow(32, 64, cursor)) {
    double value=0.;
    while (cursor.readNext(value)) { /* consume value without mutating history */ }
}
```

`WindowedSincReader::readHistory` uses this checked traversal only when declared
and actual capacities match and the complete window is valid. Other calls
retain the fractional-read fallback. Coefficient/phase lookup, finite checks,
accumulation order and transactional final assignment remain unchanged.

`exchangeDelay` returns `buffer[position]` then writes `input` there. The caller
owns the ring, cursor advance, capacity and reset; position must be in bounds.
A ring of N samples advanced once per sample implements an N-sample delay.
VoxShift uses this for its existing dry alignment, retaining its 2048-sample
latency. This is intentionally different from a fractional delay's read offset.

## Lookahead limiter API

Header: `<dsp_lab/runtime_limiter.hpp>`.

```cpp
template<std::size_t PeakCapacity=1024, std::size_t AudioCapacity=512,
         std::size_t WindowCapacity=129>
class PeakLimiter {
 public:
  static constexpr float ceiling = .98855555f;
  void prepare(int scale, float requestedCeiling=ceiling, int halfWindow=32);
  int latencySamples() const noexcept;
  void process(float& left, float& right) noexcept;
};
```

This float stereo-linked peak guard uses a rolling maximum and two convex
boxcar gain-smoothing windows; accumulations are double. Storage is fixed at
compile time. Call `prepare` before processing. It clears the audio delay and
resets queue/counters/smoothing to unity. There is no separate reset: repeat
`prepare` with the same settings while rendering is stopped.

`scale` and `halfWindow` are positive integers measured in samples;
`half=scale*halfWindow`, peak length `2*half+1`, and each averaging length
`half+1`. Reported/measured signal latency is `2*half` samples. To retain a fixed
time window across rates, the adapter chooses an appropriate scale; the block
does not infer sample rate. Ceiling is a positive finite linear amplitude.

`PeakCapacity` and `AudioCapacity` must be powers of two, at least four.
Window storage must hold `half+1`; peak storage must hold more than `2*half+1`;
audio storage must hold more than `2*half`. Preparation checks requested sizes
before modifying state and throws `std::invalid_argument` if they do not fit.
Default storage supports the historical scales 1..4 at halfWindow 32. Processing
requires finite samples and distinct left/right references; the algorithm has
no oversampled true-peak detection. It limits sample peaks, subject to float
rounding, not arbitrary reconstructed intersample peaks.

Focus retains `focus::PeakLimiter` as a compatibility alias for the archived
Standard processor. Its current **Live** engine does not instantiate it and
continues to report zero latency. Reuse elsewhere must explicitly account for
the limiter's delay in dry/wet routing and host latency reporting.

```cpp
rt::PeakLimiter<> fastGuard, gentlerGuard;
fastGuard.prepare(1, .95f, 16);     // 32 samples of delay.
gentlerGuard.prepare(2, .8f, 32);   // 128 samples of delay.
```

## Optional worker-owned storage

`rt::SpscResource<T>` in `<dsp_lab/rt_resource.hpp>` protects the lifetime of a
single worker-owned `std::unique_ptr<T>` borrowed by one real-time reader. Its
callback lease uses always-lock-free atomics and one weak-CAS attempt, with no
allocation, deletion, locking or retry loop. The worker withdraws and reclaims
storage only after the current lease releases; the consumer owns object
allocation, mutable-data synchronization and audio shutdown. Read the complete
[API, ownership, reclamation and runnable example](RT_RESOURCE.md) before use.

## Dedicated CPU placement for render workers

`<dsp_lab/runtime_thread_placement.hpp>` provides setup-time placement on GNU
Linux ARM64. The caller supplies the worker count, owns its render threads,
and decides when to use general scheduling. Affinity limits where these
workers can run. Other processes and plugin instances can still use those
CPUs.

| Operation | Contract |
| --- | --- |
| `ThreadCpuMask captureThreadCpuMask() noexcept` | Snapshot the caller's effective affinity. The GNU Linux ARM64 overload accepts the `pthread_t` of a known-live worker. Read errors produce an empty mask. |
| `mask.intersected(other)`, `mask.count()`, `mask.contains(cpu)` | Intersect eligible logical CPUs, count them or test membership without system calls. |
| `discoverDedicatedCpus<MaxWorkers>(requested, mask) noexcept` | Read topology for eligible logical CPUs from sysfs. The overload without a mask captures the caller's affinity. Discovery leaves all thread masks intact. |
| `ThreadCpuMask discoverPerformanceCpuPool(mask) noexcept` | Return the complete unambiguous preferred group inside the supplied mask, or an empty mask. The overload without a mask captures the caller's eligibility. The OS can schedule workers across the group. |
| `plan.count()`, `plan.cpu(index)` | The plan contains exactly `requested` distinct CPUs, or is empty. An out-of-range lookup returns `-1`. |
| `ScopedThreadCpuAffinity::pin(cpu) noexcept` | Pin the caller to an eligible logical CPU. The GNU Linux ARM64 overload `pin(cpu, thread)` can pin a known-live worker. Success requires a singleton effective mask on readback. |
| `ScopedThreadCpuAffinity::restrictTo(pool) noexcept` | Apply the intersection of a pool and the target's original mask, with exact effective-mask readback. The GNU Linux ARM64 overload `restrictTo(pool, thread)` targets a known-live worker. Empty/disjoint pools fail without broadening eligibility. |
| `ScopedThreadCpuAffinity::restore() noexcept` | Restore the captured mask and verify readback. A false result indicates incomplete restoration, for example after a cpuset change. Destruction attempts restoration when a lease still owns a pin. Portable fallback has no mask to restore. |

The topology reader prefers the highest scheduler-capacity group available in
the supplied mask. Where capacity does not distinguish CPUs, a known common
MIDR model is sufficient. Cortex-A76 is preferred over Cortex-A55 on mixed
systems with that known pair. An A55-only mask can select A55 CPUs. Ambiguous
topologies, an insufficient preferred group, invalid requests and other
platforms produce an empty plan. Logical CPU IDs follow the kernel's current
enumeration and are limited to `CPU_SETSIZE` in the GNU affinity ABI.
These topology guarantees apply to discovery results. A manually constructed
`DedicatedCpuPlan` does not validate supplied CPU IDs or uniqueness.

Repeated one-CPU discovery requests can select the same first logical CPU in
every instance. Complete pool discovery instead retains every eligible CPU in
the preferred group. Multiple instances may share that pool and let the kernel
balance their workers; the API reserves no CPU and supplies no cross-instance
load or throughput guarantee. See the [pool and lifetime contract](api/thread-placement.md).

For multiple workers, capture their original masks and intersect them before
choosing a plan. Keep one lease per assigned worker while placement is active.
The lease records that worker's original mask before its first pin and allows
reassignment within that mask. A lease has a single owner and follows one
target until restored. Coordinate calls so each target remains live through
capture, assignment, and restoration, with no competing affinity changes.
If an assignment fails, explicitly restore every lease used in that attempt
before using the general scheduler and handle a reported restoration failure.
`restrictTo` may narrow a supplied pool to the target's inherited eligibility;
it cannot expand it. Reassignment between a pool and a singleton uses that same
initial eligibility. Destruction is a best-effort restoration attempt, so an
accepted restoration requires an explicit successful `restore()` while the
target is still live.

Discovery can allocate via stdio and block while reading sysfs. Capture, pin
and restore use affinity system calls and do no sysfs reads. Run all these
operations outside audio callbacks, with work quiescent during placement
changes. On unsupported platforms pin and pool restriction return false and
discovery is empty.
The API leaves priorities and system CPU policy intact. Use the usual
platform thread linker flags, for example `-pthread` with GCC or Clang.

```cpp
#include <dsp_lab/runtime_thread_placement.hpp>
#include <thread>

int main() {
    bool restored = true;
    std::thread worker([&] {
        const auto plan = dsp_lab::rt::discoverDedicatedCpus<1>(1);
        dsp_lab::rt::ScopedThreadCpuAffinity lease;
        const bool pinned = plan.count() == 1 && lease.pin(plan.cpu(0));
        // Run the worker loop here, whether it is pinned or unpinned.
        if (pinned) restored = lease.restore();
    });
    worker.join();
    return restored ? 0 : 1;
}
```

## Build and regression helpers (Python)

`dsp_lab.cpp.get_include()` and `cmake_dir()` locate installed resources;
`include_flags()` returns compiler argument tokens that safely retain spaces.
`runtime_mounts(mounts)` returns SDK-style host/guest mount pairs including the
installed headers, sorted longest-host-path first without mutating the input.
This supports container compilers without copying headers.
`run_mpc_build(sdk, arguments, extra_flags=(), optimization=None, target_flags=None)` adapts an external SDK's
`COMMON_FLAGS/main` interface in memory, appends the shared include path and
caller flags, and leaves its source/configuration unchanged. It rejects known
fast-math flags rather than changing a product's numerical recipe silently.
Its in-memory Docker adapter adds the same external header mount.
`target_flags` maps `native`, `arm32` or `arm64` to compiler/linker argv tokens,
for example `{'arm64': ['-DENABLE_KERNEL=1', '/build/arm64/kernel.o']}`.
Only the matching build method receives those copied tokens, appended after
its assembled flags; they do not persist after the method returns or raises.
This follows the SDK's sequential build model. The caller owns target policy,
compatible object architecture and any external paths/container mounts. An
unknown target, shell string, non-string token or unsafe math flag is rejected.
Use `python -m dsp_lab.cpp SDK PROJECT [builder arguments]` for the default
recipe. This executes user-selected SDK code and is a setup-time operation.

`compare_programs` compiles one caller-owned deterministic C++ probe against two
sets of include paths and compares raw stdout bytes. Each variant records the
SHA-256 of its actual compiled binary immediately after compilation and before
execution or scratch cleanup, alongside output
SHA-256, source, compiler and complete build arguments. The binary is not retained;
the hash identifies that local build and is not a cross-platform reproducible-build
promise. `compare_git_revision`
exports tracked C/C++ source files from a locally available immutable commit,
then uses the same mechanism against the working tree. Neither performs network
fetches or modifies Git/SDK state. Both use independent temporary working
folders, preserve stderr separately, fail on compiler/program errors, enforce
per-process timeouts and clean results/binaries on failure as well as success.
Reports retain hashes, byte counts, first differing byte, source/build identity
and compiler version. Generated audio is transient. See the
[generated Python reference](reference.md#dsp_lab.cpp.compare_git_revision) for
complete signatures and exception contracts.

## Validation and extending the boundary

Run the mathematical/behavioral contract suite with:

```sh
python -m unittest discover -s tests -p test_runtime_api.py -v
```

It checks the FFT against a direct DFT, inverse scaling, smoothing endpoints,
filter/DC impulse and step behavior, fractional wrap/interpolation, compressor
ratios, clipping curves, multiple limiter settings/latencies, capacity errors,
allocation-free processing and a negative control that detects changed output.
The C++ test also runs under CTest with `-DDSP_LAB_BUILD_TESTS=ON`.

Each consumer's `tests/runtime_reuse.py` records its pre-extraction commit and
compiles its own probe against both implementations with identical flags.
Require exact same-platform output for behavior-preserving extractions. Retain
original unfitted output and failed cases. This establishes the measured source
parity cohort; separately validate actual native/VST/MPC adapters, CPU, hardware
and listening acceptance where relevant.

Prefer a shared block with explicit parameters for a genuine common mechanism.
Use compile-time policies when precision or arithmetic must remain distinct;
keep sound-specific formulas, tables and topology in the plugin. Do not
parameterize by plugin name, silently change approximation libraries, merge
different detector/transfer laws, or add an unused generic framework in advance
of a concrete need. Document new arguments, state/reset, bounds, allocation,
latency and evidence alongside the change.

## Optional FIR kernels

The [double-precision FIR/CMSIS API](api/cmsis_fir.md) provides explicit newest-first and optional CMSIS backends, polyphase interpolation, phase-zero decimation, state-preserving capacity growth and external-source build support. Existing runtime defaults are unchanged. CMSIS is an optional Apache-2.0 C dependency; selecting it does not imply numerical identity or hardware speedup.

## Performance building blocks

[Paired double arithmetic, exact zero-input certificates and serial process timing](RUNTIME_PERFORMANCE.md) document their policies, ownership, examples and limits. These are opt-in APIs; existing kernels and consumer behavior are unchanged.

## Delayed-last block filtering

[`biquadDf1DelayedLastBlock<T>`](CALLBACK_BLOCK_FILTERS.md) retains the explicit direct-form-I arithmetic and caller-owned history while processing a buffer in place. The API guide documents the precision/grouping, independent-lane policy, count/nonaliasing preconditions, reset/ownership, no-allocation behavior and zero added buffering latency.

## Explicit CPU arithmetic policies (1.2.0.dev7)

These four independent headers add no plugin-specific defaults. The caller
selects the policy, domain, control cadence and reset points. They are MIT-owned
arithmetic, with no Faust, Signalsmith or CMSIS dependency. Changing rounding
or pruning histories is an approximation; validate the complete consumer.

| Header / API | Inputs and result | State, errors and timing |
| --- | --- | --- |
| `runtime_float_quantize.hpp`: `template<unsigned Drop, bool Nearest> float quantizePositiveFloat(float) noexcept` | IEEE binary32 positive normal input; `0 < Drop < 23` low encoding bits are discarded. `Nearest=true` uses half-up rounding, otherwise truncation. Returns the quantized linear value; callers decide which gains/frequencies are eligible. | Stateless. Signed zeros, negative/subnormal/nonfinite encodings and a rounded overflow pass through unchanged. Unity is exact. No allocation, locks or sample delay. |
| `runtime_fused_tdf2.hpp`: `double biquadFusedTdf2(double x, double b0, double b1, double b2, double a1, double a2, double& z1, double& z2) noexcept` | Normalized real biquad coefficients; computes `y=b0*x+z1`, updates transposed histories with explicit binary64 `std::fma`, and returns `y`. | Caller exclusively owns two persistent histories; zero both to reset. No clipping or denormal/nonfinite repair. No allocation/locking or buffering; frequency-dependent filter phase remains. |
| `runtime_reflected_mapped.hpp`: `ReflectedMappedDC` | `bool prepare(const std::array<double,3>& mappedNumerator, double analogDC) noexcept`; `bool valid() const noexcept`; `bool design(double u, double v, Coefficients&) const noexcept`. The normalized coefficient result has `b0,b1,b2,a1,a2` doubles. `u=mapping^2*radius^2`, `v=mapping*radius*(-2*cos(angle))`. All are dimensionless. | `prepare` validates finite positive endpoints/DC and finite bounded numerator terms. It replaces prepared state; unsuccessful preparation invalidates it. `design` returns false for unprepared, singular or exceptional endpoints before assigning the result. Caller retains the original fallback. Cancellation changes rounding. No filter histories, processing allocation, locking or delay. |
| `runtime_tiny_state.hpp`: `template<class T> bool pruneTinyState(T& state, T threshold) noexcept` | Floating `T`; same units for state/threshold. Finite nonzero magnitudes strictly below a finite positive threshold become same-sign zero. Returns whether state changed. | Existing zeros/nonfinites and invalid thresholds preserve state bits. Caller owns cadence and must invalidate any dependent idle certificate after a change. No hidden global state, allocation, locks or delay. |

`ReflectedMappedDC::designPair(const ReflectedMappedDC&, const ReflectedMappedDC&,
DoublePair u, DoublePair v, PairCoefficients&) noexcept` applies the same design
to two independent prepared sections. `PairCoefficients` contains the same five
names as two-lane values. A failure in either lane leaves the whole result
unassigned. Inputs must describe valid real mapped sections; the helper does
not choose poles, frequencies, gain laws, topology or caller fallback.
Prepared objects can be copied by value; do not mutate them concurrently.
The range checks use explicit conservative bounds of `1e-150`/`1e150` in the
header. The numerator/DC scales and dynamic mapped endpoints must remain in
that documented finite domain.

Example (all setup and state are caller-owned):

```cpp
#include <dsp_lab/runtime.hpp>
namespace rt = dsp_lab::runtime;
float gain = rt::quantizePositiveFloat<7, true>(1.001f);
double z1 = 0, z2 = 0;
double sample = rt::biquadFusedTdf2(1., .5, 0., 0., -.5, 0., z1, z2);
bool changed = rt::pruneTinyState(z1, 1e-16); // Explicit approximate policy.
rt::ReflectedMappedDC designer;
rt::ReflectedMappedDC::Coefficients coefficients;
bool prepared = designer.prepare({3., 0., 1.}, 1.);
bool designed = prepared && designer.design(1., -1., coefficients);
// Check designed and run the consumer's original designer on failure.
```

Run the executable contracts through either `python -m unittest discover -s
tests -p test_runtime_cpu_policies.py -v` or the CMake `DSP_LAB_BUILD_TESTS=ON`
targets. They cover encoding boundaries, idempotence/error bounds, invalid
inputs, analytic filter impulses/reset, scalar/two-lane agreement and failed
output assignment. These kernel checks alone do not establish a consumer's
perceptual quality or whole-plugin CPU savings. Retain the consumer's compiler
contraction/denormal settings and measure actual wrapper workloads separately.

## Optional compensated tracker and float storage sinc

These C++17 headers are explicit opt-ins. Including `runtime.hpp` or using the
existing actual `RollingYin` and `WindowedSincReader<T,Taps,Phases>` classes keeps
the strict entry points, bodies, defaults, result/config types and storage layout.
The strict sinc class has only an additive friend declaration. No existing class
is replaced by an alias. These blocks add no external runtime dependency.

The mechanisms own no plugin policy: the caller chooses signal-chain topology,
frequency ranges, coefficient cutoff, numeric magnitude limits, grid, backend,
estimate cadence and acceptable output error. Approximate arithmetic is not an
assertion of strict, cross-platform or whole-consumer equivalence. Rebuild
consumers that select these types and qualify their complete compiled output.

### `runtime_pitch_neumaier.hpp`

```cpp
enum class RollingYinBackend { scalar, neon4, neon4TwoSum, neon4SoA, neon4SoATwoSum, neon4SoATwoSumInterleaved4 };
enum class RollingYinLagStorage { interleaved, separate };
enum class RollingYinLagUpdate { eager, deferred8 };
enum class RollingYinStartupLagUpdate { eager, deferred8 };
enum class RollingYinReplayOrder { serialPairs, interleaved4 };
template<RollingYinBackend Backend = RollingYinBackend::scalar,
         RollingYinLagUpdate LagUpdate = RollingYinLagUpdate::eager,
         RollingYinStartupLagUpdate StartupUpdate = RollingYinStartupLagUpdate::eager>
class NeumaierRollingYin;
```

Only these closed values are supported; unknown cast values fail at template
instantiation. `requestedBackend`, `lagUpdatePolicy`, `startupLagUpdatePolicy`,
`lagStoragePolicy` and `maximumPendingSamples` are static constants. `compiledBackend()` reports the
arithmetic backend: on AArch64 it returns the request except that `neon4SoA`
reports `neon4` and both `neon4SoATwoSum` requests report `neon4TwoSum`; on other targets
every request reports the existing `scalar` fallback. `lagStoragePolicy`
reports `separate` for every SoA request, including its non-AArch64 scalar
fallback; all other requests report `interleaved`.
A request does not prove emitted instructions or a CPU improvement. The backend uses four independent lag lanes,
not a horizontal combination of lag evidence. The implementation requires the
same Clang/GCC local contraction controls as `RollingYin`; compile without
fast-math or reassociation. Scalar squares materialize their binary64 rounding;
NEON squares retain the reviewed explicit FMUL boundary.

Backend values `scalar=0` and `neon4=1`, existing two-argument source use and the
`scalar,eager` defaults retain their existing identities. The added third
argument defaults to eager startup. Appended value
`neon4TwoSum=2` selects interleaved lag storage and an optional AArch64 paired
TwoSum residual for eager updates only. `neon4TwoSum,deferred8` fails a
compile-time assertion on every target. Appended `neon4SoA=3` selects separate
double high/low lag vectors with ordinary Neumaier arithmetic and supports both
eager and deferred8. Appended `neon4SoATwoSum=4` combines existing separate
storage with the existing paired TwoSum helper. Explicit deferred8/startup8
selection keeps those schedules; eager/eager remains the template default.
Old scalar/neon4 and interleaved TwoSum specializations retain `std::vector<Sum>` itself; only SoA adds a vector
control object and a prepare allocation. Preparation remains transactional;
processing, queries, reset and repair allocate nothing.

The policies preserve history precision, rounded squares, scalar seams, energy,
normalization, full lag coverage, counters, clocks and state rules. TwoSum's
bounded separate-prototype qualification used RNE, masked traps, FZ off/on and
contraction off/fast on Apple AArch64 without fast-math. The tracker neither
checks nor changes that FP environment. Separate SoA eager/deferred8 prototype
checks also passed in that cohort. Fresh source-bound compiled/default/state
and consumer checks remain required for this merged header. The active VoxShift
profile3 schedule is deferred8, so its relevant SoA path includes the complete
flush; eager isolated instruction counts do not describe that baseline.
See the [policy contract and runnable example](api/neumaier-policies.md).
The new composition's scalar seams, current-query replay and energy remain
Neumaier; retain any strict query/materialization or FZ failure. Its
[method references and source-only qualification scope](api/neumaier-policies.md#method-references)
provide no new algorithm or CPU/deadline claim. Measure actual target
size/alignment equality with ordinary SoA before a performance comparison.

The appended backend `neon4SoATwoSumInterleaved4=5` selects
[four-lag replay ordering](api/neumaier-interleave.md) only with both schedules
explicitly `deferred8`. Existing values 0–4 retain `serialPairs` and their original
bodies, three-argument template arity, type identities and defaults. On AArch64, two independent lag
pairs advance through each pending frame together when all history spans are
contiguous; the original pair path handles wraps and remaining pairs, and
startup frontiers/scalar tails stay unchanged. `requestedReplayOrder` records
the request; `compiledReplayOrder()` reports it on AArch64 and `serialPairs` on
other targets, which retain their original scalar fallback. This adds no data
members, buffers, preparation work, allocation, output queue or changed clock.
The per-lag arithmetic and count/clear order are retained; inter-lag instruction
and masked FP exception timing can differ. This source prototype has no CPU or
complete-consumer qualification. Rebuild consumers selecting the new distinct
type; this source prototype makes no general C++ binary ABI guarantee.

The public preparation/push/query signatures use existing `RollingYinConfig`
and `RollingYinResult`:

```cpp
void prepare(const RollingYinConfig&); // validates/allocates, may throw
void reset() noexcept;
RollingYinResult push(double sample) noexcept;
const RollingYinResult& result() const noexcept;
bool prepared() const noexcept;
bool ready() const noexcept;
std::size_t minimumLag() const noexcept;
std::size_t maximumLag() const noexcept;
std::size_t requiredHistorySamples() const noexcept;
double differenceAtLag(std::size_t lag) const noexcept;
double normalizedDifferenceAtLag(std::size_t lag) const noexcept;
void flushPendingLagSums() noexcept;
```

Sample rate and frequency settings/results use Hz. Window, cadence, lag, period
and clocks use samples. Input/RMS are linear amplitudes; confidence, threshold
and normalized differences are dimensionless. The config defaults remain those
of the strict class. The sample rate and minimum Hz must be positive finite;
maximum Hz must be greater than minimum Hz and at most half the sample rate.
`windowSamples>=2`, finite `0<threshold<1`, finite `silenceRms>=0`, and
`estimateCadence>=1` are required. The ceil/floor lag interval must contain an
integer lag. Invalid arguments throw `invalid_argument`, storage-size overflow
throws `length_error`, and allocation can throw. All preparation failures leave
the previous complete stream/configuration intact. Preparation stores a
binary64 history plus binary64 lag high/low sums, energy and normalized curves.

Each accepted sample adds its separately rounded newest squared difference,
then removes its separately rounded oldest squared difference at every live
lag. Ordinary scalar/neon4/SoA Neumaier updates retain the magnitude-selected
high/low expression order. Explicit eager `neon4TwoSum` changes only the paired
lag residual to its documented expression, without low renormalization.
Nonzero counters clear empty sums to positive zero. Numerically invalid or
negative evidence is rejected rather than clamped. Pitch search, interpolation,
readiness and estimate clocks follow the existing tracker contract.

Eager has no pending-count storage. Deferred8 retains eight extra binary64
history slots and a pending count. With the default startup policy, startup
stays eager through the first ready estimate. Explicit
`RollingYinStartupLagUpdate::deferred8` also batches valid observed pairs during
startup; it requires `RollingYinLagUpdate::deferred8` and flushes before the
unchanged first ready estimate. It adds no storage beyond that deferred owner.
The [startup contract and runnable example](api/neumaier-startup.md) specify
partial-history support, queries, floating-point preconditions and validation
limits. Later pushes carry at most seven chronological lag updates and flush
at eight or immediately before each original estimate. Energy, accepted-sample
clock, readiness and estimate publication stay on the original input clock.
No audio output or audio queue exists. `requiredHistorySamples()` reports the
original acquisition requirement, excluding retention-only slots.

`differenceAtLag()` is the current complete sum; deferred8 replays pending work
into a const local sum in O(pending), without flushing or publishing.
`normalizedDifferenceAtLag()` remains the last published curve. Invalid,
unprepared or incomplete queries return NaN. `flushPendingLagSums()` commits
pending lag work only, with no estimate or public-clock change; eager is a no-op.
Calling it at callback end changes scheduling and requires its own qualification.

Before preparation, pushes return the cached default result. Nonfinite or
square-unsafe samples reset a prepared instance and discard the offending
sample. `reset()` retains storage/config and clears every history, pending count
and result without allocating; it is O(prepared storage), not O(1). Prepared
push/query/reset allocate nothing and perform no locks or host I/O. Operations
are serialized per instance. Copying is deleted; same-specialization moves are
noexcept complete state transfers, leaving the source safely unprepared.
Self-move preserves state. Move assignment can release destination storage and
belongs outside processing; policy-to-policy state conversion is unavailable.

Deferred8 changes the per-push timing of floating-point flags/traps, including
const local replay. NEON error branches may evaluate arithmetic not selected by
the scalar branch. No general flag, trap or errno parity is promised. The blocks
never change rounding, FPCR/MXCSR, exception masks or FTZ/DAZ. Qualification uses
a declared rounding/denormal environment with masked traps. Trap-enabled
execution and long tiny-tail acceptance remain separate evidence.

#### Explicit finite-negative lag repair

The same header provides an additive, explicit arithmetic policy. Ordinary
`push()` never invokes it; the default/strict path still rejects negative
evidence. The tracker owns no repair policy, budget or statistics.

```cpp
enum class RollingYinNegativeDifferencePolicy { none, literalWindowRecompute };
struct RollingYinNegativeDifferenceStatistics {
    std::uint64_t lagRepairAttempts = 0, lagRepairs = 0;
    std::uint64_t estimateRecomputations = 0, rejectedCalls = 0;
    std::uint64_t pairEvaluations = 0, budgetRejectedCalls = 0;
};
struct RollingYinLiteralLagRepair {
    std::size_t lag = 0, nonzeroPairs = 0;
    double high = 0., low = 0.;
};
RollingYinResult applyNegativeDifferencePolicy(
    RollingYinNegativeDifferencePolicy policy,
    RollingYinNegativeDifferenceStatistics& statistics,
    RollingYinLiteralLagRepair* scratch,
    std::size_t scratchCapacity,
    std::size_t maxPairEvaluations) noexcept;
```

`none` and unknown enum values are literal no-ops, including counters. Select
`literalWindowRecompute` immediately after this sample's ordinary updated,
ready, unvoiced `push()` and before consuming that result. The estimate must
name the current accepted-sample clock (`estimateSample==samplesSeen`). Deferred8
must have zero pending samples; ordinary `push()` flushes them before every
estimate. The operation never pushes, flushes, replays, advances a clock,
changes cadence/readiness or acquires additional history. Other eligibility
states return the cached result unchanged. A finite current normalized curve
also returns immediately: ordinary silence or threshold rejection needs no
lag scan. The ordinary estimator invalidates the whole curve on numerical
failure, including any negative raw lag or invalid energy.

For each finite-negative raw sum in lags `1..maximumLag()+1`, reconstruction
uses exactly `W=windowSamples` retained pairs at the current clock:
`sum(age=1..W, square(x[n-age+1]-x[n-age+1-lag]))`. The final lag is interpolation
support, even when outside the pitch search. There is no selected-lag exception,
epsilon/clamp, magnitude tolerance, gain fit, history shortening or threshold
change. Each square rounds to binary64 before the existing Neumaier positive-term
sum; history, arithmetic and staged high/low values stay binary64. The original
estimator then runs at the same clock and may still reject voicing.

`scratchCapacity` counts `RollingYinLiteralLagRepair` records, not bytes.
Allocate/resize scratch outside processing; `maximumLag()+1` records cover
every possible negative lag. A smaller capacity is permitted but rejects the
whole call when insufficient. Scratch must be exclusively writable, must not
overlap tracker storage or statistics, and must remain alive for the entire
call. The tracker retains no scratch pointer. Serialize all operations and
keep tracker/statistics/scratch alive and stable during the call; this is not a
thread-safety or alias-detection facility.

`maxPairEvaluations` counts literal squared pairs per call. Before evaluating
any pair, the operation checks multiplication overflow and requires
`negativeLagCount*W <= maxPairEvaluations`. Zero permits no repair. Overflow or
excess budget increments both rejection counters and evaluates zero pairs.
This bounds reconstruction work, not complete callback time: numerical-failure
calls also scan the full raw curve, retained history and prospective normalized
curve. The operation allocates nothing, takes no locks and performs no I/O.

All raw lags must be finite, energy finite/nonnegative and the entire required
retained sample support finite and within the tracker's existing square-safe
input bound. Any NaN/Inf, unsafe history, nonfinite literal sum, insufficient or
null scratch, or nonfinite prospective normalization rejects conservatively.
All reconstructed lags/counts are staged, then the entire prospective curve is
preflighted with the original normalization expression before any tracker edit.
A failure preserves every tracker accumulator, count, result, curve and clock;
scratch and caller statistics may change. Successful commit replaces all
negative sums/nonzero counts together and re-estimates once. No partial repair
is published. Ordinary nonfinite-input reset/discard behavior is unchanged.

Counters saturate at `uint64_t` maximum. `lagRepairAttempts` counts literal lag
reconstructions started, `lagRepairs` counts committed lag replacements,
`estimateRecomputations` counts successful same-clock re-estimates,
`pairEvaluations` counts actual evaluated pairs, `rejectedCalls` counts eligible
repair preflight/reconstruction failures, and `budgetRejectedCalls` counts its
overflow/excess-budget subset. Ineligible/no-negative calls leave counters
unchanged. The caller owns aggregation and reset policy; tracker `reset()`,
`prepare()` and moves neither retain nor clear external statistics or scratch.
Repair adds no tracker members and changes no move/reset lifetime contract.

See [the complete original synthetic example](../examples/cpp_negative_difference_repair.cpp).
Its setup allocates `std::vector<RollingYinLiteralLagRepair>(maximumLag()+1)`;
processing calls `push(sample)` and, on an updated unvoiced result, explicitly
calls the policy with that workspace and a caller-chosen pair budget. Selecting
`none` retains strict behavior. Prepared repair adds no audio output queue or
sample delay; acquisition length, estimate age, renderer response and callback
execution time remain separate quantities. Extra cold CPU work requires complete
consumer callback/deadline/tail measurements; a pair budget is not an admission
claim. Sound topology, acceptance thresholds and callback counter policies stay
with the consumer.

Run `python -m unittest discover -s tests -p test_runtime_optional_precision.py
-v` or CMake tests `dsp-lab-negative-difference-off`,
`dsp-lab-negative-difference-fast` and `dsp-lab-negative-difference-example`.
The maintained tests use independent synthetic arithmetic-failure injection,
not consumer input history. They cover both eager/deferred success, explicit
none, exact pair/counter/clock accounting, budget overflow/zero/W-minus-one,
scratch capacity/null, pending/current-estimate guards, NaN/Inf/unsafe support,
multi-lag and normalization-overflow transactions, saturation, caller-owned
reset/move behavior, no duplicate repair, continuation cadence, valid unvoiced
curves and allocation-free calls. These are API contracts; complete consumer
quality, target hardware CPU and listening acceptance require separate evidence.

### `runtime_certified_history.hpp`

```cpp
template<class T = double, class Epoch = std::uint64_t>
class CertifiedDelayHistory;
```

Use explicit `<float>` for binary32 sample storage. `T` must be IEEE binary32 or
binary64. The owner holds exactly one zero-floor `DelayLine<T>`, one unsafe byte
per slot, an O(1) unsafe count, a cursor, a borrow count and nonwrapping epoch
metadata. It does not retain a second sample ring. `Epoch` is unsigned integral
and non-bool; the default production width is `uint64_t`. Narrow epochs exist to
exercise exhaustion in tests, not as an audio-quality setting.

`bool prepare(size_t requestedCapacity,T maximumMagnitude)` is setup only.
Capacity is `max(requestedCapacity,4)` and at most `2^numeric_limits<T>::digits`
(2^24 for float). The positive finite normal magnitude bound must be at most
`numeric_limits<T>::max()/2`. Invalid arguments, busy owners and exhausted epochs
return false; allocation exceptions propagate. Either failure preserves prior
sample/cursor/certificate state. Success prepares zero history and increments
the epoch. `bool reset() noexcept` retains storage and zeroes the ring and
metadata in O(capacity), without allocation. It returns false without mutation
when unprepared, borrowed or exhausted.

`bool write(T) noexcept` is O(1), stores all sample bits and updates only the
overwritten slot's classification. Both exact zero signs and finite normal
values of magnitude at most the bound are safe. Nonzero subnormals, nonfinite
values and over-bound values are stored unchanged and make the aggregate
certificate false until overwritten/reset. Classification uses integer bits
and is independent of FTZ/DAZ. A true write means the mutation succeeded; use
`certified()` or `unsafeSlotCount()` to inspect the whole history. False writes
are transactional. Check every preparation/reset/write refusal in the caller.

`ReadBorrow` is a scoped const token obtained with `bool borrow(ReadBorrow&)`.
Owner and token are noncopyable/nonmovable and require stable addresses. Multiple
const borrows, including duplicate histories in a reader call, are allowed.
While any borrow lives, writes/reset/prepare refuse even when uncertified. This
is serial lifetime enforcement, not a lock or thread-safety guarantee.

`ReadBorrow::rawIntegralWindow(firstAge,count,RawWindow&)` returns a bounded
raw-span cursor. A span contains ascending-address live objects; consume from
its final element toward its first to advance in age. The owner and originating
borrow must both remain alive at stable addresses until consumption ends. Token
release/reborrow invalidates old windows by generation. This protects reuse of
live tokens, not C++ use-after-destruction. No owner may be destroyed while
borrowed. No token/window should escape a reader call. `underlying()` is a const
legacy compatibility view with the same serial lifetime obligation.

Owner epoch exhaustion refuses subsequent mutation, and token-generation
exhaustion refuses token reuse instead of wrapping. Recreate the exhausted
owner/token safely outside processing; never reset an epoch counter manually.
Queries include `prepared`, `certified`, `capacity`, `unsafeSlotCount`,
`activeBorrows`, `epoch` and `maximumMagnitude`. A certificate is a numerical-read
precondition and says nothing about a whole consumer's sound or CPU acceptance.

### `runtime_resampling_float.hpp`

```cpp
enum class SincMixedPrecision { float32Fma };
enum class SincMixedBackend { portableFma, neon4 };
template<class Output = double, std::size_t Taps = 64,
         std::size_t FallbackPhases = 1024,
         std::size_t FloatPhases = FallbackPhases>
class FloatStoredSincReader;
```

Output is currently statically required to be exactly double. Taps are even
and at least four; phase counts and products must fit the strict reader's
compile-time bounds. `FloatPhases` is a positive exact divisor of
`FallbackPhases`, no larger than it. Both sample formats require IEEE
binary32/binary64. Static constants expose `taps`, `phases` (fallback grid),
`preparedPhases` (float grid), `coefficientBytes`, `leftSupport=Taps/2-1` and
`rightSupport=Taps/2`. Closed precision/backend values reject unsupported casts.
`compiledBackend<Backend>()` returns the request on AArch64 and `portableFma`
elsewhere. The portable path uses `std::fma(float,float,float)` and may call a
library on x86; no x86 CPU qualification follows from semantic fallback.

`bool prepare(double cutoff,SincPhaseInterpolation) noexcept` is transactional.
Cutoff is a finite fraction of Nyquist in (0,1]; interpolation is `nearest` or
`linear`. The original complete fallback bank is designed and normalized in
double, then exact nested rows are selected and narrowed once to the float
bank. The smaller grid is never directly redesigned. Invalid preparation returns
false without changing the old reader. Success may retain a valid double bank
with an ineligible float path. A reduced grid uses the float path only for
linear interpolation; nearest selects the full original fallback bank.

The object owns inline coefficient banks and flags, not audio. Preparation and
large temporaries/copies/moves belong outside processing and require the host's
setup stack budget. Ordinary memberwise copies/moves copy complete banks and
flags without allocation but cost O(bank size). No persistent borrow, shared
pointer, read cache, lazy initialization, runtime backend field or output queue
is stored. There is no reset method: prepare outside processing. Reads perform
no allocation, coefficient design, transcendental design, reader mutation,
locks or host I/O.

The no-policy `readHistory(DelayLine<Output>,capacity,age,output)` and
`readPeriodic(Output*,size,position,output)` use strict double arithmetic. Float
storage overloads use double geometry/interpolation/arithmetic over the already
rounded stored values. History fallback calls
`DelayLine<float>::readWithArithmetic<double>()`; casting `read(float)` after the
fact is not equivalent. No fallback reconstructs discarded double source bits.

Explicit checked methods are
`readHistoryWithPolicy<Precision,Backend>`,
`readHistoriesWithPolicy<Precision,Backend,Channels>` and
`readPeriodicWithPolicy<Precision,Backend>`, for float and double stored inputs.
The multichannel history method takes `array<const DelayLine<Storage>*,Channels>`,
matching capacity array, one shared age in samples, and `array<double,Channels>`
output. Histories can have different capacities/cursors. Checked eligibility
retains magnitude/normal guards. Prepared phase coordinates, floor selection
and mix construction stay double; interpolation and convolution narrow to
binary32 FMA only on the explicit mixed path. Mix zero and the final row do not
read a following coefficient row. Scalar and NEON reduction order can differ.

`readCertifiedFloatHistoryWithPolicy<Precision,Backend,Epoch>` and its plural
`<Precision,Backend,Channels,Epoch>` overload borrow
`CertifiedDelayHistory<float,Epoch>` instances for the call. All borrows,
geometry and aggregate certificates are checked before unchecked convolution;
the conservative coefficient/magnitude proof applies to at most 2^20 taps.
Unsafe/wide histories restart through the checked mixed path, which can itself
restart in complete double arithmetic. Zero, subnormal or nonfinite final float
sums also restart the complete checked call. Fallback can duplicate work and
makes no CPU-saving promise. No threshold specific to a plugin lives here.

All scalar and multichannel failure exits preserve caller output bits. A
multichannel read stages every value and commits only after every channel
succeeds, including later-channel/fallback faults. Null pointers fail;
`Channels>0` is static and duplicate histories are valid. Raw loads split at
every source seam and never extend outside live objects. Pointers to periodic
tables must cover `size` live objects; size is nonzero and within the documented
2^53 double-coordinate check. Finite positions wrap cyclically, and tables
shorter than support intentionally repeat indices. This is not authorization
to fabricate giant arrays or dereference non-live memory.

All history support ages must be written or intentionally zero-reset. The
inherited sinc coordinate geometry is
`floor(age) in [leftSupport+1,capacity-2-rightSupport]` with
`capacity>=Taps+2`; ages are never silently clamped by the sinc reader. Float
history capacity is at most 2^24. Callers serialize histories while raw reads or
const borrows are consumed. Arbitrary nonfinite stored values retain complete
fallback/failure semantics; approximate calls do not promise general strict
floating-point flag/trap/errno parity. No block changes the process FP environment.

`narrowFloatNormalOrZero(double,float&) noexcept` is an explicit one-value
boundary for caller-staged table publication. It accepts supported normal/zero
values, preserves zero sign, narrows once and leaves output unchanged on refusal.
The caller stages the entire table transaction before publishing it.

### Additive `DelayLine` views

The old `read(T)`, constructor, prepare/reset/write bodies and data layout remain
unchanged. New `readWithArithmetic<Arithmetic>(Arithmetic)` selects an explicit
floating-point interpolation type while retaining stored samples. New
`capacity()`, `IntegralWindow`, `ReverseSpan`, `RawIntegralWindow`,
`integralWindow(firstAge,count,window)` and `rawIntegralWindow(...)` provide
checked bounded serial views. Integral ages must be in [1,capacity-2], count is
positive and cannot exceed available support; capacity must be exactly
representable in the stored sample type. Rejected/exhausted cursor operations
preserve outputs. IntegralWindow retains original zero-fraction arithmetic;
raw spans expose stored bits and give the caller responsibility for signed-zero,
subnormal and nonfinite arithmetic. Mutation invalidates every outstanding view.

### Example and evidence scope

`examples/cpp_compensated_float_runtime.cpp` demonstrates setup, explicit backend
selection, stable certified owners and a staged paired float read. Header-only
compiled consumers need no Python or dynamic runtime installation. The package's
existing header wildcard includes these additions.

No callback deadline or listening claim is part of these mechanisms. No queued
audio does not imply instantaneous acquisition, added algorithmic delay or
monitoring roundtrip. Complete callback wall/CPU, algorithmic signal delay,
pitch-acquisition response and physical latency are distinct. Consumer quality,
latency, platform/FP environment and CPU policies remain local. Retain rejected
research choices and frozen metrics; do not infer a new artifact's quality or
CPU result from an earlier prototype's record.


## Cached Chebyshev FIR history and coordinate-policy views

```cpp
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
namespace rt=dsp_lab::runtime;
using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
using Cache=rt::CachedChebyshevHistory<
    9,rt::CachedChebyshevPrecision::float32Fma, // alternatively doubleFma
    rt::CachedChebyshevBackend::neon>;        // alternatively portableFma
Reader reader; // retain the consumer's existing prepared reader
rt::CertifiedDelayHistory<float> left,right; // the only raw sample owners
Cache cache;
const Cache::Histories histories{&left,&right};
// SETUP, with consumer-selected capacity/bound/cutoff/interpolation:
left.prepare(capacity,bound);right.prepare(capacity,bound);
reader.prepare(cutoff,rt::SincPhaseInterpolation::linear);
cache.prepare(histories,bound,reader);
// PROCESS, once after every channel has successfully written this sample:
left.write(leftSample);right.write(rightSample);
cache.pushAfterWrite(histories);
Cache::Values values{};
if(!cache.tryRead(histories,age,values)) {
    // Execute the complete original double-bank reader for all channels,
    // stage every result, and publish together only after full success.
}
const auto selected=reader.withCoordinatePolicies<
    rt::SincGeometryPolicy::exactIntegerWhenAvailable,
    rt::SincPeriodicWrapPolicy::skipWrappedNormal>();
// selected exposes the same readHistory/readPeriodic/WithPolicy/certified calls.
```

The cache's complete template order is `Degree, Precision, Backend, Channels=2,
Taps=64, Phases=1024, ProjectionNodes=1024, Epoch=uint64_t`. Precision/backend
are required closed enum values. Degree is 1..16 and projection nodes must
exceed degree. Taps must be even and at least four; reference phase dimensions
follow WindowedSincReader's existing representable-bank bounds. The scalar
backend uses explicit `std::fma`; ARM64 `neon` uses two double lanes across
channels or four float lanes across adjacent basis values and two channels.
Other platforms/channel counts use portable FMA; `compiledBackend()` reports
that fallback. Portable `std::fma` can call a library, with no x86 speed claim.

`ChebyshevSincBasisPlan<Degree,Taps,Phases,ProjectionNodes>` exports/projects the
existing double normalized linear bank through typed `prepare` overloads for
`WindowedSincReader<double,Taps,Phases>`,
`FloatStoredSincReader<double,Taps,Phases,PreparedPhases>` and
`PreparedFloatDeltaSincReader<double,Taps,Phases,PreparedPhases>`. The last
overload lets `CachedChebyshevHistory::prepare` accept the separate prepared
difference owner without a second reader or a narrowed coefficient export. Its double
projection and coefficient convention remain `c0 + sum(ck*T_k(2*fraction-1))`.
`coefficients()`, `absoluteCoefficientSum()`, `ready()` and
`coefficient(tap,fraction)` are available; the latter requires a ready plan,
tap below Taps and finite fraction in [0,1]. No signal/error fitting occurs.
An extreme projection grid that rounds a node to an endpoint refuses setup
before indexing phase+1. The standard frozen1024 projection is unchanged.

All three public readers expose
`bool exportLinearCoefficientBank(array<double,(Phases+1)*Taps>&) const noexcept`.
It copies the retained FULL double bank, even when the float prepared grid is
smaller. Unprepared/nearest mode returns false without touching output. Export
allocates nothing and changes no floating environment. Cache setup can therefore
reuse the existing prepared public reader without a second reference bank.

Cache prepare requires stable nonnull owners, equal capacities >=Taps+2, and
matching positive normal bounds. It stages a new plan, optional float coefficient
table and derived frame vector before committing. Invalid setup returns false;
allocation failure throws. Both preserve the prior cache stream. Setup has a
full exported coefficient-bank stack temporary, plus projection/cache staging;
call it outside the callback with adequate setup stack. No processing allocation,
lock or I/O occurs. Cache copy/move are deleted; histories are also nonmovable.
No raw samples are duplicated. Only derived FIR values, epochs and a plan are
cached. No borrowed span survives a push/read call.

Push traverses the existing checked reverse spans in common contiguous runs.
This moves span-boundary tests outside the tap loop while retaining tap order,
channel loads/conversions, coefficient/FMA order, borrow lifetimes and final
frame classification/publication. Different channel seam positions are supported.
There is no API, class layout, precision, coefficient, history, cadence or
floating-environment change, and no new option to select. The power-cache owner
delegates to this same traversal. Fewer source-level boundary tests do not
establish a CPU improvement; complete consumers need their own quality/callback
qualification after an explicit dependency upgrade.

`tests/test_runtime_cached_push_spans.py` compares complete scalar observation
streams against the exact frozen dev25 header under compiler-default,
contraction-off and rounding-aware recipes. Each comparison keeps one recipe on
both sides; different recipes can produce different results in both versions.
The fixture covers stereo power/portable caches, mono/three-channel double and
stereo float32 caches, physical seams, lifecycle/rejection/session behavior and
tracked processing allocations. It records output bits and `FE_ALL_EXCEPT`
masks, checks four rounding modes and native AArch64 FZ0/1, and restores the
masked test environment. This is finite same-platform evidence, without a
trap-enabled or universal raw-FPSR parity promise. The observation-bit fault
control checks comparison sensitivity; API rejection controls do not calibrate
an audio-quality tolerance. CMake provides the same three comparison recipes.

Reset invalidates all derived frames, retains the allocation/plan and records
current owner epochs. It must follow raw resets. A raw reset without cache reset
still fails stale-frame checks through `discontinuityEpoch()`. The marker is
the existing nonwrapping mutation epoch at successful prepare/reset; ordinary
writes leave it unchanged. It adds one Epoch member to CertifiedDelayHistory;
it changes that optional class's layout/sizeof, with no claim of old certified
layout preservation. It adds no field to DelayLine, WindowedSincReader,
FloatStoredSincReader or RollingYin. Existing certified write/borrow/raw sample
behavior remains; only successful prepare/reset additionally publish metadata.

Call push once after every channel write, never for a read. Missed pushes,
discontinuities, unsafe owners, stale epochs or unsupported input domains make
derived data unavailable. Push can invalidate/advance derived metadata on false;
it never modifies raw audio. `tryRead` false always preserves caller output.
The consumer must perform its complete original paired fallback immediately.
No extra failure is implied by a cache miss. Raw NaN/Inf/subnormals/out-of-bound
samples retain their bits; owner certification and fallback remain authoritative.
For even Taps, cache age is `floor(rawAge)-(Taps/2-1)` with the original fraction;
support, sample clocks and algorithmic history requirement stay unchanged.
There is no new queue or added support. Callback CPU and acoustic/algorithmic
delay are different quantities and both still require consumer qualification.

Float32 precision narrows projected FIR coefficients once, then uses float FMA
and derived frames. It retains double projection, phase and Clenshaw evaluation.
Nonzero stored coefficients below 2^-32 or excessive partial-sum bounds refuse
setup; any nonzero raw input below 2^-40 invalidates that frame and uses original
fallback. Zero remains eligible. This is an explicit approximate policy with
retained quiet-tail/FTZ checks, not an audio codec or input quantizer. Double
precision retains the original double FMA/cache policy. Arbitrary different
banks/degrees still require their own numerical/FTZ/quality qualification.

The coordinate view owns only a const reference to its lvalue reader and must
not outlive or race preparation/destruction/mutation of it. A successful prepare
updates the bank seen by existing views; create/use views after configuration.
Rvalue-owner construction is deleted. Copying a view copies only the borrow.
It owns no samples/bank/cache/reset state and allocates nothing. Reads retain
complete all-channel staging/fallback and output preservation on false.

Only the view uses selected coordinate policies. `legacyLongDouble/legacyFmod`
retain existing expressions and wrap. `exactIntegerWhenAvailable` substitutes
an unsigned comparison only when binary long double represents EVERY size_t
exactly; otherwise the original long-double expression stays at each callsite.
This deliberately preserves the established host rounding quirk. The method
does not accept a larger dimension than that selected expression. No test may
dereference a fictitious giant table to exercise a predicate boundary.
`skipWrappedNormal` skips fmod only for signed zero or positive normal binary64
coordinate below the validated positive finite period. Other coordinates retain
fmod, then the existing post-wrap checks, phase, support and sums. Selected full
fallbacks keep the same view policies. All existing class arities/declarations
and reader method bodies remain intact; the old strict reader only adds export.

Nothing changes rounding modes, FTZ/DAZ, traps or global compiler settings.
Cache approximation and view shortcuts do not promise universal exception/trap
timing or arbitrary libc side effects. Source identity alone is insufficient:
new compiler context can affect inline code. Exact standalone/default and
complete consumer checks under actual production contraction/target settings
remain separate gates. actual target execution, full consumer quality, callback deadline/headroom/tails
and listening acceptance remain separate consumer-owned gates.

Behavioral checks are `tests/cpp/runtime_cached_chebyshev_{double,float}_test.cpp`,
`runtime_cached_chebyshev_contracts.cpp` and `runtime_sinc_coordinate_view_test.cpp`,
run by `tests/test_runtime_cached_history.py`. They exercise physical seams,
transactions, owner/epoch/reset invalidation, quiet original fallback, FTZ,
allocation and generic scalar channels. `examples/cpp_cached_chebyshev_history.cpp`
is a complete setup/process/full-fallback example. The cache's basis realization
follows the general fractional-delay architecture described by V. Välimäki and
T. I. Laakso, ICASSP2000, DOI10.1109/ICASSP.2000.860248, and C. W. Farrow,
ISCAS1988, DOI10.1109/ISCAS.1988.15483. The deterministic Chebyshev projection,
numeric policies and derived-frame cache are this implementation's choices;
no performance or sound-quality result is imported from those papers.

The ordinary Chebyshev evaluator uses Clenshaw recurrence; its original
reference is C. W. Clenshaw, “A note on the summation of Chebyshev series,”
Mathematics of Computation 9(51), 118–120 (1955),
[DOI:10.1090/S0025-5718-1955-0071856-0](https://doi.org/10.1090/S0025-5718-1955-0071856-0).
Publisher-deposited bibliographic metadata was checked; the original paper's
full text was not reviewed. The optional
[paired-step view](#explicit-paired-step-cached-history-evaluation-view)
is a local algebraic recombination with a separate arithmetic contract,
not a speed or numerical-bound claim imported from the 1955 reference.

Optional new cache objects have no fixed ABI/sizeof promise. In particular the
float-coefficient placeholder can introduce padding even under double precision;
record actual structure sizes when a consumer serializes diagnostic layout data.


## Optional two-real transform composition

`dsp_lab::runtime::PairedRealFFT<Capacity,T>` is an independently derived
two-real transform composition, using one caller-prepared
`PreparedRadix2FFT<Capacity,T>` and one caller-owned complex workspace. It
does not add a dependency, plan, audio queue, dynamic allocation, lock or I/O.
The plan's roots, permutation and normalized inverse remain unchanged.

`forward(plan,left,right,available,outLeft,outRight,work,workAvailable,n,ratio)`
accepts real-valued `std::complex<T>` arrays (all imaginary components must
compare equal to zero). The full natural-order output spectra are unnormalized
DFTs. A nonzero input produces explicitly reconstructed Hermitian spectra;
an exactly zero channel produces exactly zero bins. `inverse` has the same
arguments followed by an optional positive finite coefficient `inputScale`.
It requires both inputs to be exactly Hermitian, including real DC/Nyquist,
and returns real-valued complex arrays with the existing plan's `1/n`
normalization. Scaling is applied independently to each spectrum coefficient
before packing. The generic helper has no VoxShift 2048-scale convention.

`n` is a power of two in `[2,plan.size()]`, bounded by `Capacity`. Every array
has at least `n` actual Complex objects; `available` declares the common input
and output extent and `workAvailable` the workspace extent. All `[n,extent)`
suffixes remain unchanged. Both outputs must be disjoint from one another.
Inputs may overlap either output, including crossed/in-place transforms,
because gathering completes before publication. Workspace must be disjoint
from all inputs/outputs. Pointers must refer to accessible live objects; their
lifetimes and plan/workspace serialization belong to the caller. Null,
unprepared, invalid size/extent, forbidden overlap, nonfinite/complex-forward,
non-Hermitian inverse and unsupported range calls return false before either
output is modified. Workspace content after failure is unspecified. Invalid
plan preparation retains its existing contract; resetting the plan makes
calls fail until a successful preparation.

After that size check, every visited bin `k` is in `[0,n)`, so its conjugate
mirror `(n-k)&(n-1)` is exactly `(n-k)%n`, including bin zero. The mask changes
only unsigned index arithmetic. It leaves the reconstructed-bin expressions,
input scaling, FFT boundary, validation order, zero-channel behavior and
transactional publication unchanged. The optimization introduces no new
floating-point operation or numeric policy. The
[mirror-index study](validation/opt40-mirror/README.md) records same-platform
kernel preservation and target code generation; complete-consumer numerical
and performance qualification remain separate gates.

`ratio` is an explicit finite bound at least one on the larger/smaller maximum
component magnitude, with an exact-zero exception. The forward uses each
channel's maximum absolute real sample; the inverse uses its maximum absolute
real/imaginary spectrum component. A violation returns false so the consumer
can use its declared independent-transform fallback. This bounds one source
of cancellation; it is not a signal-quality threshold or a universal error
guarantee. Finite input component bounds reserve butterfly headroom using
`max(T)/(16*n*max(1,inputScale))`. Every derived output is checked finite before
publication. Subnormals are accepted; floating-point flags, denormal flushing,
rounding modes, contraction and libstdc++/libc++ complex arithmetic remain
target/environment properties. No portable exception-flag identity is claimed.
No fast-math flag is introduced.

This identity is independently derived from DFT linearity and conjugate symmetry; no third-party paper implementation or performance result is claimed. Existing fixed/prepared complex FFT entry points remain unchanged. Tests cover active-size churn, DC/Nyquist, coherent/antiphase/unequal/zero/quiet channels, rejection transactions, in-place/crossed aliasing, reset and zero processing allocations. Exact Hermitian reconstruction and the declared tests currently use the ordinary round-to-nearest environment. Other rounding/trap/FTZ settings require separate consumer qualification. This optional API has no ABI/sizeof promise. See `examples/cpp_paired_real_fft.cpp` for a complete runnable setup/process example and `tests/test_runtime_paired_real_fft.py` for the contract runner. Whole-consumer sound/ARM/callback/headroom/listening gates remain separate.


### Cached-history read sessions

`CachedChebyshevHistory` adds an optional final template argument
`class SessionEpoch=std::uint64_t`, independent of its raw-history `Epoch`.
Both are unsigned integral counter types other than bool. A small session epoch
exists for practical exhaustion tests, not audio quantization. Existing cache
precision/backend/tap/phase/degree settings and `tryRead` arithmetic remain.

```cpp
auto session=cache.beginReadSession(histories); // const lvalue cache only
const bool started=bool(session);
// Keep all results in caller-owned PRIVATE staging storage.
bool hit=session.tryReadTentative(ageSamples,stagedValues);
// Use the original complete reader for a miss; do not publish a partial batch.
if(started && !session.validate()) {
    // Discard the entire tentative batch and recompute with the original path.
}
```

`beginReadSession(const Histories&) const & noexcept` returns a copyable,
nonowning `ReadSession`; calling it on an rvalue cache is deleted. Default or
ineligible sessions fail queries and validation without changing caller output.
The cache and every raw history must stay alive at stable addresses. Serialized
use is mandatory; no concurrent mutation/destruction is supported. Sessions own
no samples, frame pointers, locks or allocation. They cannot extend owner life.

Beginning checks the complete existing owner array, preparation, certification,
raw epochs, discontinuities, capacities and maximum-magnitude configuration.
`tryReadTentative(double ageSamples, Values& output) const noexcept` uses the
existing age1/newest-sample convention and support limits. It checks a cache
mutation token before touching live frame storage, then retains the original
age/floor/index/frame-valid/frame-epoch guards, double Clenshaw/FMA expressions,
normal-or-zero result policy and transactional false return. It introduces no
new phase, scale, interpolation, support, queue or precision choice.

A true query yields a TENTATIVE value. `validate() const noexcept` must succeed
after the entire batch and before any staged value is used or published. It
checks the token and the FULL current raw-owner/configuration/epoch state.
Raw-only writes without a cache push are detected here. The cheap explicit
bool conversion checks only session eligibility/cache token, so it is not a
substitute for final validation. Save the initial `started` value or validate
unconditionally; do not skip final validation because a later bool became false.
The caller owns all staging and its complete original fallback. If final
validation fails, discard/recompute the WHOLE batch rather than a prefix.

Successful cache preparation/reset and any mutating `pushAfterWrite` invalidate
existing sessions. Failed preparation, including allocation failure, preserves
the previous complete cache, token and still-valid sessions. A failed reset or
push that makes no cache mutation likewise preserves the token; changed raw
owners/epochs/configuration can still make final validation false. Tokens never
wrap: saturation permanently disables NEW sessions for that cache object's
remaining lifetime. Legacy `tryRead`, reset, preparation and push remain usable,
and reset/reprepare never revives a token held by an old session.

Session begin/query/validation allocate nothing, use no I/O/locks/transcendentals
other than the original floor operation and add no audio delay. Setup still owns
cache allocation. There is no cache/session ABI or sizeof promise. The tested
64-bit host cache and consuming engine grow by8 bytes; the frame layout and
stored coefficient/sample sizes do not change. Each target must record its own
layout. No global floating-point flags or thresholds change. Host tests include
four rounding modes and ARM64 FZ0/1 for declared probes; no universal trap,
exception-timing, different-compiler or target-equivalence claim follows.

`tests/test_runtime_cached_read_session.py` runs exact legacy/session query
comparisons, transactions, raw-only/missed pushes, reset/reprepare, failed
allocation, tiny-token exhaustion, quiet/subnormal/stereo/generic channels,
processing allocation and lifetime compile guards. The complete example is
`examples/cpp_cached_read_session.cpp`. Complete-consumer quality, actual target
execution and whole-callback deadline/headroom/tails remain separate gates.


### Explicit paired-step cached-history evaluation view

```cpp
// Explicit alternate arithmetic; the ordinary reader remains the default.
auto view=doubleCache.beginPairedEvaluationView(histories); // const lvalue only
bool hit=view.tryReadTentative(ageSamples,privateStaging);
// A miss uses the consumer's original complete reader.
// Publish the whole private batch only after view.validate() succeeds;
// otherwise discard it and recompute through the original complete path.
```

`PairedEvaluationView` is a copyable, nonowning view for `doubleFma` caches.
`float32Fma`, unavailable sessions and wrong owners return an empty view;
false queries preserve the complete output. The cache and every raw owner must
remain alive at stable addresses, with serialized access. The view wraps the
existing `ReadSession` token and validation. Successful push/reset/reprepare
invalidates it; raw-only mutations require the final owner/epoch validation
even when a tentative query succeeds. Token exhaustion remains permanent for
the cache lifetime. Failed setup/reset retains the existing session semantics.

The alternate reads the same cached basis frame, support and phase coordinate.
It combines pairs of adjacent Clenshaw recurrence steps, using explicit double FMA and the
selected portable/two-channel ARM64 NEON backend (other channel counts fall
back to portable arithmetic). It deliberately changes rounding; the final
normal-or-zero gate remains transactional. No projection, raw/derived storage,
cadence, setup work or output queue is added. Only the caller's small borrowed
view is new. Existing class template arguments, owner layout, ordinary `tryRead`
and `ReadSession` methods remain unchanged by this addition.

This opt-in arithmetic requires independent compiler/default-API, complete
consumer quality and actual-target callback qualification. The degree9
double-basis kernel screen alone establishes neither integrated cache quality
nor throughput. No float-basis, arbitrary rounding/FZ/trap, deadline, response
or device-performance claim follows from this API.
The finite numerical review covers the declared 64-tap, 1,024-phase/projection,
round-to-nearest and FZ0 configuration. The template surface alone does not
extend that error bound to arbitrary tap/projection sizes or floating-point
environments. Nonfinite or subnormal final values reject transactionally;
consumers must retain their complete original fallback.

The runnable [paired-view example](../examples/cpp_paired_cache_view.cpp) keeps
raw/cache owners stable, stages a whole private batch, validates before publishing
and recomputes every original paired read after a raw-only invalidation. It also
checks that an original-reader failure leaves the published batch unchanged.
Build CMake target `dsp-lab-paired-cache-view-example` with
`DSP_LAB_BUILD_EXAMPLES=ON`, or run
`python -m unittest discover -s tests -p test_runtime_cached_read_session.py -v`
for the maintained view contracts and example under contraction off/fast.
These synthetic checks establish no consumer quality, response or CPU admission.


### Separate degree-nine power-basis history

`<dsp_lab/runtime_cached_power9_history.hpp>` adds the explicit
`CachedPower9History<Evaluation,Backend,Taps=64,Phases=1024,
ProjectionNodes=1024,Epoch=std::uint64_t,SessionEpoch=std::uint64_t>` owner.
`CachedPower9Evaluation::{hornerFma,estrinFma}` select distinct arithmetic; degree
nine, double derived values, two channels and float raw storage are fixed. Setup
converts the projected FIR coefficients once. Push forms new power FIR frames
directly in the existing derived-ring architecture; reads never convert old
Chebyshev frames. Ordinary cached readers remain separately selectable.

The [power-history API contract](api/cached-power9.md) documents checked setup,
coefficient/range and round-to-nearest requirements, processing and original
fallback, tentative sessions, backend reporting, conversion bounds and remaining
numerical/FENV limits. The [complete example](../examples/cpp_cached_power9_history.cpp)
stages a whole batch and recomputes it after raw-only invalidation. These are
optional mechanisms, not consumer sound, latency or CPU admission.

The existing projection plan also adds
`bool prepare(const ChebyshevSincBasisPlan& source) noexcept`: it copies an
already-ready projected plan without reprojecting. An unready source returns
false and preserves the destination. No ordinary cache evaluation body or
previous method signature changes.


## Normal-domain prepared binary scale products

`<dsp_lab/runtime_binary_scale_product.hpp>` defines the optional
`PreparedBinaryScaleProduct<T>` for IEEE binary32 `float` or binary64 `double`
with `FLT_EVAL_METHOD==0`. It computes the normally rounded product `P*i/N`
using one exact prepared binary scale and one explicitly rounded multiplication.
It owns no audio, history, coefficient table, pointer borrow or queue.

`bool prepare(T period, std::size_t divisor) noexcept` accepts a positive normal
period `P`, a power-of-two divisor `N>=2`, and a divisor no larger than `2^digits(T)`
so all indices `[0,N)` convert exactly to `T`. If `N=2^k` and `e` is the period's
unbiased binary exponent, the conservative domain is
`min_exponent(T)-1+k <= e <= max_exponent(T)-2-k`. It ensures every nonzero
original product and scaled result is normal and finite with overflow margin.
Period and result retain caller-defined units; the divisor and index are counts.
The stored factor has units `period/divisor`. Unsupported platforms or inputs
return false. Eligibility uses integer inspection of the IEEE representation;
successful setup performs one exact normal division and bounded integer work.
There is no allocation, table preparation, lock, I/O or transcendental setup.

**A failed prepare preserves the complete prior prepared state.** An old valid
preparation remains usable for its old period/divisor, but a false result never
certifies the newly requested arguments. The consumer owns the full original
expression or other declared fallback for those new arguments. `reset()` only
invalidates preparation; it does not erase the last factor. `prepared()` and
`divisor()` expose validity/count, and `factor()` returns the last stored factor
which should only be used with a valid preparation.

`bool tryProduct(std::size_t index,T& output) const noexcept` requires
`index<divisor()` and valid preparation. It returns false without writing output
otherwise, including after reset. A valid call uses
`std::fma(factor,T(index),T(0))` to retain the product rounding boundary. Index0
returns positive zero. No allocation, lock or I/O occurs in the block. The caller
keeps the object alive and serializes mutation against queries; const reads may
share an immutable object. There is no borrowed external memory or fixed ABI/
`sizeof` promise.

Within this normal domain, correct rounding commutes with exact power-of-two
scaling: `round(round(P*i)/N)==round((P/N)*i)`. The original division is exact.
Any offset must still be added as a **separate rounded operation** after the
product. Do not replace this with `fma(factor,i,offset)`, which changes results.
No global floating-point settings are changed. A target must preserve the
explicit FMA-with-zero followed by separate addition, including under its chosen
contraction policy. Ordinary compiler transformations, libc FMA implementations,
rounding/trap environments and excess-precision choices require qualification.
The current contract tests compare bits, signed zero, errno, standard flags and
host ARM raw FPSR under four roundings and FZ0/1 for their declared compiler
recipes; this does not establish universal trap/flag timing or a CPU gain.

`examples/cpp_binary_scale_product.cpp` is a complete setup/process example.
The generic kernel and runner are `tests/cpp/runtime_binary_scale_product_test.cpp`
and `tests/test_runtime_binary_scale_product.py`. They cover normal/exponent/
index boundaries, invalid transactional setup, reset, full literal fallback,
nonfinite/subnormal inputs, contraction negative controls and tested C++
processing allocations. Consumer geometry, fallback and acceptance remain local.
Complete-consumer output and callback execution time remain separate gates;
removing a per-point divide does not establish a throughput result.


## Producer-certified periodic float tables

`CertifiedFloatPeriodicTable<Capacity, Epoch=uint64_t>` owns fixed IEEE binary32
storage. It allocates nothing and cannot be copied or moved. Owners must outlive
borrows and const data views. Producer/read access is serialized by the caller;
this API supplies no thread synchronization. No mutable raw reference escapes.

`beginWrite(n)` accepts 1 through Capacity. Invalid sizes preserve all state.
Successful begin invalidates old borrows before mutation. Each `append(float)`
stores the supplied float and aggregates its absolute IEEE bits in the same
pass. Exactly n appends publish the table. Incomplete sequences cannot borrow.
Zeros of either sign, subnormals, NaNs and infinities make the normal-domain
certificate ineligible while preserving their supplied stored bits.

`borrow() const &` returns an opaque owner/address/size/epoch-bound read token.
Its `data`, size and observed magnitude are available only while valid. There
is no rvalue borrow. Mutation and reset invalidate tokens. Epochs never wrap;
exhaustion permanently disables borrowing/certification while complete new
tables remain available through const `data()` and the original checked reader.
`reset()` invalidates tokens/publication without clearing or allocating storage.

`FloatStoredSincReader::readCertifiedFloatPeriodicsWithPolicy<Precision,Backend,
Channels>(array<const Table*,Channels>, positionSamples, output)` and its
coordinate-policy view require equal complete table sizes. They share wrapping,
phase and prepared weights across channels through the existing convolution.
The reader verifies that every supplied value is nonzero normal and the table's
observed maximum is within its precise downward-rounded old float threshold.
This is deliberately stricter than finite or normal-or-zero. Tables outside
that domain use the complete original mixed policy independently per channel.
Final zero, subnormal/cancellation and exceptional float results also restart
those complete old calls. No channel's independent arithmetic choice changes
because another channel is quiet or zero. All outputs are staged and tokens are
validated again before publication; false preserves every caller output.

No sample/rate/history/phase/interpolation/FFT normalization policy is introduced.
The caller retains the production floating-point recipe. The API changes no FP
mode and adds no queue or algorithmic lookahead. Raw const compatibility views
retain ordinary C++ lifetime/serialized-mutation obligations; they are never
accepted as an eligibility certificate.

Floating-point status qualification uses the production compiler recipe and
declared contraction modes. Native ARM Clang O2 production/off/fast probes pass
for portable/NEON backends, tap counts 30/46/62/64/66/78, four rounding modes and
FZ0/1. A separate `-frounding-math` experiment with non-power-of-two tap counts
sets additional status flags during the reader's threshold conversion; it is
retained as a failed qualification scope. Do not claim status-flag equivalence
for that compiler mode, other untested recipes or enabled traps. The production
VoxShift reader is 64 taps and retains its existing compiler flags.

```cpp
// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <memory>
int main(){
    using namespace dsp_lab::runtime;
    using Table=CertifiedFloatPeriodicTable<128>;
    Table left,right;
    if(!left.beginWrite(128)||!right.beginWrite(128))return 1;
    for(int i=0;i<128;++i){if(!left.append(.25f)||!right.append(-.5f))return 2;}
    auto reader=std::make_unique<FloatStoredSincReader<double,64,1024,128>>();
    if(!reader->prepare(.45,SincPhaseInterpolation::linear))return 3;
    std::array<double,2> output{};
    const std::array<const Table*,2> tables{&left,&right};
    if(!reader->readCertifiedFloatPeriodicsWithPolicy<SincMixedPrecision::float32Fma,
            SincMixedBackend::neon4,2>(tables,127.25,output))return 4;
    auto borrow=left.borrow();left.reset();
    return borrow.valid()?5:0;
}
```


## Optional adaptive limiter mechanisms

See [adaptive runtime contracts](ADAPTIVE_RUNTIME.md) for Float FIR, exact-plan
history handover, finite-difference models, lived extrema and nonowning output
views. These additions do not alter existing runtime defaults.

## Prepared normal-domain Float32 coefficient differences

`<dsp_lab/runtime_resampling_float.hpp>` provides a separate optional owner:

```cpp
enum class SincFloatDeltaPolicy { roundToNearestLifetime };
template<class Output=double, std::size_t Taps=64,
         std::size_t FallbackPhases=1024,
         std::size_t FloatPhases=FallbackPhases>
class PreparedFloatDeltaSincReader;
bool prepareFloatNormalOrZeroDelta(float first,float second,float& output) noexcept;
```

`PreparedFloatDeltaSincReader` has the same output/tap/grid bounds and typed
strict, mixed, certified-history and certified-periodic read signatures as
`FloatStoredSincReader`. It owns that unchanged ordinary reader plus an inline
adjacent-row difference bank and readiness flag. There is no sample owner,
self pointer, lazy setup, lock, allocation or output queue. Memberwise copying
or moving copies both banks; a view borrows its current owner and must not
outlive it. Serialize preparation, copying/moving and all reads. Existing views
observe successful re-preparation of their owner. A view cannot be obtained
from an rvalue owner. Large preparation temporaries, readers and copies belong
outside processing, with the consumer's setup stack/memory budget.

Preparation requires the explicit policy argument:

```cpp
reader.prepare(cutoff, SincPhaseInterpolation::linear,
               SincFloatDeltaPolicy::roundToNearestLifetime);
```

Cutoff and interpolation retain the ordinary bounds and design/normalization.
Invalid policy, cutoff or interpolation returns false and preserves the entire
old owner. Successful preparation retains the original full double fallback
bank and same narrowed nested float rows. It checks `fegetround()` once during
setup. In `FE_TONEAREST`, eligible adjacent Float32 rows produce their original
rounded `second-first` once at setup. Non-RNE setup, ineligible mixed settings,
subnormal/nonfinite operands, overflow or nonzero tiny differences decline the
prepared route and retain the ordinary checked Float32 route. Partially written
inactive slopes are never read. Reduced-grid nearest selection keeps the full
original double-bank fallback.

`preparedFloatDeltasReady()` reports bank eligibility;
`preparedDeltasRequireRoundToNearest` is true, and `preparedDeltaBytes` reports
`FloatPhases*Taps*sizeof(float)` payload bytes. At 64 taps/256 float phases this
is 65,536 extra payload bytes; the separate owner also stores its readiness flag
and ABI padding. `coefficientBytes`, `taps`, `phases`, `preparedPhases`, support
constants, `compiledBackend` and `exportLinearCoefficientBank` retain ordinary
meaning. No ordinary reader's type arity, data members, coefficient bank or
literal original `weight`/`convolve` implementation is replaced.

When slopes are ready, **the caller must maintain `FE_TONEAREST` during all
processing**, with ordinary IEEE binary32/binary64, non-fast-math arithmetic.
A mode change invalidates this precondition: stop processing and re-prepare
under the intended mode, or use the ordinary owner. There is no per-read
floating-point mode query and no FPCR/control-mode mutation. This policy does
not promise FP flags, traps or errno observation timing: row subtraction and
its possible `FE_INEXACT` move from reads into setup, and the eligibility proof
also performs setup arithmetic. Do not select it when exact exception timing
is part of the consumer contract. Arbitrary-mode processing of an RNE-prepared
bank is outside this API's supported domain.

The setup helper requires RNE and leaves output unchanged on refusal. Bit
classification rejects subnormal/nonfinite operands before arithmetic. A
double difference rejects nonzero differences below the Float32 normal minimum
or above its maximum before Float32 subtraction. Close cancellation at the
tiny boundary is exact in binary64 by Sterbenz; distant exponents cannot
produce a tiny difference. The rounded result must be normal or signed zero.
These guards keep accepted subtraction independent of ARM flush-to-zero for
subnormal inputs/results. Signed-zero subtraction follows the RNE rule.

Reads select the original or prepared convolution once per complete call.
Prepared scalar interpolation remains `std::fma(mix,delta,first)`; AArch64
four-lane interpolation remains `vfmaq_n_f32(first,delta,mix)`. Tap order,
convolution FMA order, chunk seams, scalar tails, NEON reduction, coordinate
precision and complete-call fallback stay unchanged. Mix zero or the final row
returns the first row without reading a delta or following row. Existing output
transactions, complete original checked Float32 fallback and then double
fallback remain intact. No fallback recovers discarded Float32 source bits.
`withCoordinatePolicies<Geometry,Wrap>()` composes the existing explicit
geometry/wrap choices with this policy, without changing them implicitly.

The ordinary reader remains the default. The optional loop is intentionally
separate from its literal original numerical boundary; behavioral tests guard
against future drift. Run the focused contracts through the existing
`tests/test_runtime_optional_precision.py` runner, and see the complete
`examples/cpp_prepared_float_deltas.cpp`. No new mandatory package dependency is
required. Instruction removal alone is not a performance result: the larger
bank and code can hurt caches. Complete consumer unfitted output, FP contract,
ABI/state and 44.1-kHz/128-frame callback wall/CPU/headroom/untrimmed-tail/deadline
qualification remain consumer responsibilities. This mechanism adds no queued
audio; it does not by itself change history support, acquisition or transformed
signal response. No admission or default change is implied.

### Optional compact RNE spline factors

`UniformNaturalCubicSplineCompactRneFactors<16, Float>` and `prepareWithCompactRneFactors` reuse a bitwise-verified stationary recurrence through an explicit owner. See the [full bounds, FP lifetime and exception-timing contract](api/spline-compact.md) and [runnable example](../examples/cpp_spline_compact.cpp). Ordinary spline methods/layout/defaults remain literal; no consumer speed or admission follows.

### Experimental normal-input bounded exponential

`runtime_bounded_exp.hpp` supplies explicit transactional `experimental::tryNormalDomainExp<9/11>` attempts with the [native-binary64 domain, checked FP environment, original fallback and retained API contract](api/bounded-exp.md). It adds no default replacement or speed/quality admission.

## Optional bounded normal-domain hypotenuse

`<dsp_lab/runtime_bounded_hypot.hpp>` explicitly exposes
`experimental::boundedNormalHypot(double,double,experimental::HypotRnePolicy)`
returning `{double value; bool fastUsed;}`. The eligible normal-domain path uses
rounded multiply, FMA and square root; other values call literal `std::hypot`.
It is a bounded approximation, not exact library-output reuse. The explicit tag
promises stable IEEE RNE with masked traps; the API does not set/check FP modes.
See the [domain, error proof, fallback and runnable example](api/bounded-hypot.md).
It adds no allocation, state or audio queue and changes no existing default.

# Runtime DSP API (C++17)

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
sets of include paths and compares raw stdout bytes. `compare_git_revision`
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

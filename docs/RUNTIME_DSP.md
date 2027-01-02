# Runtime DSP API (C++17)

## Raw24 data-word bit set with actual status

`<dsp_lab/runtime_word_bits.hpp>` provides a pure ordinary-data-word operation:

```cpp
struct Dsp56300Word24 { std::uint32_t word, status; };
std::optional<Dsp56300Word24> setDsp56300Word24Bit(
    Dsp56300Word24 actual, unsigned bit) noexcept;
```

Both fields are unsigned raw 24-bit snapshots; `bit` is an index in `0..23`.
The returned word sets that bit, and C (status bit 0) receives the **previous
data bit**, regardless of incoming C. Every other status bit is preserved
exactly. Setting an already-set bit therefore returns C=1. No arithmetic
classification or sticky-status inference occurs. Inputs above `0xFFFFFF`
or a bit index outside the range return `nullopt`, without mutation.

The function accepts all raw status patterns because this is a data-word
transformation. It does not admit processor modes, execute an instruction,
model an SR-register destination, perform a memory transaction, or apply
accumulator transfer rules. Callers own those separate contracts, including
instruction timing, peripheral effects and loop/exception handling. In
particular, do not apply this API directly to an SR destination whose authored
bit update can interact with C.

The API is stateless, allocation-free and `noexcept`. Inputs and results are
values owned by the caller. There is no reset, buffering, latency or external
runtime. `examples/cpp_runtime_word_bits.cpp` prints `1 fe` and `1 1`, showing
contrasting previous data bits. Run its contracts and example with:

```sh
python -m unittest discover -s tests -p test_runtime_word_bits.py -v
```

Native checks cover all 24 positions, all 256 incoming CCR patterns, upper
status fields, repeated sets, seeded random words, invalid widths and allocation
freedom. The optional checker uses caller-provided local original-interpreter
sources and a matching FORCE_INTERPRETER/DEBUGGER1 build with retained
`provenance.json`. It authenticates source/library hashes and requires genuine
MMU mapping, all 24 synthetic X0 BSET encodings and exact full-register/raw-stack
state and retirement across 360,448 cases. It downloads nothing and executes
no TI2 firmware. This is original-model qualification, separate from vendor
simulation, physical hardware and complete consumer qualification.

```sh
python tools/check_dsp56300_word_bits.py \
  --source /local/dsp56300/source --build /local/build/dsp \
  --output /local/fresh-word-bits.json
# Add --ubsan for AddressSanitizer and UndefinedBehaviorSanitizer on the probe.
```

The externally supplied reference libraries retain their own build flags;
`--ubsan` instruments the probe, not a rebuild of those libraries. Generated
probe scratch is removed on completion or handled failure; the fresh
caller-selected scalar/provenance receipt remains.

DSP Lab's header-only audio runtime provides reusable mechanisms for FFTs,
filters, smoothing, delays, compression, clipping, lookahead limiting, and
checked integer-rate frame coordinates.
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

## Masked circular addresses and staged RAM writes

`<dsp_lab/runtime_addressing.hpp>` provides the stateless C++17 function:

```cpp
std::optional<std::uint32_t> advanceCircularAddress24(
    std::uint32_t address, std::int32_t signedDisplacement,
    CircularAddress24 policy, AddressDirection direction) noexcept;
// CircularAddress24 { std::uint32_t length, regionMask; }
// AddressDirection::add or AddressDirection::subtract
```

Addresses and displacements use caller-defined **word** units. `address` is an
unsigned24 absolute address; displacement is signed24 (`-8388608..8388607`).
The explicit normal circular policy requires length`2..16777216`, a nonzero
contiguous-low-bit region mask at most`0xffffff`, and length at most mask+1.
`policy.valid()` checks these constraints. Invalid input, including an invalid
direction enumeration, returns `nullopt`. No state is modified.

The operation uses unsigned32 register addition/subtraction. The current
address defines the aligned region base through its mask; the inclusive upper
bound is base+length−1. If the displacement has no masked bits, correction is
disabled. Otherwise a signed32 lower-bound comparison adds one length when
needed, then a **separate** signed32 upper-bound comparison subtracts one length
when needed. The result finally retains24 address bits. Signed32 comparisons
are defined portably without implementation-defined unsigned-to-signed casts.

This policy intentionally permits an address in neighboring memory. For
example, address`0x1004`, displacement`13`, length`6` and mask`7` produce
`0x100b`. Applying mathematical modulo would produce a different address.
Callers supply the actual backing memory or reject an unavailable aperture;
the helper neither invents memory nor clamps a result into an allocated ring.
Its policy does not model bit-reversed, linear or multiple-wrap address modes.
Select the appropriate operation from actual caller-owned machine state rather
than guessing a mode from a ring length. Preserve each returned absolute address
between updates, including after an excursion into a neighboring region.

`<dsp_lab/runtime_memory.hpp>` provides
`FixedWriteJournal<Word, Address, Capacity>` for integral word/address types and
a positive compile-time capacity. It owns only a fixed array of staged entries:

- `bool stage(Address, Word) noexcept` appends a write, retaining duplicate
  addresses and their original order. Capacity failure returns false without
  changing the existing entries or count.
- `template<std::size_t SourceCapacity> bool append(const
  FixedWriteJournal<Word, Address, SourceCapacity>& source) noexcept` appends
  every entry in `source` in its original order, including duplicate addresses
  and zero values. Source and destination must have the same integral word and
  address types; their positive compile-time capacities may differ. If the
  entire source sequence does not fit the remaining destination capacity, it
  returns false without changing any destination entry or its count. An empty
  source succeeds even when the destination is full. The source remains
  unchanged unless it is the destination itself: self-append snapshots the
  original count and duplicates that sequence exactly once, subject to the same
  atomic capacity check. Appending into a fresh empty destination copies the
  complete staged history to a different capacity; it does not clear an
  existing destination or coalesce writes. Existing destination entries retain
  their order, and `latest()` forwards from the combined sequence.
- `std::optional<Word> latest(Address) const noexcept` returns the newest staged
  value for read-after-write forwarding. A staged zero is a present value;
  an absent address returns `nullopt`, requiring a real backing-memory read.
- `const Entry* at(std::size_t) const noexcept`, `size()` and static `capacity()`
  expose the bounded sequence. An index outside the staged sequence returns
  null. `Entry` contains `address` and `value`.
- `clear()` logically discards the staged sequence. It neither publishes nor
  clears backing memory. Value copies own independent journals.

`IndexedWriteJournal<Word, Address, Capacity>` (`indexedOrdered` policy)
retains exactly the same complete ordered sequence, duplicate admission and
capacity failures as the default journal. It adds a fixed newest-entry index
with `2 * Capacity + 1` `size_t` slots. `stage()` appends every event and updates
its address's newest offset; `latest()` probes the index instead of scanning the
whole event log. Both are bounded by the bucket count, normally constant time;
adversarial collisions remain linear. Signed/unsigned integral keys are exact,
including zero. Copies own their lookup state. `clear()` also resets the fixed
index in linear capacity time. There are no heap allocations or hidden backing
writes. Size and copy/clear costs increase by the fixed index storage, so choose
this policy explicitly for repeated read forwarding over long ordered logs.
The ordinary three-argument journal still uses the original reverse search.

`LatestWriteJournal<Word, Address, Capacity>` is the explicit plain-RAM variant
(`FixedWriteJournal` with `WriteJournalPolicy::latestPerAddress`). It provides
the same methods but retains one entry per address key. `stage()` replaces an
existing value in-place, including at full capacity; only a new distinct key
can exhaust capacity. `latest()` sees every replacement immediately. `at()`
iterates unique entries in first-insertion order, not the order of last writes.
Both staging and lookup are bounded linear searches. Copies and `clear()` have
the same independent-storage/rollback behavior as the ordered journal. It adds
no processing allocation, lock, I/O, reset, lookahead or sample latency.

This variant is suitable only when publication means writing final plain-RAM
values and intermediate stores are not externally observed. The caller must
canonicalize all physical aliases to the same address key. Do not use it for
memory-mapped I/O, event/audit logs, ordered callback adoption, or publication
that triggers per-store effects. Keep the default ordered policy for those
cases. The legacy three-template-argument journal preserves every store and
its existing capacity/error behavior unchanged.

The caller owns RAM bounds, architectural permissions, word validity, alias
mapping, read order and transaction completion. Validate the complete write set
and finish all fallible processing before publishing entries in order. There is
no automatic commit, allocation, I/O, lock, exception, implicit reset, lookahead
or added sample latency in either mechanism. Caller serialization is required
for shared RAM; these mechanisms provide no thread synchronization.
`append()` takes time linear in the source entry count, uses constant auxiliary
storage, and never reads or publishes backing RAM. Source and destination must
not be modified concurrently. It performs no address, word, permission, alias
or architectural-state validation beyond preserving their integral values;
the caller owns those policies and the decision to accept a larger capacity.

The runnable [addressing example](../examples/cpp_runtime_addressing.cpp) prints
`address 00100b staged -27`. Build target
`dsp-lab-runtime-addressing-example` with `DSP_LAB_BUILD_EXAMPLES=ON` or compile
the file against the packaged headers. It also copies a staged history into a
larger journal, self-appends it once, and verifies the source is unchanged while
retaining the same printed output. `test_runtime_journal_append.py` exercises
cross-capacity append/copy, duplicates, zero and extreme values, exact fits,
atomic failures, empty/full journals, self-append, independent value copies and
zero allocations in optimized and ASan/UBSan builds. `test_runtime_addressing.py` runs native
optimized and UBSan checks for signed/neighbor/width boundaries, complete small
ring unit-step walks, write forwarding, publication/discard, copies, capacity
failure and zero processing allocations. Original machine/caller qualification
belongs to each consuming plugin.

## Common contracts

All runtime names are in `dsp_lab::runtime`. Floating-point template sample types
are `float` or `double`; the integer APIs use explicit signed32/signed64 operands
and sums. Ordinary values are linear amplitudes or gain ratios unless stated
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

The separate experimental [same-support period residual API](api/period-residual.md)
in `<dsp_lab/runtime_period_residual.hpp>` compares two positive periods using
caller-provided reads and identical reference ages. It returns raw squared
errors and scores sharing one reference-energy denominator, with an explicit
pair/read bound and unavailable results on failure. It supplies no interpolator,
physical interpolation-error bound, fundamental-selection policy or output queue.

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

## Checked integer-rate frame coordinates

Header: `<dsp_lab/runtime_clock.hpp>` (also in `<dsp_lab/runtime.hpp>`).

```cpp
struct FrameLocation { std::int64_t frame = 0; double fraction = 0.; };
class IntegerRateFrameMapper {
public:
    bool configure(std::uint32_t sourceRate, std::uint32_t targetRate) noexcept;
    bool valid() const noexcept;
    std::uint32_t sourceRate() const noexcept;
    std::uint32_t targetRate() const noexcept;
    bool ceil(std::uint64_t sourceFrame, std::uint64_t& result) const noexcept;
    bool locate(std::uint64_t sourceFrame, std::uint64_t sourceFrameOffset,
                FrameLocation& result) const noexcept;
};
```

Rates are positive integer frames per second, each `1..UINT32_MAX` inclusive.
The default mapper is invalid. `configure` stores the requested rates and reduces
their ratio by their greatest common divisor. A zero rate returns `false` and
invalidates a previous mapping; `valid` then returns `false`. Rate getters retain
the requested values, including zeros after failed configuration. Reconfiguration
requires caller serialization; immutable configured instances can be shared.
There is no running frame counter or reset operation.

`ceil` returns the exact mathematical integer
`ceil(sourceFrame * targetRate / sourceRate)`. Inputs cover all `uint64_t` frame
counts; a result above `UINT64_MAX` returns `false`. This permits an event to
reach the first target frame at or after its source-frame time without a rounded
floating-point ratio or accumulated block error.

`locate` evaluates `(sourceFrame - sourceFrameOffset) * targetRate / sourceRate`.
**Both inputs are nonnegative source-frame counts**, each `0..UINT64_MAX`.
Their difference is taken as an unsigned magnitude before scaling; no unsigned
subtraction wraps and neither input is prematurely cast to signed64. The
returned `frame` is the exact floor, including negative preroll. A floor outside
`INT64_MIN..INT64_MAX` returns `false`. A coordinate with floor `INT64_MAX` and
a positive fraction is valid; consumers must separately check bounds when adding
interpolation neighbors or offsets to either endpoint.

`fraction` is the nonnegative rational remainder divided by the reduced source
rate, converted independently to `double`, and is always in `[0,1)`. All operands
of this division are exact integers of at most 32 bits. The API neither forms a
large floating-point timestamp nor subtracts a large rounded integer from it.
For example, rates `44100 -> 48000` reduce to `160/147`: `ceil(147)` is `160`,
and `locate(0,120)` is frame `-131` plus fraction `57/147`.

Both query methods return `false` on invalid rates or an out-of-range result and
leave their output argument unchanged. Integer arithmetic decomposes the frame
into quotient/remainder before multiplication, checks multiplication/addition
bounds, and uses no wider integer extension, signed overflow, `long double`,
floating-point floor/ceiling, heap allocation, locks, I/O or exceptions. Queries
have bounded work independent of the frame count and add no sample latency.
The caller owns counters and counter overflow, event ordering, offset policy,
buffer/history bounds, filter design, interpolation, and resampling. Noninteger
rates require a separately chosen consumer path rather than implicit rounding.

This mathematical rational timebase is not a promise of bit-identical output to
an existing floating-point timebase. Consumers must validate complete event,
audio, state and declared-latency behavior under their actual compiler/arithmetic
recipe before replacing a timebase. No consumer CPU or hardware gain is implied.

The [runnable example](../examples/cpp_runtime_clock.cpp) and
[build commands](../examples/README.md#checked-integer-rate-frame-mapping-c17)
demonstrate event ceilings and negative preroll. Run
`python -m unittest discover -s tests -p test_runtime_clock.py -v` for optimized
and UBSan checks. Tests compile this checkout's new headers explicitly and use
independent Python arbitrary-precision integer/rational oracles, full-product
small-rate oracles, unsigned/signed endpoints, zero/maximum rates, output
preservation on failure, and allocation checks.

## Integer dot product API

Header: `<dsp_lab/runtime_integer.hpp>` (also in `<dsp_lab/runtime.hpp>`).

```cpp
enum class IntegerDotBackend { portable, native };
template<IntegerDotBackend Backend = IntegerDotBackend::native>
std::array<std::int64_t, 2> dot5I32x2(
    const std::array<std::int32_t, 5>& coefficients,
    const std::array<std::array<std::int32_t, 2>, 5>& values) noexcept;
```

The return value at `lane` is `sum(coefficients[term] * values[term][lane])`
for `term=0..4`, accumulated in term order with signed64 precision. The two lanes
use the **same** five coefficients and remain independent; values are term-major
`values[term][lane]`. Products are signed32 by signed32 widened to signed64.
There is no per-product rounding, fixed-point interpretation, shift, saturation,
horizontal reduction, coefficient sign convention, or history commit. Consumers
retain coefficient design, feedback signs, transfer rounding and filter topology.

**Precondition:** every ordered partial sum for each lane fits `std::int64_t`.
This is unchecked. A sufficient, stronger condition is
`sum(abs(coefficients[term] * values[term][lane])) <= INT64_MAX`, interpreted in
mathematical integers. Signed24 coefficients and inputs (`-8388608..8388607`)
always satisfy that condition: each absolute product is at most `2^46`, and
five products sum to less than `2^49`. Full signed32 endpoints are also valid
when the caller establishes the partial-sum bound. An overflow violates the API
contract; callers must not rely on native-instruction wrapping.

`portable` uses ordinary widening scalar multiplication and addition. `native`
selects AArch64 NEON `vmull_n_s32` and four `vmlal_n_s32` operations when both
`__aarch64__` and `__ARM_NEON` are defined, otherwise it uses the portable path.
Selection is compile-time and needs no external backend library or runtime
dispatch. Both have the same valid-input result; NEON does not saturate or shift.
Inputs remain caller-owned and unchanged; the stateless function has no reset,
heap allocation, locks, exceptions, I/O or added sample latency. Concurrent calls
may share immutable coefficient/input arrays. It imposes no sample rate or block
size. Instruction selection alone establishes no consumer performance advantage.

The [runnable example](../examples/cpp_runtime_integer.cpp) prints
`4194304 -4194312`; [example build instructions](../examples/README.md#exact-two-lane-integer-dot-product-c17)
use either installed headers or `DSPLab::runtime`. Native behavioral checks
compare both backends to an independent signed-magnitude integer oracle across
full signed32 multiplication endpoints, exact `INT64_MIN`/`INT64_MAX` sums,
cancellation and deterministic signed24 random cases. Run them, including UBSan,
with `python -m unittest discover -s tests -p test_runtime_integer.py -v`.

## Paired integer rounding and clamp API

Header: `<dsp_lab/runtime_integer.hpp>` (also in `<dsp_lab/runtime.hpp>`).

```cpp
enum class IntegerTransferBackend { portable, native };
template<unsigned RightShift, unsigned OutputBits,
         IntegerTransferBackend Backend = IntegerTransferBackend::native>
std::array<std::int32_t, 2> roundShiftEvenClampI64x2(
    const std::array<std::int64_t, 2>& input) noexcept;
```

Each independent lane returns `clamp(roundEven(input / 2^RightShift),
-2^(OutputBits-1), 2^(OutputBits-1)-1)`, with the expression interpreted in
mathematical integers. `roundEven` rounds to nearest, choosing the even integer
at an exact half: `6/4 -> 2`, `10/4 -> 2`, `-6/4 -> -2`, `-10/4 -> -2`.
`RightShift` and `OutputBits` are both compile-time integers in **1..32**;
other values fail a `static_assert`. Output width includes the sign bit, so
one bit yields `[-1, 0]`, and 32 bits yields the complete signed32 range.
Callers choose fixed-point units and rounding cadence; this function assigns
no format to its input and never rounds individual products of a dot product.

**Unchecked precondition, for both backends:** each input is in
`[INT64_MIN, INT64_MAX - 2^(RightShift-1)]`. The positive headroom guarantees
that the native rounding prebias cannot overflow signed64. `INT64_MIN` itself
is valid. Inputs above the upper bound violate the API contract even if a
particular portable execution would produce a saturated result. There is no
runtime validation, exception or implicit wider accumulator.

`portable` derives a floor quotient and nonnegative remainder through unsigned
arithmetic, then applies the tie/parity test and requested clamp. It uses no
negative signed right shift, overflowing signed addition, negation of
`INT64_MIN`, or out-of-range unsigned-to-signed conversion. `native` selects
AArch64 NEON when both `__aarch64__` and `__ARM_NEON` are defined; otherwise it
uses the portable path. NEON applies a parity-dependent prebias, then uses
**saturating signed64-to-signed32 narrowing** (`vqshrn_n_s64`) before the
requested-width clamp. Non-saturating narrowing would wrap some large valid
inputs and is not interchangeable. Native saturation may set the architecture's
cumulative **FPSR.QC** flag; the function neither clears nor restores that flag.
Portable execution does not access it. Output values are identical for valid
inputs regardless of backend.

The function is stateless, leaves caller-owned inputs unchanged and introduces
no allocation, locks, exceptions, I/O or sample latency. It needs no preparation
or reset and imposes no rate, callback size, sample history or shared mutable DSP
state. Immutable inputs may be shared by concurrent calls. It does not establish
filter topology or consumer audio/performance equivalence.

The [runnable example](../examples/cpp_runtime_integer_transfer.cpp) prints
`2 -2` then `32767 -32768`; [build instructions](../examples/README.md#paired-integer-rounding-and-clamp-c17)
work with installed headers or CMake. Tests compare native, portable and default
backends against an independent signed-division/remainder oracle at all 1,024
shift/width combinations, including negative ties, both lanes, `INT64_MIN`,
maximum valid inputs and values outside signed32 after shifting. Optimized
UBSan, scalar-fallback and invalid-template checks run with
`python -m unittest discover -s tests -p test_runtime_integer_transfer.py -v`.
The test compiler explicitly includes the source checkout's headers.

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
enum class DelayReset { physical, logical };
template<class T = double, class Storage = T,
         DelayReset Reset = DelayReset::physical> class DelayLine {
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

The second template argument is an explicit retained-sample storage policy.
`DelayLine<double,float>` stores each sample as Float32 while retaining double
coordinates, clamping, interpolation, return values and write-side floor.
Both stored samples are promoted **before** subtraction/interpolation. This
differs from `DelayLine<float>`, which also uses float coordinates and can lose
fractional delay resolution in a large ring. The default `Storage=T` retains
the previous arithmetic and precision. These header-only types must be rebuilt
when upgrading the pin; no binary ABI compatibility between header revisions
is promised for template instantiations.

Narrowing occurs once, on write, after the magnitude floor. The caller must
keep finite inputs within the storage type's representable range; overflow,
underflow, nonfinite and rounding behavior otherwise follow the native scalar
conversion. Float32 storage uses half the sample bytes of double, but casts
and cache behavior can offset any processing benefit. There is no allocation,
resizing or additional latency in read/write/reset. This is a lossy opt-in;
whole-consumer audio, long feedback tails, automation and CPU require separate
qualification. No universal inaudibility or performance claim is implied.

The third template argument selects reset cost, without changing the sample
precision or interpolation. The default `DelayReset::physical` retains the
full zero fill. `DelayReset::logical` resets only the cursor and an initialized
span, in constant time with no allocation or sample writes. Fractional reads
mask each stale interpolation tap with positive zero until sequential writes
replace it; both taps use the same arithmetic as a physically cleared ring.
After the first full wrap, reads use the normal unmasked path. Prepare still
allocates and clears storage. Reprepare, reset before prepare, repeated resets,
and reset after wrap have the same read-before-write latency as the default.

For example, an effect that deliberately discards its tail when bypassed can
use `DelayLine<double,double,DelayReset::logical>` and call `reset()` once on
the transition to bypass. It can then skip its wet processing until enabled.
The effect owns that audible bypass/re-enable policy; this block does not
decide whether a tail should remain live. Copy/move and capacity ownership
follow the owning vector. Logical reset retains inaccessible old sample bytes
and is not a secure erasure mechanism. It trades a validity check during refill
for bounded reset work; a full-consumer benchmark must establish any CPU gain.

`exchangeDelay` returns `buffer[position]` then writes `input` there. The caller
owns the ring, cursor advance, capacity and reset; position must be in bounds.
A ring of N samples advanced once per sample implements an N-sample delay.
VoxShift uses this for its existing dry alignment, retaining its 2048-sample
latency. This is intentionally different from a fractional delay's read offset.

## Fixed first-order signed24/Q22 recurrence

Header: `<dsp_lab/runtime_fixed_filters.hpp>` (also in `runtime.hpp`).

```cpp
struct FixedFirstOrder24Q22Coefficients {
    std::int32_t b0 = 0, b1 = 0, feedback = 0;
};
struct FixedFirstOrder24Q22State {
    std::int32_t previousInput = 0, previousOutput = 0;
    void reset() noexcept;
};
std::int32_t fixedFirstOrder24Q22(
    std::int32_t input, const FixedFirstOrder24Q22Coefficients& coefficients,
    FixedFirstOrder24Q22State& state) noexcept;
```

Input and history are integer sample words; all three coefficients have 22
fractional bits. Every argument word, including incoming history and
coefficients, must be in `[-8388608, 8388607]`. These preconditions are unchecked.
The function computes this ordered signed64 sum, without per-product rounding:

```text
sum = int64(b0)*input + int64(b1)*previousInput + int64(feedback)*previousOutput
```

Feedback is added. The adapter owns any sign change when converting a
conventional denominator coefficient. Each product has magnitude at most
`2^46`; the three-term sum has magnitude at most `3*2^46 < 2^48`, so every
ordered partial sum fits signed64 and meets the existing transfer helper's
positive-headroom precondition. The result is `sum / 2^22`, rounded to nearest
with ties to even, then saturated to signed24. Equivalently, take the floor
quotient and nonnegative remainder and increment for a remainder above half,
or exactly half with an odd quotient. Negative ties obey the same rule.
It reuses `roundShiftEvenClampI64x2<22,24,portable>` with a discarded zero lane;
no native saturation flag is modified, including AArch64 `FPSR.QC`.

After computing the result, the function saves the **unmodified** input and the
**saturated** output to history, then returns that output. Zero initialization
and `reset()` clear both history words. Coefficients may change on every sample;
changing them never resets state. The function copies no coefficient arrays and
retains no references. State is a small trivially copyable value; the caller
owns it and may copy it to fork a stream. Give each independent channel its own
state and serialize accesses to each state. Coefficients must remain unchanged
during the call; sharing immutable coefficients across channels is supported.

Processing and reset allocate nothing and throw nothing. They contain no
floating-point arithmetic, smoothing, lookahead, or additional sample delay.
The output is available for the current input; the recurrence's own frequency
response is not host latency. No sample rate or block size is inferred. A caller
can partition the same sample sequence into arbitrary blocks without changing
results if it preserves coefficient/reset timing. Rate-dependent coefficient
formulas, stability, signal units, double-to-word conversion, input clamping,
control boundaries, bypass policy and stage placement belong to the consumer.
This API supplies no sound-specific constants or firmware data.

The [runnable synthetic example](../examples/cpp_runtime_fixed_filters.cpp)
uses a half-input/half-feedback averaging recurrence and prints `4, 2, 1, 0`
on separate lines. Build it through CMake with `DSP_LAB_BUILD_EXAMPLES=ON` or
follow [the example command](../examples/README.md#fixed-first-order-integer-filter-c17).
`tests/test_runtime_fixed_filters.py` checks the production-optimized C++ output
against Python's independent exact `Fraction` ties-even oracle, including full
signed24 bounds, negative/positive ties, saturation and coefficient changes.
The C++ contract also checks independent integer-division arithmetic, reset,
copied state, channel independence and block partitions; UBSan checks the same
cohort. These synthetic contracts do not establish any consumer's whole-chain
sound parity, host/device qualification or performance.

### Explicit floor transfer

```cpp
std::int32_t fixedFirstOrder24Q22Floor(
    std::int32_t input, const FixedFirstOrder24Q22Coefficients& coefficients,
    FixedFirstOrder24Q22State& state) noexcept;
```

This named variant reuses the same ordered three-product sum, signed24/Q22
bounds, added feedback signs, caller-owned state, reset, coefficient-update
and no-added-latency contracts above. Its sole arithmetic difference is
`y = sat24(floor(sum / 2^22))`: negative fractions go toward minus infinity,
including half-way values. Only the final output is clamped, and the stored
history is the unmodified input and saturated output. Stability, units, rate,
coefficient design and bypass/reset timing remain caller-owned. Neither variant
contains floating-point arithmetic or changes the other variant's default.

The shared portable `floorShiftClampI64x2<RightShift, OutputBits>(input)` in
`runtime_integer.hpp` floors two independent signed64 lanes and clamps them to
signed `OutputBits`. Shift and output widths are compile-time integers in
`[1,32]`; all signed64 inputs, including `INT64_MIN`, are valid. It allocates
nothing, throws nothing, retains no state, changes no native saturation flag,
and adds no latency. Its unsigned shift/complement mechanism is also reused by
the portable nearest-even transfer; no negative signed shift is used.

The runnable example checks `fixedFirstOrder24Q22Floor(-1, {1<<21,0,1<<21},
state)` with initially zero state returns `-1`, while the existing entry point
returns zero. `tests/test_runtime_fixed_floor.py` uses an independent exact
`Fraction` floor oracle for extrema, fractional boundaries in every product
lane, cancellation, saturation, unequal interleaved channels, coefficient changes
and resets under O2/O3/UBSan and portable-fallback builds. No firmware words or
sound-specific filter designs are included in shared tests.

## Fixed second-order signed24/Q22 recurrence

The same `<dsp_lab/runtime_fixed_filters.hpp>` header supplies:

```cpp
struct FixedSecondOrder24Q22Coefficients {
    std::int32_t b0 = 0, b1 = 0, b2 = 0, f1 = 0, f2 = 0;
};
struct FixedSecondOrder24Q22State {
    std::int32_t input1 = 0, input2 = 0, output1 = 0, output2 = 0;
    void reset() noexcept;
};
std::int32_t fixedSecondOrder24Q22(
    std::int32_t input, const FixedSecondOrder24Q22Coefficients& coefficients,
    FixedSecondOrder24Q22State& state) noexcept;
```

Input and all histories are integer sample words; all five coefficients have
22 fractional bits. Every incoming word must be signed24
(`[-8388608,8388607]`); bounds are unchecked. Histories `1` and `2` mean
one and two samples ago. Feedback signs are included and **added**, so callers
converting conventional denominator coefficients own both sign changes.

```text
sum = int64(b0)*input + int64(b1)*input1 + int64(b2)*input2
    + int64(f1)*output1 + int64(f2)*output2
output = sat24(nearest_even(sum / 2^22))
input2 = input1; input1 = input
output2 = output1; output1 = output
```

The ordered five-product sum has no per-product rounding or saturation.
Each product magnitude is at most `2^46`, every partial sum is at most
`5*2^46 < 2^49`, and even a doubled sum is below `2^50`. Thus signed64
suffices, and an equivalent signed56 doubled-product accumulator cannot wrap.
The maintained `roundShiftEvenClampI64x2<22,24,portable>` performs the single
nearest-even rounding (including negative ties) and signed24 saturation,
without modifying native saturation flags. Saturated output becomes history;
unmodified input becomes input history. Cascade callers pass that saturated
output to the next section themselves.

State is caller-owned and trivially copyable. Value initialization and explicit
`reset()` clear all four histories. Coefficient updates preserve history and
retain no references. Use separate state per channel and section, serialize
state access, and keep coefficients immutable during each call. Processing and
reset allocate nothing, throw nothing and use no floating arithmetic. There is
no smoothing, lookahead or added sample latency; the current output is available
immediately. Signal units/conversion, coefficient design and stability, rate,
control/reset clocks, bypass, external feedback, mix and topology belong to the
caller. Arbitrary caller block boundaries do not affect sample results.

The [runnable example](../examples/cpp_runtime_fixed_filters.cpp) also checks a
synthetic second-order input-delay configuration `{0,1<<22,0,0,0}`: inputs
`8,0` produce `0,8`, then explicit reset clears all histories. Build it using
the preceding example command. `tests/test_runtime_fixed_second_order.py`
compares all five returned/state words against an independent Python `Fraction`
oracle under O2, O3, UBSan and scalar-fallback builds: all 1024 operand-extrema
combinations, ties in each product lane, saturation boundaries, cancellation,
20000 seeded random rows and 8192 interleaved coefficient/reset/channel updates.
These are common-section arithmetic contracts, not whole-processor fidelity,
native/device performance or stability guarantees.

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

## Bounded handoff between two threads

`rt::SpscQueue<T, Capacity>` in `<dsp_lab/rt_spsc_queue.hpp>` transfers fixed-size
payloads between one producer and one consumer. The queue starts empty and
contains `Capacity` usable slots. Capacity is a nonzero power of two, and `T`
must support list initialization from `{}` and be trivially copyable. Construct
and destroy the queue off the real-time thread while neither actor can access it.

| Actor | Operation | Contract |
| --- | --- | --- |
| Producer | `T* tryReserve() noexcept` | Obtain the next empty slot or null when full. Fill the payload in place. |
| Producer | `T* tryReserve(std::size_t& count) noexcept` | Obtain the contiguous empty span at the write cursor. Writes its size to `count`, or zero and returns null when full. |
| Producer | `void publish() noexcept` | Publish the reserved slot after filling it. Stop accessing the slot before publishing. |
| Producer | `void publish(std::size_t count) noexcept` | Publish the initialized prefix of a reserved span. |
| Consumer | `const T* tryPeek() noexcept` | Obtain the oldest published slot or null when empty. Read the payload in place. |
| Consumer | `const T* tryPeek(std::size_t& count) noexcept` | Obtain the contiguous published span at the read cursor. Writes its size to `count`, or zero and returns null when empty. |
| Consumer | `void consume() noexcept` | Release the peeked slot. Stop accessing the slot before consuming. |
| Consumer | `void consume(std::size_t count) noexcept` | Release the read prefix of a peeked span. |

Only one span can be reserved or peeked by each actor at a time. A span ends
at physical wrap even if further items are available after wrap. Publish and
consume each require a preceding successful reserve and peek, respectively.
The committed count must be positive and cannot exceed the returned span
size. The no-argument operations commit one item. Prefix operations end the
current access. Call reserve or peek again to inspect the next span. Dropping
a reservation without publishing leaves the queue unchanged. The producer
must initialize all fields it exposes each time, as slot contents may survive
reuse.
Keep any pointed-to assets valid for the entire access separately.

Acquire/release on always-lock-free cursors transfers slot access in FIFO
order. The operations do no allocation, copies, system calls, waiting or
retrying. Callers own wakeups, full/empty handling, scheduling, reset, and the
meaning of timestamps and latency. Audio requests and results can travel in
separate queues with opposite producer and consumer roles.

```cpp
#include <dsp_lab/rt_spsc_queue.hpp>

struct Request { unsigned firstFrame; unsigned frames; };

int main() {
    dsp_lab::rt::SpscQueue<Request, 4> requests;
    // Producer side.
    auto* request = requests.tryReserve();
    if (!request) return 1;
    *request = {128, 64};
    requests.publish();

    // Consumer side.
    const auto* pending = requests.tryPeek();
    if (!pending || pending->firstFrame != 128 || pending->frames != 64) return 2;
    requests.consume();
    return requests.tryPeek() != nullptr;
}
```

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
| `plan.count()`, `plan.cpu(index)` | The plan contains exactly `requested` distinct CPUs, or is empty. An out-of-range lookup returns `-1`. |
| `ScopedThreadCpuAffinity::pin(cpu) noexcept` | Pin the caller to an eligible logical CPU. The GNU Linux ARM64 overload `pin(cpu, thread)` can pin a known-live worker. Success requires a singleton effective mask on readback. |
| `ScopedThreadCpuAffinity::restore() noexcept` | Restore the captured mask and verify readback. A false result indicates incomplete restoration, for example after a cpuset change. Destruction attempts restoration when a lease still owns a pin. Portable fallback has no mask to restore. |

The topology reader prefers the highest scheduler-capacity group available in
the supplied mask. Where capacity does not distinguish CPUs, a known common
MIDR model is sufficient. Cortex-A76 is preferred over Cortex-A55 on mixed
systems with that known pair. An A55-only mask can select A55 CPUs. Ambiguous
topologies, an insufficient preferred group, invalid requests and other
platforms produce an empty plan. Logical CPU IDs follow the kernel's current
enumeration and are limited to `CPU_SETSIZE` in the GNU affinity ABI.

For multiple workers, capture their original masks and intersect them before
choosing a plan. Keep one lease per assigned worker while placement is active.
The lease records that worker's original mask before its first pin and allows
reassignment within that mask. A lease has a single owner and follows one
target until restored. Coordinate calls so each target remains live through
capture, assignment, and restoration, with no competing affinity changes.
If an assignment fails, explicitly restore every lease used in that attempt
before using the general scheduler and handle a reported restoration failure.

Discovery can allocate via stdio and block while reading sysfs. Capture, pin
and restore use affinity system calls and do no sysfs reads. Run all these
operations outside audio callbacks, with work quiescent during placement
changes. On unsupported platforms pin returns false and discovery is empty.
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
enum class RollingYinBackend { scalar, neon4 };
enum class RollingYinLagUpdate { eager, deferred8 };
template<RollingYinBackend Backend = RollingYinBackend::scalar,
         RollingYinLagUpdate LagUpdate = RollingYinLagUpdate::eager>
class NeumaierRollingYin;
```

Only these closed values are supported; unknown cast values fail at template
instantiation. `requestedBackend`, `lagUpdatePolicy` and
`maximumPendingSamples` are static constants. `compiledBackend()` returns the
request on AArch64 and `scalar` on other targets. A request does not prove emitted
instructions or a CPU improvement. The backend uses four independent lag lanes,
not a horizontal combination of lag evidence. The implementation requires the
same Clang/GCC local contraction controls as `RollingYin`; compile without
fast-math or reassociation. Scalar squares materialize their binary64 rounding;
NEON squares retain the reviewed explicit FMUL boundary.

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
lag. Neumaier updates retain the magnitude-selected high/low expression order.
Nonzero counters clear empty sums to positive zero. Numerically invalid or
negative evidence is rejected rather than clamped. Pitch search, interpolation,
readiness and estimate clocks follow the existing tracker contract.

Eager has no pending-count storage. Deferred8 retains eight extra binary64
history slots and a pending count. Startup stays eager through the first ready
estimate. Later pushes carry at most seven chronological lag updates and flush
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

`ChebyshevSincBasisPlan<Degree,Taps,Phases,ProjectionNodes>` exports/project the
existing double normalized linear bank from either public reader. Its double
projection and coefficient convention remain `c0 + sum(ck*T_k(2*fraction-1))`.
`coefficients()`, `absoluteCoefficientSum()`, `ready()` and
`coefficient(tap,fraction)` are available; the latter requires a ready plan,
tap below Taps and finite fraction in [0,1]. No signal/error fitting occurs.
An extreme projection grid that rounds a node to an endpoint refuses setup
before indexing phase+1. The standard frozen1024 projection is unchanged.

Both public readers expose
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

## Explicit feedforward scaling and second-order transfer policy

`runtime_fixed_filters.hpp` also provides:

```cpp
enum class FixedFilterRounding { nearestEven, floor };
template<unsigned FeedforwardLeftShift,
         FixedFilterRounding Rounding = FixedFilterRounding::nearestEven>
std::int32_t fixedSecondOrder24Q22ShiftedFeedforward(
    std::int32_t input, const FixedSecondOrder24Q22Coefficients& coefficients,
    FixedSecondOrder24Q22State& state) noexcept;
```

All sample, coefficient and history words must be signed24; bounds are unchecked.
`FeedforwardLeftShift` is a compile-time integer in `[0,12]`. The complete
feedforward sum is scaled before the two unscaled added-feedback products:

```text
feedforward = b0*input + b1*input1 + b2*input2
sum = feedforward * 2^FeedforwardLeftShift + f1*output1 + f2*output2
output = sat24(rounding_policy(sum / 2^22))
```

`nearestEven` includes negative ties; `floor` rounds negative fractions toward
minus infinity. There is no per-product rounding, clamping, coefficient scaling,
normalization or implicit block cadence. The ordered signed64 sum is bounded by
`3*2^58+2*2^46 < 2^60`, including shift12 and signed24 operand extremes. The
existing portable transfer helpers perform the final rounding/saturation.
The function stores unmodified input and saturated output in the same
caller-owned four-word state as `fixedSecondOrder24Q22`. It retains no pointer,
allocates nothing, throws nothing, changes no native saturation flag and adds no
sample latency. Coefficient history, vector-edge policy, update clocks, reset,
lane ownership, units, stability and sound-specific topology remain caller-owned.
Shift0/nearestEven is arithmetically identical to the existing entry point;
that original entry point and its defaults are unchanged.

The existing runnable fixed-filter example checks the explicit shift5/floor case
with zero history and `input=-1,b0=65536`: output is `-1`; nearestEven gives0.
`tests/test_runtime_fixed_shifted.py` uses an independent Python `Fraction` oracle
for both policies and shifts0/1/5/12, all1024 operand-extrema combinations per
policy/shift, ties in every tap, cancellation, saturation and interleaved reset/
coefficient changes. It runs O2/O3, UBSan and portable-fallback builds. Shared
tests include no firmware, extracted coefficient data or consumer model names.

### Exact signed24 interpolation accumulator

`runtime_fixed_interpolation.hpp` provides
`std::int64_t interpolateSigned24Accumulator(std::int32_t first, std::int32_t second, std::int32_t fractionQ23) noexcept`.
All three arguments must be signed24 words, from -8388608 through8388607.
The fraction uses Q23 units:4194304 is one half; negative values extrapolate.
The exact result is `first*2^24 + 2*fractionQ23*(second-first)`, retaining24
fractional bits and every multiply/add bit. Its magnitude is below2^49.
There is no rounding, saturation, endpoint clamp, memory lookup or address policy.
Compose a runtime integer transfer explicitly when a word result is required.
This stateless value API owns no memory, allocates nothing, has no errors for
valid arguments and introduces zero sample latency; it has no reset or cadence.
[Runnable example](../examples/cpp_runtime_fixed_interpolation.cpp) shows a
halfway interpolation followed by an explicit floor/saturating word transfer.
The focused test covers endpoint/sign extremes,100000 independent arithmetic
comparisons, extrapolation, preserved fractional bits and distinct transfer
rounding choices.

## Non-restoring fractional division with retained raw state

Header: `<dsp_lab/runtime_division.hpp>`, also included by `runtime.hpp`.

```cpp
struct NonRestoringDivision56State {
    std::uint64_t accumulator; // raw unsigned56 bit pattern
    bool carry, overflow, stickyOverflow;
};
std::optional<NonRestoringDivision56State> nonRestoringDivide56x24(
    NonRestoringDivision56State state, std::int32_t divisor, unsigned steps = 1) noexcept;
```

This integer digit recurrence preserves an explicitly supplied fractional
divider register, including the low 24 quotient bits and upper 32 remainder
bits. It does not normalize operands, extract a mathematical quotient, correct
the final remainder, or saturate. The divisor must be signed 24, the accumulator
raw 56, and `steps` must be 0–56. Invalid input returns `nullopt`; the caller's
state remains unchanged. A zero divisor and mathematical quotient overflow
retain the defined register arithmetic. They do not trap or return an invented
quotient.

Each step shifts the raw 56 accumulator left with incoming carry at bit 0. If
the old accumulator sign differs from the divisor sign, it adds the signed
divisor at bit 24; otherwise it subtracts it. The result wraps to 56 bits. Carry
is true when the resulting bit 55 is zero. Overflow records a sign change due
solely to that step's left shift, before divisor correction; stickyOverflow
retains any earlier overflow. Other status bits are outside this API. Zero
steps preserves all supplied bits/flags. Arithmetic uses unsigned modular
operations throughout, including negative divisors.

The caller owns the returned value, reset state, iteration grouping and all
scaling and quotient/remainder extraction. Splitting an iteration sequence
across calls preserves every retained bit and flag. There is no global state,
allocation, locking, I/O, exception, buffering or signal latency; execution
cost is linear in the explicit bounded step count. No chip emulator or device
resource is needed.

The runnable [division example](../examples/cpp_runtime_division.cpp) performs
12 steps and prints `raw56 fffffc0c000000 carry 0`. Build the CMake target
`dsp-lab-runtime-division-example`, or compile it against the installed headers.
The native contract tests cover an independent two-limb model, full signed 24
divisor edges, both carries, zero divisors, all step counts, invalid operands,
retained/chunked state and last-versus-sticky overflow. Run
`python -m unittest discover -s tests -p test_runtime_division.py -v` for O2,
UBSan and example checks. Consumer instruction and full-graph fidelity remain
separate qualification.
## Reverse-carry addresses

`<dsp_lab/runtime_addressing.hpp>` also provides:

```cpp
std::optional<std::uint32_t> advanceBitReversedAddress24(
    std::uint32_t address, std::int32_t signedDisplacement,
    AddressDirection direction) noexcept;
```

Address units are caller-defined words. The address must fit unsigned24 and
its displacement must fit signed24. Addition/subtraction uses the stored24
bits of the displacement; carry/borrow propagates from bit23 toward bit0.
Overflow beyond those24 bits is discarded. This is a reverse-carry address
update, not an FFT permutation or a circular allocation policy. It imposes no
alignment or length, performs no memory access, allocation or state mutation,
and adds no buffering latency. Invalid inputs or directions return `nullopt`.
For example, adding stored displacement`0x800000` (signed`-8388608`) at addresses0 and`0x800000` produces
`0x800000` and`0x400000`, respectively. Callers own backing-memory validation.


## DSP56300 stored address-register composition

`runtime_addressing.hpp` adds `decodeDsp56300Modulo24(uint32_t modifier)` and
`advanceDsp56300Address24(uint32_t address, int32_t displacement, uint32_t modifier,
AddressDirection direction)`, returning optional decoded fields and optional
unsigned24 word address respectively. Modifier/address widths are unsigned24;
displacement is signed24. Invalid widths or direction return `nullopt`. Both
functions are stateless, allocation-free, have no memory/flag/I/O effects and
add no latency. The displacement is supplied explicitly for every visit.

The decoder selects by the low16 modifier bits: FFFF is linear, zero is
reverse-carry, 1..7FFF is single-correction circular, and 8000..FFFE uses
a low14-bit multiple-wrap mask. A zero multiple mask executes reverse-carry.
Single-correction keeps the complete modifier plus1 as its correction, and
forms its mask by OR-ing the modifier shifted0..15 places. This finite
propagation preserves upper-byte register patterns; it is deliberately
separate from buffer-size or next-power-of-two policies. The public decoded
`mode`, `regionMask` and `correction` describe the effective execution path.

Linear results retain24bits. Reverse-carry reuses the existing maintained
primitive. Multiple-wrap preserves unselected address bits and replaces the
mask-selected field with the corresponding bits of its unsigned32 add/subtract.
Single-correction shares the existing sequential signed32 lower/upper tests
with `advanceCircularAddress24`; large offsets can reach neighboring memory.
The full-register API describes emulator-compatible arithmetic, including
noncontiguous masks which the external emulator diagnoses. It does not certify
those configurations as valid physical hardware buffer setups. Never silently
replace these operations with mathematical modulo, clipping or a zero address.

The existing runnable addressing example also checks modifier8007: address1004
plus13 produces1001, whereas modifier5 gives the single-correction neighbor100B.
Native tests cover all modes, upper-byte patterns, serial carry/borrow, invalid
inputs and zero allocations. The optional external comparison is enabled with
`DSP_LAB_DSP56300_SOURCE` and `DSP_LAB_DSP56300_BUILD`; run
`python -m unittest discover -s tests -p test_dsp56300_addressing_reference.py -v`.
It compares against the provided emulator's actual modifier decoder and AGU,
with an optimized candidate and a separately sanitized candidate/driver, with
no firmware or captured initialization. The external oracle translation unit
is compiled without sanitization because its preexisting inline sign-extension
uses a signed left shift diagnosed by UBSan. The supplied emulator libraries
are likewise external builds; this is not a claim that the original emulator
is sanitizer-clean.
Its genuine shared-memory MMU setup must be available. The ordinary suite
skips this external dependency.



## Bounded integer event clocks

`<dsp_lab/runtime_event_clock.hpp>` provides
`FixedEventClock<Token, Capacity>`, where `Token` is integral and `Capacity>0`.
Time is an unsigned64 count in one caller-declared unit, such as instructions,
cycles or frames. The API never converts between units or samples a wall clock.
Its default state is uninitialized: `valid()` is false and `now()` is empty.
`reset(actualNow)` explicitly initializes time and clears pending events.

`scheduleAt(at, token)` and `scheduleAfter(delay, token)` return false for an
uninitialized clock, past time, unsigned overflow or capacity exhaustion;
failure preserves state. Duplicate tokens are allowed. `cancel(token)` removes
all matching events and returns their count. `next()` returns the earliest
`Event{at,token}`, preserving insertion order for ties. No event is inferred
from value-initialized storage. `size()` and static `capacity()` expose bounds.

`advanceTo(target, budget, visitor)` and `advanceBy(elapsed, budget, visitor)`
visit every due event through the target, inclusively. Time cannot go backward
or overflow. The required budget counts deliveries and bounds same-time
recursive scheduling. `visitor(const Event&, stagedClock)` returns bool; the
event has already been removed and `stagedClock.now()==event.at`. The visitor
may schedule or cancel on that staged clock, including new same-time events.
It must not retain its address, reset/advance it recursively, mutate the original
clock through an alias, throw, perform concurrent access or publish irreversible
side effects. A nested reset/advance of the staged clock returns false.

The clock adopts the staged queue/time only after every due event succeeds.
Visitor rejection, exhausted budget, invalid target or overflow preserves the
original clock completely. Side effects on other owners must be staged and
accepted by the caller alongside the successful clock; this class cannot roll
back external effects. A failed advance does not report partial success or
silently drop a remaining event. Copies own independent arrays and counters;
copy/reset should occur outside a visitor.

All operations use fixed arrays, allocate zero memory, acquire no locks, perform
no I/O, and add no implicit latency. Scheduling, cancellation and next-event
selection take O(Capacity); advancing E events takes O(E*Capacity), bounded by
the explicit budget. The caller owns event semantics, execution-cost annotations,
clock-domain selection, reset/ownership and final publication. This mechanism
alone does not establish device timing or a faithful instruction/peripheral model.

Runnable example: `examples/cpp_runtime_event_clock.cpp` (also an installed CMake
consumer target). The optimized/sanitized native checks compare30,000 operations
against an independent stable event-list model and cover ties, same-time event
insertion, cancellation, copied state, visitor failure, budget rollback, cold
state, capacity, full unsigned64 bounds and allocation behavior.

## Pure ordinary unscaled accumulator56 NEG and ABS

`<dsp_lab/runtime_accumulator_unary.hpp>` (also included by `runtime.hpp`) adds:

```cpp
std::optional<Dsp56300Accumulator56> negateDsp56300Accumulator56(
    Dsp56300Accumulator56 input) noexcept;
std::optional<Dsp56300Accumulator56> absoluteDsp56300Accumulator56(
    Dsp56300Accumulator56 input) noexcept;
```

The caller supplies actual unsigned56 accumulator bits and the complete unsigned24
current status. Admission is the existing checked ordinary arithmetic domain,
plus an explicit scaling-none requirement: both S1/S0 bits must be zero.
Sixteen-bit arithmetic, double multiply, arithmetic saturation and invalid
raw/status widths reject as in SUB/TST. Both scaled modes also reject. Every
unrelated admitted SR bit is preserved, including LF when the caller owns a DO
loop. These pure functions do not infer, validate or modify loop address/count,
stack slots, execution state or caller timing. Quiet-execution restrictions do
not belong to this arithmetic contract. No SUB/TST mode contract is extended.

NEG forms zero minus the complete signed56 value, wrapping modulo `2^56`.
ABS negates negative input and preserves nonnegative input. Both preserve incoming
C and S, classify N/Z/E/U from the complete result, clear old V, and preserve
sticky L unless new signed overflow sets V/L. The minimum signed56 value remains
its original raw bits and sets V/L for either operation. An E classification
alone adds no bus-limiter L or growth S. Every admitted status bit outside the
written N/Z/E/U/V fields is preserved, apart from overflow setting sticky L.

Results own their raw56 bits and complete status; inputs remain unchanged.
Invalid raw/status widths or unsupported modes return `nullopt`. Both functions
are header-only, stateless, `noexcept`, allocation-free and perform no I/O,
locking, buffering, reset, warming or added latency. They model pure arithmetic,
with no opcode/site mapping, parallel move/store, selected bus participant,
memory/address update, instruction retirement or hardware context. Callers must
qualify those compositions separately. No scaled NEG/ABS behavior is inferred.

Run `examples/cpp_runtime_accumulator_unary.cpp`; raw negative two with incoming
C prints `2 311 2 311` in hexadecimal. The native contract compares 17,301,504
synthetic results per build against independent unsigned two's-complement and
bit-field arithmetic. It covers all CCR histories, every one of the 2,048 admitted
preserved high/IPL combinations, LF preservation, raw56 boundaries, minimum overflow, random fractions,
unchanged-input rejection, zero allocations, and optimized plus ASan/UBSan builds:

```sh
python -m unittest discover -s tests -p test_runtime_accumulator_unary.py -v
```

These public tests and examples contain synthetic inputs only. Consumer-owned
finite reference evidence and caller admission remain separate; no private
firmware, raw reference logs or universal processor qualification is packaged.

## Explicit accumulator56 arithmetic and status

`runtime_accumulator_flags.hpp` (also included by `runtime.hpp`) provides pure,
checked arithmetic with actual DSP56300 status-word inputs:

```cpp
struct Dsp56300Accumulator56 {
    std::uint64_t accumulator; // raw unsigned56 bits, not a host signed value
    std::uint32_t status;      // actual unsigned24 incoming SR
};
std::optional<Dsp56300Accumulator56> addDsp56300Accumulator56(
    Dsp56300Accumulator56 input, std::uint64_t operand);
std::optional<Dsp56300Accumulator56> subtractDsp56300Accumulator56(
    Dsp56300Accumulator56 input, std::uint64_t operand);
std::optional<Dsp56300Accumulator56> testDsp56300Accumulator56(
    Dsp56300Accumulator56 input);
std::optional<Dsp56300Accumulator56> shiftLeftDsp56300Accumulator56(
    Dsp56300Accumulator56 input, unsigned count);
std::optional<Dsp56300Accumulator56> shiftRightDsp56300Accumulator56(
    Dsp56300Accumulator56 input, unsigned count);
std::optional<Dsp56300Accumulator56> multiplyDsp56300Fractional24(
    Dsp56300Accumulator56 input, std::int32_t first, std::int32_t second,
    bool accumulate, bool negate = false);
```

Each result owns raw56 accumulator bits and the updated unsigned24 status. The
caller supplies the actual status at the declared arithmetic boundary; a
zero-initialized object is not evidence of an executing processor's status.
These are arithmetic primitives, with no opcode decoding, firmware execution,
program counter, event scheduler or inferred caller/loop context.

ADD and SUB wrap modulo 2^56, set C to carry/borrow, set V on signed56 overflow,
and set sticky L whenever V is set. TST preserves the accumulator, clears V,
preserves C/L/S and classifies N/Z/E/U. Left shifts accept counts0..55, set C to
the last shifted-out bit, and set V/L if any shifted-out sign transition occurs.
Right shifts floor signed56, set C to the last outgoing bit and clear V. A zero
shift clears C/V. These arithmetic operations preserve S and all untouched
status bits. E classifies the actual sign-extension portion; U compares its two
leading fractional bits under the explicitly supplied scaling mode. N uses
bit55; Z tests the complete raw56 result.

Fractional multiply forms `2*first*second`, optionally negates it and optionally
adds the incoming signed56 accumulator. **Its complete mathematical sum must
fit signed56.** An overflowing MAC returns `nullopt`; this bounded API does not
choose an unqualified wide-MAC V policy. Admitted products/sums preserve C/L/S,
clear V and classify N/Z/E/U. Callers must establish their own dataflow bounds
before using this primitive to model a wider arithmetic sequence.

All raw accumulators/operands must fit unsigned56 and input status unsigned24;
multiplier inputs must fit signed24. Sixteen-bit arithmetic, double-precision
multiply, arithmetic saturation and reserved S1/S0=11 scaling reject. Ordinary
scaling and documented S1/S0=01/10 E/U classification are supported. Invalid
widths, modes, counts and wide MAC sums return `nullopt` without mutation. There
is no allocation, global state, exception, I/O or sample latency; every function
is `noexcept` and header-only. Numerical multiplication and ordered sums fit
host signed64 under these bounds.

Build and run [the explicit-status example](../examples/cpp_runtime_accumulator_flags.cpp)
using [the example recipe](../examples/README.md#explicit-accumulator-arithmetic-and-status-c17).
Its raw56 negative-one plus one prints `0 15` in hexadecimal: zero result with
C/Z/U set.

Run the independent limb/range arithmetic and malformed-input contracts with:

```sh
python -m unittest discover -s tests -p test_runtime_accumulator_flags.py -v
```

That includes O2, UBSan, runnable-example checks, full56 ADD/SUB edge cases,
sticky-state and scaling classification, negative-floor shifts, random bounded
MAC and explicit overflowing-MAC rejection. The optional architecture-only
reference source and runner require an explicitly supplied upstream DSP56300
source/build and genuine MMU support; they use no device firmware or private
resources:

```sh
python tools/check_dsp56300_accumulator_flags.py --source /path/to/dsp56300/source \
  --build /path/to/build --output /path/to/fresh-receipt.json
```

Repeat with `--ubsan`; `CXX`/`CXXFLAGS` supply host compiler/SDK settings. The
runner uses DSP Lab workspaces and records source/library hashes, diagnostics,
cleanup and admitted/rejected domain counts. Its declared bounded cohort has
453,960 admitted arithmetic/status cases and4,792 explicitly rejected wide
MAC cases per build, with1,170,064 exact checks. A development counterexample
found that a wide MAC numeric wrap matched the upstream processor while a
mathematical-overflow V hypothesis did not. That failure motivated the explicit
bounded API; it does not validate either wide-MAC flag interpretation or physical
hardware behavior. No firmware-consumer or full instruction sequence is
qualified by this standalone helper cohort.

The optional processor probe initializes and verifies SC through its actual
5-bit register ABI before and after each admitted instruction. A failed register
write/readback rejects the reference rather than implying a successful reset.

### Pure accumulator classification

```cpp
enum class Dsp56300Scaling { none, down, up };
struct Dsp56300AccumulatorClassification56 {
    bool negative, zero, unnormalized, extension;
};
std::optional<Dsp56300AccumulatorClassification56> classifyDsp56300Accumulator56(
    std::uint64_t accumulator, Dsp56300Scaling scaling);
```

This pure, allocation-free `noexcept` classifier takes raw unsigned56 bits and
an explicit actual scaling mode. It returns the four named N/Z/U/E conditions;
it accepts no status word and returns no invented full SR. Negative uses bit55,
zero tests all56 bits, unnormalized compares leading fractional bits under the
scaling mode, and extension tests its sign-extension integer portion. No caller
C/V/L/S bits, rounding, arithmetic mode, scratch, flag history or elapsed time
are inferred. Invalid raw width or an unrecognized enum value returns `nullopt`
without mutation. The classifier has no retained state, I/O or sample latency.

A consumer can use an independently proven live condition while keeping an
unavailable full SR explicitly unknown. That consumer remains responsible for
its liveness proof, actual mode admission and all externally observable return
state. The example also checks an accumulator with a nontrivial extension.
Native independent range tests cover each scaling mode; the optional processor
cohort adds262,144 exact pure-classifier comparisons against actual TST N/Z/U/E
bits, bringing its exact total to1,170,064 per build. The bounded MAC domain and
retained wide-MAC counterexample remain unchanged.

### Pure variable left shift and conditions

```cpp
struct Dsp56300ShiftConditions56 {
    std::uint64_t accumulator;
    bool negative, overflow;
};
std::optional<Dsp56300ShiftConditions56> shiftLeftDsp56300AccumulatorVariable56(
    std::uint64_t accumulator, std::uint32_t countWord) noexcept;
```

This ordinary56 operation takes raw unsigned56 accumulator bits and the actual
raw unsigned24 variable-count control word. Only `countWord & 63` selects the
left count, including 56 through 63. The upper18 bits are ignored; a high sign
bit does not reverse direction. Counts at least56 produce zero. N is the final
bit55; V records whether bit55 changed at any intermediate one-bit left shift.
For counts56..63, V is true exactly when the input is nonzero. Count0 preserves
the accumulator and clears V. The signed less condition after the shift is
`negative != overflow`.

The helper accepts no incoming CCR and returns no complete status word. It does
not infer carry, sticky limit, scaling, modes, rounding, scratch or flag history.
N/V are independent of scaling, but the consumer must admit the actual ordinary56
arithmetic mode and prove that these are the only live conditions it consumes.
Invalid raw56 or raw24 widths return `nullopt` without mutation. The operation
is header-only, allocation-free, stateless and `noexcept`, with no I/O or sample
latency. All host shifts use unsigned64 with bounded counts. The existing
full-status shift functions retain their separate count0..55 contract.

The runnable accumulator example now also checks raw1 with control `0xfffff8`
(count56): result0, Nfalse, Vtrue, without constructing an incoming SR. Independent
native O2/UBSan tests use repeated one-bit shifts for262,144 random inputs and
all64 counts across edge accumulator/control words. The optional architecture
runner above adds262,144 raw24-control fixtures and524,288 actual variable and
immediate instructions per build, with2,097,152 exact result/N/V/LT checks.
32,768 fixtures exercise counts56..63. Entry writes and readbacks, the actual
5-bit SC ABI and the single-instruction PC boundary are checked. The existing
arithmetic/status cohort and its RNG stream remain unchanged.

Reference scope is the explicitly supplied DSP56300 interpreter build, with
source/library hashes in its receipt, genuine MMU mapping and no private firmware.
The qualified reference uses left-aligned internal accumulators (`g_aluShift=8`).
A source-only suspicion about count56 overflow was rejected by actual execution;
interpreting that implementation as right-aligned was incorrect. An exploratory
inline JIT harness failed its instruction boundary (PC ran beyond its stop) and
is invalid evidence. No interpreter/JIT divergence or JIT/hardware qualification
is claimed. Consumer sequence qualification remains a separate gate.


### Variable left shift with actual status

```cpp
std::optional<Dsp56300Accumulator56> shiftLeftDsp56300AccumulatorVariableWithStatus56(
    Dsp56300Accumulator56 input, std::uint32_t countWord) noexcept;
```

Supply actual raw unsigned56 accumulator bits, actual unsigned24 incoming SR
and the unmodified unsigned24 variable-count operand. Its low six bits select
count0..63; upper bits do not reverse direction. Counts0..55 return exactly the
existing bounded full-status left-shift result. For encodings56..63 the result
is zero, C is original bit0 from the full-width shift, and nonzero input sets
V and sticky L. C does not advance through additional zero bits for these
encodings. A zero input clears C/V and preserves incoming L/S. All counts
preserve S and untouched status bits, classify N/Z/U/E with the actual supported
scaling mode, and preserve sticky L unless overflow sets it. Count0 clears C/V.

The same actual-mode/width admission as the bounded arithmetic API applies:
ordinary56 and documented scaling modes are supported; sixteen-bit arithmetic,
double multiply, arithmetic saturation, reserved scaling, oversized raw56/SR24
or count24 inputs return `nullopt` without mutation. There is no retained state,
reset, allocation, exception, I/O or sample latency. The operation is header-only
and uses explicit unsigned arithmetic. It performs no instruction execution,
parallel bus transfer, status reconstruction, scheduling or resource access.
The earlier pure N/V helper and bounded full-status left/right APIs retain
their contracts; in particular those bounded APIs still reject count56.

The runnable accumulator example checks `{1,0x80}` with raw count `0xfffff8`:
result0 and full SR `0xd7` (C/V/Z/U/L/S). Native optimized and UBSan tests add
97,280 full-status cases, including all64 counts, edge raw upper bits, sticky
backgrounds and scaling modes, independent one-bit arithmetic with full-width
carry, malformed inputs and exact preservation of the old bounded results.
Use the accumulator test/example commands above. Consumer instruction/caller
qualification, device state and sonic parity remain separate responsibilities.

### Pure variable arithmetic right shift

```cpp
std::optional<std::uint64_t> shiftRightDsp56300AccumulatorVariable56(
    std::uint64_t accumulator, std::uint32_t countWord) noexcept;
```

The arguments are raw unsigned56 accumulator bits and a raw unsigned24 control
word. The count is `countWord & 63`, from 0 through 63. Upper control bits are
ignored, including the sign bit; they never select a left shift. The returned
unsigned56 bits represent signed arithmetic right shift, flooring negative odd
values. Count0 preserves the input. Counts55 through63 produce zero for
nonnegative inputs and `0xffffffffffffff` for negative inputs.

This accumulator-only operation accepts no incoming status word and returns no
CCR, carry, sticky, scaling or rounding state. Its consumer owns actual CPU-mode
admission and must prove that no omitted condition is live. The existing
full-status shift API retains its actual-status and count0..55 contract.
Malformed raw56 or raw24 widths return `nullopt`; no input is mutated. The
header-only C++17 function is stateless, allocation-free and `noexcept`, with no
I/O, ownership transfer, history, reset requirement or sample latency. Every
host shift is unsigned64 with a bounded count; no implementation-defined
negative signed shift is used.

The runnable accumulator example checks raw negative3 with control `0x800001`:
count1 returns raw negative2 (`0xfffffffffffffe`) without inventing caller CCR.
Independent native tests use repeated signed division/floor for262,144 random
inputs, plus all64 counts across extrema, negative odd values, alternating bits
and upper-control aliases. O2 and UBSan both pass. The optional architecture
runner adds262,144 actual `ASR X0,A,A` instructions and exact accumulator checks
per build, including36,864 counts55..63. It verifies literal instruction PC,
entry/readback, unchanged B/control registers and actual typed5-bit SC. Existing
arithmetic and variable-left fixtures keep their separate RNG streams unchanged.

The reference is the supplied original DSP56300 interpreter/library build under
genuine MMU mapping, with source/library hashes and scratch-cleanup receipts.
It uses no device firmware. These gates establish the declared arithmetic
boundary, not a complete consumer sequence, JIT or physical-hardware behavior.

## Delay windows with storage and reset policies

`DelayLine<T,Storage,Reset>` keeps `T` coordinate/interpolation arithmetic and
`Storage` sample precision across `read`, `readWithArithmetic`, and borrowed
integer windows. `IntegralWindow` masks uninitialized logical-reset history
exactly as scalar reads do; no history mutation is permitted while borrowing.
`ReverseSpan::data` points to `const Storage`, so raw reads expose retained
precision. With logical reset, raw-window setup rejects until the entire ring
is initialized, preserving the supplied cursor on rejection. Scalar/integral
reads can consume those logical zeros immediately. Raw spans retain their
separate nonfinite/signed-zero contract and never synthesize materialized data.
The physical/default policy keeps its original read arithmetic and bounded
wrap. No read, window query, reset or write allocates. Preparation still owns
allocation. Mixed-storage/reset tests include stale NaNs, reset/refill, exact
window/scalar comparisons and transactional raw-window rejection under O2,
uncontracted arithmetic and sanitizers.

## Fixed-capacity single-owner FIFO

`<dsp_lab/runtime_fixed_fifo.hpp>` exposes `FixedFifo<T, Capacity>` in
`dsp_lab::runtime`. Capacity must be positive. T must be trivially copyable, trivially copy assignable and
trivially default constructible (for example `std::array<std::int32_t, 2>`).
The queue copies payloads exactly, without validation, conversion or scaling.
Storage is inline, fixed at compile time, with no allocation, locks or I/O.
Serialize access externally; this is a single-owner queue, not a concurrent queue.

Default construction is empty. `size()`, static `capacity()`, `empty()` and
`full()` observe logical occupancy. `bool push(const T&) noexcept` appends in
constant time; on full it returns false and preserves all queued data, dropping
the attempted newest payload. `bool pop(T&) noexcept` removes the oldest item;
`bool peek(T&) const noexcept` copies it without removal. Empty pop/peek return
false and preserve both queue and output. The caller owns overflow latches,
blocking/retry/wake policy, scheduling and interpretation of payloads.
`bool replaceFront(const T&) noexcept` overwrites only the existing oldest
payload in constant time. It returns false without mutation on empty. On
success it preserves occupancy, both cursors and every other queued item,
including across wrap and independent queue copies. It performs no payload
conversion, allocation or notification.


`clear() noexcept` resets occupancy in constant time without scrubbing retired
storage. `bool prepare(const T* oldestFirst, std::size_t count) noexcept` replaces
the queue in O(count) time from a caller-owned readable oldest-first range.
Null with count0 means empty; count exceeding capacity or null with nonzero
count returns false without mutation. No history or cold prefill is inferred.
The caller supplies the actual startup/snapshot content, either with prepare
or explicit pushes. Copies/assignments copy independent complete queue state,
including wrapped indices, for caller-managed transactions. Operations add no
automatic scheduling latency; the caller chooses when queued data is consumed.

```cpp
#include <dsp_lab/runtime_fixed_fifo.hpp>
#include <array>
#include <cstdint>
using Frame = std::array<std::int32_t, 2>;
dsp_lab::runtime::FixedFifo<Frame, 8192> queue;
const std::array<Frame, 512> actualPrefill{};
queue.prepare(actualPrefill.data(), actualPrefill.size());
Frame oldest{};
queue.pop(oldest);
auto candidate = queue; // independent staged state
candidate.push(Frame{-8388608, 8388607});
candidate.replaceFront(Frame{12, 34}); // only the oldest payload changes
```

Run [the complete example](../examples/cpp_runtime_fixed_fifo.cpp), CMake target
`dsp-lab-runtime-fixed-fifo-example`, or installed example `cpp-runtime-fixed-fifo`.
`tests/test_runtime_fixed_fifo.py` compares 600000 operations against an
independent deque model (capacities1,3,8192), plus full/empty/failed prepare,
copy/wrap/reset, front-only replacement at wrapped/full/empty states and
independent-copy/allocation-forbidden checks under O2, UBSan and ASan.

## Explicit DSP56300 stack snapshots

Header `<dsp_lab/runtime_stack.hpp>` (also in `runtime.hpp`) provides checked,
allocation-free transformations of an explicitly supplied full stack snapshot:

```cpp
struct Dsp56300Stack16 {
    std::array<std::uint64_t, 16> slots;
    std::uint32_t pointer, count, status;
};
struct Dsp56300StackRead24 {
    Dsp56300Stack16 state;
    std::uint32_t value;
};
bool validDsp56300Stack16(const Dsp56300Stack16&) noexcept;
std::optional<std::uint32_t> peekDsp56300Ssh24(const Dsp56300Stack16&) noexcept;
std::optional<std::uint32_t> peekDsp56300Ssl24(const Dsp56300Stack16&) noexcept;
std::optional<Dsp56300StackRead24> popDsp56300Ssh24(const Dsp56300Stack16&) noexcept;
std::optional<Dsp56300Stack16> pushDsp56300Ssh24(const Dsp56300Stack16&, std::uint32_t value) noexcept;
std::optional<Dsp56300Stack16> writeDsp56300Ssl24(const Dsp56300Stack16&, std::uint32_t value) noexcept;
std::optional<Dsp56300Stack16> pushDsp56300PcSr24(const Dsp56300Stack16&, std::uint32_t returnAddress) noexcept;
std::optional<Dsp56300StackRead24> popDsp56300Pc24(const Dsp56300Stack16&) noexcept;
std::optional<Dsp56300StackRead24> popDsp56300PcSr24(const Dsp56300Stack16&) noexcept;
```

Each slot is an unsigned48 packed word: SSH/PC occupies bits47..24 and SSL
bits23..0. All 16 slots are required, including inactive slots. `pointer` and
`count` are the actual independent unsigned5 SP and SC, with no inferred relation
between them. `status` is actual current unsigned24 SR. A zero-initialized object
or a list of return PCs does not establish these actual values. The caller owns
snapshot acquisition, state and transaction publication, and supplies a new
actual `status` after arithmetic outside these primitives.

The slot index is `pointer & 15`. Peeks change no state. Raw SSH pop reads the
current SSH, decrements both SP/SC and leaves all slot bits and current SR intact.
Raw SSH push increments both SP/SC and overwrites only the target SSH; its
existing SSL is preserved. SSL write changes only the current slot's low24 bits
without moving SP/SC or changing current SR. Call-style `pushDsp56300PcSr24`
sets the new slot's PC and its SSL from the explicit return address and actual
current SR. `popDsp56300Pc24` has the raw SSH-pop behavior. RTI-style
`popDsp56300PcSr24` additionally restores current SR from that actual slot's SSL.
Each pop result's `value` is the unsigned24 SSH/PC; zero is a valid value.

State validation rejects a slot wider than48 bits, SP/SC wider than5 bits, or
current SR wider than24 bits. Write payloads and return addresses must fit
unsigned24. The admitted transition domain excludes slot-index wrap (pop at
index0 or push at index15) and count under/overflow (pop with count0 or push with
count31). These cases return `nullopt` without mutation. The optional upstream
interpreter asserts on index wrap and does not establish an architectural
count-overflow policy; this API supplies no invented fault or wrapping behavior.
Peeks and in-place SSL writes admit valid snapshots at those boundaries.

All functions are `noexcept`, use fixed storage, own returned copies and perform
no allocation, I/O, opcode decoding, scheduling or global-state access. They have
no signal-processing latency. There is no implicit reset, default current SR,
firmware execution, exception/interrupt dispatch, or processor-PC update. The
caller composes instruction timing, arithmetic flags, DO/REP behavior and actual
return-PC control flow separately. Copies are independent and rejected calls
leave the supplied snapshot unchanged.

The original-instruction reference cohort has 53,584 admitted cases and
1,018,096 exact comparisons over full slots, independent SP/SC and actual current
SR. It covers MOVEC SSH/SSL reads and writes, JSR pair pushes, RTS and RTI; the
3,760 index/count-boundary combinations are explicitly unqualified. The original
semantics were recorded separately before the native implementation. This is an
interpreter architecture check, with no firmware, JIT, hardware, complete CPU or
consumer integration claim.

See [`cpp_runtime_stack.cpp`](../examples/cpp_runtime_stack.cpp) for an explicit
synthetic snapshot distinguishing raw SSH writes from call-pair writes. Run
`python -m unittest discover -s tests -p test_runtime_stack.py -v` for contracts,
copy independence, zero-value handling and ASan/UBSan. Optional upstream checks
use existing local sources/libraries and download nothing:

```sh
python tools/check_dsp56300_stack.py --source /path/to/dsp56300/source \
  --build /path/to/dsp-build --output /path/to/fresh-report.json
```

Add `--ubsan` for the sanitized reference driver. The optional unittest uses
`DSP_LAB_DSP56300_SOURCE` (the external project root containing
`source/cpu/dsp56300/source`) and `DSP_LAB_DSP56300_BUILD` (containing `dsp/`).
Reference MMU access must be available; fallback memory mappings are rejected.

## Raw56 accumulator rounding with actual status

`#include <dsp_lab/runtime_accumulator_rounding.hpp>` supplies the header-only,
allocation-free C++17 function:

```cpp
std::optional<dsp_lab::runtime::Dsp56300Accumulator56>
dsp_lab::runtime::roundDsp56300Accumulator56(
    dsp_lab::runtime::Dsp56300Accumulator56 input) noexcept;
```

`input.accumulator` is unsigned raw56 accumulator storage, not a normalized
float or a narrowed signed24 word. `input.status` is the caller's actual full
unsigned24 SR. A processing-mode label cannot supply the other status fields.
The output retains the same two-field representation. All raw56 inputs are
supported in the admitted arithmetic modes, including zero and both signed
boundary transitions. Quantization wraps modulo 2^56; it never clamps to 24 or 32
bits and never saturates a signal.

| Actual S0/S1 bits | Discarded low bits | Quantization step |
| --- | --- | --- |
| Both clear |24|2^24|
| S0 set, S1 clear |25|2^25|
| S1 set, S0 clear |23|2^23|

Actual SR_RM clear selects nearest with exact ties to even. SR_RM set selects
nearest with exact ties toward positive infinity, including negative ties.
The low discarded bits are zero in the result. A second application preserves the quantized data. Its V clears because the
already quantized value cannot overflow; L remains sticky. No floating-point conversion, fitting or approximation is used.

The returned actual status preserves C, S and unrelated SR bits. L is sticky.
V records a signed56 rounding overflow and also sets L; otherwise V clears.
N/Z/E/U classify the raw quantized result using the actual scaling bits.
The V/L source of truth is the DSP56300 Family Manual Rev. 5, instruction RND
(printed pages 13-163/164) and SR definitions (5-14/16). The original
interpreter clears V, including positive signed56 wrap cases, and can fail to
set L there. That conflicting model is retained as historical reference
behavior; it does not override the manual-defined overflow flags. This is not
a new wide-MAC overflow policy. Compatibility, loop, cache, priority and other retained SR bits remain
independent. The helper neither executes an instruction nor changes a PC,
clock, stack, peripheral or external state.

Input accumulator bits beyond 56, SR beyond 24, simultaneous S0/S1, and SA/DM/SM
arithmetic modes reject with `nullopt`. Rejected calls leave the supplied input
unchanged. No alternate rounding mode or substitute result is selected. The
API owns only a returned value, has no reset/global state, allocates nothing,
performs no I/O or locking, and has no signal-processing latency. A zero result
is a valid present value.

`examples/cpp_runtime_accumulator_rounding.cpp` contrasts the two RM histories
at an exact half-way point. CMake example target
`dsp-lab-runtime-accumulator-rounding-example` requires no Python runtime.

Optional qualification uses caller-provided local DSP56300 sources and
matching FORCE_INTERPRETER/DEBUGGER0 libraries, downloading nothing:

```sh
python tools/capture_dsp56300_rounding_semantics.py \
  --source /local/dsp56300/source --build /local/build/dsp \
  --output /local/fresh-independent.json
python tools/check_dsp56300_rounding.py \
  --source /local/dsp56300/source --build /local/build/dsp \
  --output /local/fresh-api.json --ubsan
```

The independent quotient/remainder data witness was qualified before adding
the API. Its original-interpreter V-clear expectation is historical
characterization, not a hardware flag oracle.
Each optimized and UBSan original cohort contains 786,432 instructions and
6,291,456 state checks across three scaling modes, two RM values and both
accumulators, including 58,968 exact ties and 29,490 positive mathematical wrap
cases. The corrected API check adds 1,572,864 native value/status/unchanged-input
checks to the same reference cohort. It retains the strict historical original
comparator and separately requires 58,980 V disputes at positive mathematical
wraps; L disputes are counted where incoming L is clear. Native and original
results must agree outside the specifically disputed V/L bits. Genuine MMU mapping, frozen
original sources/libraries and cleanup are required. This is architecture-only
original-interpreter qualification, not a physical-hardware or plugin-sonic
claim.

See [RND overflow reference validity](RND_OVERFLOW_REFERENCE_VALIDITY.md) for the
manual source, historical immutable receipts, exact controls and remaining
physical-hardware qualification boundary.

## Accumulator transfer growth terms from an actual pair

`#include <dsp_lab/runtime_accumulator_flags.hpp>` supplies a pure C++17
classifier:

```cpp
struct dsp_lab::runtime::Dsp56300TransferGrowth56 {
    bool aGrowth, bGrowth;
};
std::optional<dsp_lab::runtime::Dsp56300TransferGrowth56>
dsp_lab::runtime::classifyDsp56300TransferGrowth56(
    std::optional<dsp_lab::runtime::Dsp56300Accumulator56> actualA,
    std::optional<dsp_lab::runtime::Dsp56300Accumulator56> actualB) noexcept;
```

Both arguments must be genuine raw56 accumulator/full24-SR snapshots from the
same pre-bus-read boundary. Their complete SR words must match, including
unrelated condition and mode bits. Unknown snapshots are `nullopt` and reject;
they must not be replaced with zero. A known numeric zero is valid. The caller
owns the provenance and phase of the supplied snapshots: numerical equality
of the SR words does not establish that they were captured at the same instant.

The returned booleans compare raw bit pairs 46/45 with no scaling, 47/46
with scaling down (SR S0=1), and 45/44 with scaling up (SR S1=1). A term is true
when its pair differs. The DSP56300 Family Manual Rev. 5 is internally
inconsistent: the scaling-mode table on printed page 5-13 (PDF page 93) gives
these directions, while the separate S-bit row on printed page 5-14 (PDF page
94) labels the scaling directions oppositely. The down row on page 5-13 also
prints the B expression as B7 XOR B46; that apparent typo is not silently
repaired as a source citation.

Thirty-four predeclared controls on unmodified NXP Suite56 simulator VERSION
6.4.4 (06-19-2002), unprotected 56362, independently support the implemented
pair table for both accumulators. The controls include all three modes,
selected/null/peer/incoming-S cases and up-mode limiting. The prior reversed
scaling proposal disagreed on eight cases; negated U disagreed on ten. Both
failures are retained in the separate evidence. These positions differ from
the existing U classifier; negated U is not a replacement. The native test
also checks 196,608 complete pairs and an independent conceptual pre-limit bus
fraction-bits22/21 oracle. This is vendor-model qualification, not physical TI2
or whole-plugin sonic parity.

This function does **not** choose the actual bus-read participants, combine
the terms with OR, update sticky S, return an inferred full SR or perform a
transfer. The consumer must qualify the instruction's participants and
pre-transfer phase before applying a status policy. An original model with
disabled S updates cannot establish those facts. The separate terms let a
caller retain that uncertainty explicitly.

Missing snapshots, inconsistent actual SR, fields wider than their declared
raw56/full24 widths, SA/DM/SM and reserved scaling reject with `nullopt`. The
supported arithmetic domain matches the existing full-status accumulator
helpers; RM may be either value. No existing validator or consumer admission
is widened. The classifier preserves its inputs, allocates nothing, owns no
state or reset, performs no I/O or locking, and has zero signal latency. It
does not execute an instruction, access PCU/AGU state or qualify physical
hardware. A present result containing two false values is a valid result.

`examples/cpp_runtime_transfer_growth.cpp` is runnable and prints `1 0` from
explicit synthetic snapshots, then verifies that a missing peer rejects.
The CMake example target is `dsp-lab-runtime-transfer-growth-example`.

## Logical operations on accumulator middle words

Include `<dsp_lab/runtime_accumulator_logic.hpp>`:

```cpp
std::optional<dsp_lab::runtime::Dsp56300Accumulator56>
dsp_lab::runtime::andDsp56300Accumulator56(
    Dsp56300Accumulator56 actual, std::uint32_t source24) noexcept;
std::optional<dsp_lab::runtime::Dsp56300Accumulator56>
dsp_lab::runtime::logicalShiftLeftOneDsp56300Accumulator24(
    Dsp56300Accumulator56 actual) noexcept;
std::optional<dsp_lab::runtime::Dsp56300Accumulator56>
dsp_lab::runtime::logicalShiftRightOneDsp56300Accumulator24(
    Dsp56300Accumulator56 actual) noexcept;
```

These are pure ALU operations on bits 47–24 (A1 or B1) of the supplied raw56
accumulator. Bits 55–48 and 23–0 remain exactly unchanged. AND consumes a
decoded unsigned 24-bit source operand; a short immediate must already be zero
extended by the caller. Each shift moves the middle word by exactly one bit
and inserts zero. There is no variable-count decoding, arithmetic sign
extension, saturation, instruction dispatch or firmware execution.

The actual complete incoming 24-bit status is required. N describes bit 47 of
the result, Z tests only bits 47–24, and V clears. AND preserves C. Left shift
copies old bit 47 into C; right shift copies old bit 24 into C. S, L, E, U and all unrelated
status bits remain unchanged by this ALU operation, independently of the
extension/fraction values and the new middle word. In particular, a nonzero
extension or fraction does not prevent Z, and the raw 56-bit sign is not N.

Accumulator-to-bus moves are separate from the ALU operation. An authored
instruction with a parallel move can require an additional sticky-S or
limiting effect. The caller must compose that effect using the genuine
pre-instruction transfer participants; these functions do not infer it from
the destination accumulator. They do not manufacture missing current status.

Inputs must fit a raw unsigned 56-bit value and a 24-bit status word. The existing accumulator-domain
guards apply: status mask `0x124000` must be clear, and scaling bits `0xC00`
must not both be set. Other actual status bits, including the admitted scaling
patterns and rounding/compatibility/loop histories, remain explicit. An AND
source above `0xFFFFFF` is invalid, including an implicitly converted negative
signed source. Rejection returns `nullopt`; no input is changed. Callers own
register/memory extraction and decoded source representation.

All functions are allocation-free, stateless and `noexcept`; they add no
latency, buffering, reset state, clock ownership or external runtime. Native
contracts cover 1,572,864 deterministic raw56/status/operand histories for all
three operations, 14 literal controls that distinguish middle-word flags from
full 56-bit flags, invalid fields, unchanged inputs and allocation freedom.
Optimized and ASan/UBSan variants and the runnable CMake example are provided:

```sh
python -m unittest discover -s tests -p test_runtime_accumulator_logic.py -v
```

`examples/cpp_runtime_accumulator_logic.cpp` prints:

```text
ab0b0000012345 8880f1
ab160000012345 8880f0
ab058000012345 8880f0
```

The contract follows the DSP56300 Family Manual, Rev. 5: AND on printed
pages 13-11–12, LSL on 13-93–94, LSR on 13-95–96, and the accumulator-to-bus
condition rules on page 5-14. Original-interpreter comparisons use synthetic standalone
instructions with no parallel move; they are separate from physical TI2,
full-instruction parallel-transfer and complete-plugin qualification.

Optional original-model qualification uses caller-provided local DSP56300
sources and a matching FORCE_INTERPRETER/DEBUGGER0 build. The build directory
must retain its verified `provenance.json`, including source/library hashes
and the actual interpreter-mode probe result. The checker verifies those
inputs and requires genuine MMU mapping; it downloads nothing:

```sh
python tools/check_dsp56300_accumulator_logic.py \
  --source /local/dsp56300/source --build /local/build/dsp \
  --output /local/fresh-logic.json
python tools/check_dsp56300_accumulator_logic.py \
  --source /local/dsp56300/source --build /local/build/dsp \
  --output /local/fresh-logic-ubsan.json --ubsan
```

Each profile checks 2,359,536 synthetic instructions across both accumulators,
all 256 CCR values, the admitted scaling/RM histories and every SP/SC5 cell.
Its 141,572,160 exact checks include peer/accumulator aliases, 30 context
registers, all 16 packed stack slots, PC and retirement; 9,438,144 additional
checks cover native API values and unchanged inputs. It authenticates all six
instruction encodings and includes 240 literal controls. No variable-count
or parallel move is exercised. All generated source/build scratch is removed;
the caller-selected scalar receipt remains.


## Middle-word rotate and complement; raw24 bit change

`<dsp_lab/runtime_accumulator_logic.hpp>` provides these pure, checked C++17
operations on an explicit `Dsp56300Accumulator56 { accumulator, status }`:

```cpp
std::optional<Dsp56300Accumulator56>
rotateLeftOneDsp56300Accumulator24(Dsp56300Accumulator56 actual) noexcept;
std::optional<Dsp56300Accumulator56>
notDsp56300Accumulator24(Dsp56300Accumulator56 actual) noexcept;
```

Both operate only on bits47..24; extension bits55..48 and fraction bits23..0
remain unchanged. Rotate inserts actual incoming C into bit24, copies old
bit47 into C, sets N from new bit47, sets Z when the new middle word is zero,
and clears V. Complement inverts the middle24 word, sets N/Z the same way,
clears V, and preserves C. Both preserve S/L/E/U and all unrelated current
status bits. They do not perform a full56 logical shift or sign extension.

Inputs must fit raw56/full24 and the existing accumulator arithmetic domain:
SA/DM/SM and reserved scaling reject; admitted scaling0/1/2 and RM0/1 are
preserved explicitly. Invalid input returns `nullopt` without modifying its
value. These functions add no parallel-transfer S/limiting effect, memory,
PCU/AGU behavior, bus participants, timing or instruction execution. Consumers
must separately qualify actual operand snapshots and instruction composition.

`<dsp_lab/runtime_word_bits.hpp>` adds:

```cpp
std::optional<Dsp56300Word24>
changeDsp56300Word24Bit(Dsp56300Word24 actual, unsigned bit) noexcept;
```

The raw unsigned24 word and full unsigned24 status must fit their widths and
`bit` must be0..23. The selected word bit toggles and C receives its previous
value; every other status bit remains unchanged. This word operation accepts
all actual full24 status patterns because it performs no accumulator ALU
classification. The caller extracts and publishes register fields; SR-register
destinations, memory transactions, parallel transfers and bit instruction
execution are not part of this API. Invalid input returns `nullopt`.

All three APIs are stateless, allocation-free, nonmutating and `noexcept`, with
zero buffering/latency and no reset, hidden clock, I/O or runtime dependency.
The runnable `examples/cpp_runtime_seed_bit_ops.cpp` prints:

```text
ab579bdf012345 8880f1
ab543210012345 8880f1
0 8880ff
```

Run `python -m unittest discover -s tests -p test_runtime_seed_bit_ops.py -v`.
Literal controls distinguish middle-word from raw56 flags; contract checks
cover all CCR patterns, scaling/RM histories, Cin/Cout, unchanged outer words,
25-step carry-ring rotation, complement/bit-toggle involutions, invalid fields
and allocation freedom. Synthetic original-interpreter evidence is a separate
model-only qualification, not vendor or physical-hardware evidence. Complete
consumer caller/parallel/loop/status histories require their own qualification.

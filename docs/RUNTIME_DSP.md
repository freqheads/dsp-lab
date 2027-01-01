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

VoxShift uses `Radix2FFT<2048,float>`. Focus retains its existing table preparation
and uses the raw butterflies instead. These two interfaces retain different
planning and numerical call boundaries. GCC can lower complex arithmetic
differently after splitting a complete FFT method into separate calls, even
when an isolated transform test passes. The fixed plan therefore keeps its
combined permutation/butterfly/scaling method intact. Verify the complete
consumer under its production compiler flags, as well as standalone kernels.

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
`run_mpc_build(sdk, arguments, extra_flags=())` adapts an external SDK's
`COMMON_FLAGS/main` interface in memory, appends the shared include path and
caller flags, and leaves its source/configuration unchanged. It rejects known
fast-math flags rather than changing a product's numerical recipe silently.
Its in-memory Docker adapter adds the same external header mount.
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

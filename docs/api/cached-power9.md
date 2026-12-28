# Optional degree-nine power-basis history

`<dsp_lab/runtime_cached_power9_history.hpp>` provides a separate, explicitly
selected two-channel fractional-delay cache. It projects an existing normalized
linear phase bank into degree-nine Chebyshev coefficients during setup, converts
those **FIR coefficients** once into monomial coefficients, and computes new
power-basis FIR frames directly after raw writes. Reads use Horner or Estrin
arithmetic. Existing `CachedChebyshevHistory` objects retain their ordinary
Clenshaw arithmetic and type. This API is experimental; selecting it does not
qualify a consumer's output, latency or CPU cost.

```cpp
#include <dsp_lab/runtime_cached_power9_history.hpp>
namespace rt=dsp_lab::runtime;
using Cache=rt::CachedPower9History<
    rt::CachedPower9Evaluation::hornerFma,
    rt::CachedChebyshevBackend::neon>;
// Reader, histories and cache must be prepared outside processing.
// See the complete example for checked setup, staging and original fallback.
```

The complete template order is `Evaluation, Backend, Taps=64, Phases=1024,
ProjectionNodes=1024, Epoch=std::uint64_t, SessionEpoch=std::uint64_t`.
Evaluation and backend are required closed enum values. Evaluation is
`CachedPower9Evaluation::{hornerFma,estrinFma}`; backend is
`CachedChebyshevBackend::{portableFma,neon}`. Degree nine, binary64 derived
values, two channels and binary32 raw storage are fixed. Taps are even and at
least four; projection nodes exceed nine; phase-bank bounds follow the existing
reader. Epoch types are unsigned integral types other than `bool`. A small
`SessionEpoch` is useful for exhaustion tests, not reduced audio precision.

## Setup, ownership and reset

`History` is `CertifiedDelayHistory<float,Epoch>`, `Histories` is an array of two
`const History*`, and `Values` is an array of two `double`. Histories remain the
only raw sample owners. Copy and move are deleted for the cache. All owners must
stay alive at stable addresses through every borrowed session. All operations
are serialized: concurrent raw writes, preparation, reads or destruction are
unsupported. No session extends an owner's lifetime.

`bool prepare(const Histories&, float maximumMagnitude, const Reference&)`
accepts the same typed reference banks as the existing projection plan:
`WindowedSincReader<double,Taps,Phases>`,
`FloatStoredSincReader<double,Taps,Phases,PreparedPhases>` or
`PreparedFloatDeltaSincReader<double,Taps,Phases,PreparedPhases>`. It also accepts
a ready `ChebyshevSincBasisPlan<9,Taps,Phases,ProjectionNodes>` through the
setup-only plan-copy overload. An unready source plan refuses preparation. For
a reader reference, prepare it first with the consumer's cutoff and linear
interpolation. Export uses its full double bank even when its prepared float
grid is smaller. Unprepared or nearest-interpolation readers refuse projection.
The reference reader/plan need not remain alive for cache evaluation, but
consumers normally retain the original reader for their complete fallback.

Setup requires `FE_TONEAREST`. Both histories must be prepared, nonnull, have
equal capacity at least `Taps+2`, and share the supplied positive normal magnitude
bound. Raw magnitudes are linear sample amplitudes. The product of that bound
and the converted coefficient L1 sum must be normal, positive and no larger
than `numeric_limits<double>::max()/1024`. Setup rejects invalid projections,
nonfinite/subnormal source coefficients, or nonzero source coefficients outside
`[2^-800,2^800]` in magnitude. Signed zeros are permitted. Setup classification
uses IEEE binary64 bit representations so ARM flush-to-zero cannot silently
admit a forbidden subnormal as zero.

Conversion preserves the coefficient convention with `x=2*fraction-1`:
`c0 + sum(c[k]*T_k(x))` becomes `sum(p[j]*x^j)`. It accumulates the integer
conversion matrix with explicit double FMA. There is one retained power
coefficient table and one derived-frame ring; no raw duplication and no
per-read or per-push transformation of old Chebyshev frames occurs. The setup
projection, conversion scratch, coefficient staging and exported bank can use
substantial stack; preparation also allocates the derived ring. Call it outside
the callback on a thread with sufficient stack. Allocation failure can throw.
Invalid setup returns false. Either failure preserves the previous cache,
conversion summary, mutation token and valid sessions. Failure does not promise
to restore floating-point status flags or `errno`.

`bool reset(const Histories&) noexcept` retains allocation and coefficients,
invalidates derived frames and records current raw epochs. Reset the raw owners
first and then the cache. A raw-only reset or reprepare is still detected by
discontinuity/epoch checks; it does not authorize stale cached output. Successful
cache preparation/reset invalidates old sessions. The reader's cutoff,
interpolation and the consumer's audio clock remain local configuration.

## Processing and original fallback

Call `bool pushAfterWrite(const Histories&) noexcept` **once after both raw
writes succeed**, never once per read. It forms ten new double FIR values per
channel directly from the newest `Taps` raw samples, using the converted
coefficients and the ordinary tap accumulation order. It retains the existing
certification, epoch, discontinuity, capacity, support, normal-domain and frame
publication checks. A failed push may advance or invalidate derived metadata;
it never modifies raw samples. Keep calling the original reader when the cache
is unavailable.

This delegates to the ordinary cache's contiguous reverse-span traversal.
Span-boundary checks occur between common runs; tap/FMA order, coefficients,
precision, owner guards and publication remain unchanged. The frozen-dev25
[preservation tests](../RUNTIME_DSP.md#cached-chebyshev-fir-history-and-coordinate-policy-views)
compare complete scalar/status/FP-flag streams per compiler recipe. This
internal traversal change adds no selector, layout change or CPU claim.

`bool tryRead(const Histories&, double ageSamples, Values&) const noexcept`
checks both current owners and cached frame state before evaluation. Age is in
**samples**, with age one naming the newest written raw sample. A finite age
must have `floor(age) >= Taps/2` and
`floor(age) <= capacity-2-Taps/2`, and its frame must be available. Fractional
phase is unchanged. The cached-frame index uses
`floor(age)-(Taps/2-1)`; this internal mapping is not an added audio delay.
Every false read leaves the entire output array unchanged. A nonfinite or
subnormal final value also rejects transactionally; signed zero is allowed.
The consumer must stage and perform its **complete original paired read** on
a miss. A cache miss is not a new permission to drop audio or alter fallback.

Horner uses nine explicit FMAs per channel. On ARM64, the requested `neon`
backend evaluates two channels with double vector FMAs; otherwise it falls back
to portable `std::fma`. Estrin uses nine explicit FMAs per channel plus the
shared powers `x²`, `x⁴`, `x⁸`, with a different dependency/rounding structure.
Its evaluator is portable FMA even when push uses NEON. The two reporting
methods distinguish this:

- `compiledBackend()` reports the selected **push** implementation, including
  portable fallback on a non-ARM64 platform.
- `compiledEvaluationBackend()` reports Horner's available backend, or
  `portableFma` for Estrin.

Portable FMA can call a platform library. Operation counts and shorter dependency
chains alone establish no speedup. Horner, Estrin and ordinary Clenshaw are
separate arithmetic choices and need independent complete-consumer checks.

No processing method allocates, locks, performs I/O or changes floating-point
control flags. The cache introduces no output queue, extra history support or
new phase coordinate. Callback execution time, model acquisition/age,
transformed response and physical monitoring delay remain separate quantities.

## Tentative read sessions

`beginReadSession(const Histories&) const & noexcept` returns a copyable,
nonowning `ReadSession`; the rvalue-owner overload is deleted. Default,
ineligible or exhausted sessions are empty. Keep each true result from
`session.tryReadTentative(ageSamples, stagedValues)` private until
`session.validate()` succeeds after the **whole** batch. Preserve the initial
`bool(session)` if using it to decide whether validation is required; a later
false bool is not validation. A false tentative query leaves its output intact.

The session wraps the original nonwrapping mutation token. Push/reset/reprepare
invalidates the token before stale frame access. Raw-only writes can leave
tentative queries readable; final validation checks all raw owners/epochs and
must catch them before publication. If it fails, discard and recompute **every**
staged read through the original paired reader, then publish together only if
all succeed. These guarantees require serialized access and live stable owners.

Token exhaustion permanently disables new sessions for that cache object's
remaining lifetime; reset/reprepare cannot revive an old token. The fully
checked `cache.tryRead` remains available after session exhaustion. Failed setup
preserves prior sessions as described above. The
[runnable example](../../examples/cpp_cached_power9_history.cpp) demonstrates
staged publication, raw-only invalidation, whole-batch fallback and preserving
the previous published batch when an original read fails.

## Inspection and numerical limits

`powerCoefficients() const noexcept` returns a borrowed reference to the retained
`array<array<double,10>,Taps>`. `conversionSummary() const noexcept` returns the
following five double fields. References must not outlive the cache; successful
preparation replaces the values. They are not independent owning snapshots.

| Field | Meaning |
| --- | --- |
| `sourceL1` | Upward accumulation of absolute projected Chebyshev coefficients |
| `powerL1` | Upward accumulation of absolute stored monomial coefficients |
| `weightedAbsoluteL1Upper` | Upward bound on the sum of absolute integer-matrix products |
| `conversionAbsoluteErrorL1Upper` | Upward accumulation of the setup gamma-five conversion bound |
| `maximumStoredCoefficientCondition` | Maximum upward `absoluteRowSum/abs(storedCoefficient)`; infinity is retained for nonzero rows cancelling to zero |

These fields quantify **coefficient conversion**. They do not bound every
intermediate polynomial value, relative error near signal cancellation, total
reader approximation, output quality or latency. `derivedBytes() const noexcept`
counts the derived-frame vector payload only, excluding owner metadata,
coefficients, sessions, allocator overhead and the raw owners. The tested
64-bit ARM build observed a 40-byte owner increase and an 8-byte session increase
relative to the ordinary double cache, with the same derived-ring size. These
are observations, not fixed ABI/`sizeof` promises.

Callers must keep round-to-nearest on setup and **every processing thread for
the full lifetime of use**; processing methods do not query it on each callback.
Nothing sets or restores FTZ/DAZ, traps, rounding or compiler contraction. The
coefficient classifier and finite setup/push/evaluation checks were exercised
under ARM FZ0/FZ1, but arbitrary coefficient banks, underflowing polynomial
intermediates, exception/trap timing, different targets/compilers or arbitrary
host FP environments are unqualified. A normal-or-zero final output does not
prove that every intermediate avoided underflow. Retain the original fallback
and consumer-specific FP policy; do not infer a universal error guarantee from
the template surface.

The bounded source/owner audit used the declared degree-nine, 64-tap,
1,024-phase/projection configuration and independent Decimal120 comparisons.
It found no exercised owner transaction, lifetime-token or old-default defect;
it does not establish complete-consumer sound/response/CPU admission. Generic
`detail::PreparedPower9Fir` and bridge types remain implementation details,
not independently stable public APIs. Original cache behavior and existing
readers remain selectable and need exact default-preservation checks when the
header context changes.

Build the standalone example from a checkout or installed package containing
this optional header:

```sh
c++ -std=c++17 -O2 -fno-fast-math \
  -I"$(python -m dsp_lab cpp --include-dir)" \
  examples/cpp_cached_power9_history.cpp -o /tmp/dsp-lab-power9
/tmp/dsp-lab-power9
```

The example observes round-to-nearest and ARM FZ0 without changing them and
prints a successful staged-publication/fallback message for each evaluation.
Its output is a functional example result, not a throughput measurement.

# Optional NEON rolling-pitch policies (C++17)

Header: `<dsp_lab/runtime_pitch_neumaier.hpp>`; namespace: `dsp_lab::runtime`.
Choose the policy before preparing the tracker. Preparation and moves belong
outside processing; every operation on an instance must be serialized.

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

The first two template arguments, their `scalar,eager` defaults,
configuration/result types and original backend values zero/one are retained.
The optional third argument keeps eager startup by default; the separate
[startup policy guide](neumaier-startup.md) describes batching before readiness.
These are compile-time
choices, without state conversion or runtime policy switching. Unknown backend
or update values fail at template instantiation. Exhaustive switches over the
backend enum must handle its appended values.

The [appended backend 5](neumaier-interleave.md) requests interleaved four-lag
replay only with explicit deferred8/startup8 schedules. Existing backend values
0–4 retain their original `serialPairs` path, three-argument template arity,
type identities and defaults. No existing type is renamed to select this option.

| Backend ordinal | Request | Lag storage | AArch64 paired lag residual | Schedules | `compiledBackend()` on AArch64 |
| --- | --- | --- | --- | --- | --- |
| 0 | `scalar` | interleaved `Sum` | scalar Neumaier | eager, deferred8 | `scalar` |
| 1 | `neon4` | interleaved `Sum` | magnitude-selected Neumaier | eager, deferred8 | `neon4` |
| 2 | `neon4TwoSum` | interleaved `Sum` | TwoSum | eager only | `neon4TwoSum` |
| 3 | `neon4SoA` | separate double high/low vectors | magnitude-selected Neumaier | eager, deferred8 | `neon4` |
| 4 | `neon4SoATwoSum` | separate double high/low vectors | existing TwoSum helper | eager, deferred8 | `neon4TwoSum` |
| 5 | `neon4SoATwoSumInterleaved4` | separate double high/low vectors | same TwoSum, four-lag replay | deferred8 plus startup deferred8 only | `neon4TwoSum` |

`requestedBackend` retains the exact request. `compiledBackend()` reports the
arithmetic backend, so ordinary SoA reports `neon4` and SoA/TwoSum reports
`neon4TwoSum` (including appended backend 5), with storage reported separately
by `lagStoragePolicy`. On other targets every request reports `scalar` and uses
the existing scalar arithmetic fallback; an SoA request still owns separate
storage and reports `RollingYinLagStorage::separate`. Other requests report
`RollingYinLagStorage::interleaved`. A reported backend does not prove emitted
instructions, numerical equivalence, or a CPU improvement.

## Separate storage with ordinary Neumaier arithmetic

```cpp
using SeparateDeferred = NeumaierRollingYin<
    RollingYinBackend::neon4SoA, RollingYinLagUpdate::deferred8>;
```

`neon4SoA` and `neon4SoATwoSum` select two double vectors for the lag accumulator's high and
low components. Scalar seams and non-AArch64 fallback use the original scalar
`Sum::add` through a storage proxy. AArch64 paired updates and deferred replay
retain the ordinary Neumaier expression and original order. The lag payload
stays the same size. This choice adds one vector control object and one prepare
allocation; preparation stays transactional, and processing/query/reset/repair
paths perform no allocation. The old scalar/neon4 specializations continue to
select `std::vector<Sum>` itself.

SoA changes the accumulator loads/stores, with two contiguous streams replacing
interleaved access. It does not change history precision, rounded-square
boundaries, newest-add/oldest-remove order, nonzero counts or zero clearing,
lags/interpolation support, window, cadence, acquisition, or the publication
clock. Deferred8 retains its original pending lengths zero through seven and
flush behavior. It adds no audio output or output queue.

The separate worker063/069 source candidate passed bounded Apple AArch64 exact
state, query, ownership and default compiled-byte checks under contraction
off/fast and RNE/FZ off/on. Its isolated eager-remove body had 72 versus 52
static instructions. That is not the active VoxShift profile3 path: profile3
uses deferred8, whose full flush body had 405 versus 398 static instructions,
with a different load/store/stack balance. Neither observation establishes a
complete callback speedup. The merged enum3 wiring requires fresh source-bound
validation; independent candidate results do not qualify this combined header.

## Interleaved eager TwoSum

```cpp
using InterleavedTwoSum = NeumaierRollingYin<
    RollingYinBackend::neon4TwoSum, RollingYinLagUpdate::eager>;
```

This independent option keeps interleaved lag storage and changes only the
AArch64 paired lag residual to the following written binary64 operations:

```text
total     = high + value
recovered = total - high
error     = (high - (total - recovered)) + (value - recovered)
low       = low + error
high      = total
```

The low component is not renormalized. Scalar seam lanes, energy, normalization,
rounded squares, history and state operations retain their original Neumaier
arithmetic. Mode 2 does not select SoA, and mode 3 does not select TwoSum.
`neon4TwoSum,deferred8` is rejected by a compile-time assertion on every target.
The active VoxShift deferred8 path cannot use this option without a separately
qualified schedule or policy change.

Use RNE with masked floating-point traps, without fast-math or unsafe
reassociation. Local contraction controls remain, and the tracker neither
checks nor changes rounding, trap masks, FPCR/MXCSR or FTZ/DAZ. Worker060's
unconditional eager prototype passed a bounded direct high/low and complete
standalone tracker cohort on Apple AArch64, FZ off/on and contraction off/fast.
The separate public additive065 policy also passed071's API, old-public-member
assembly/symbol/size/alignment, targeted24 tracker and16 lifecycle runs. That is
not a universal transformation, arbitrary-rounding/flag/trap contract,
or qualification of this merged source. Other environments and complete
consumers require their own checks. One fewer arithmetic instruction with
greater dependency depth is not a CPU result.

## Example and qualification

### Explicit separate-storage TwoSum composition

```cpp
using SeparateDeferredTwoSum = NeumaierRollingYin<
    RollingYinBackend::neon4SoATwoSum,
    RollingYinLagUpdate::deferred8,
    RollingYinStartupLagUpdate::deferred8>;
```

The appended request is ordinal 4. Template arity, original ordinals, defaults
and the old eager-only `neon4TwoSum` restriction remain unchanged. Select both
deferred schedules explicitly: choosing backend 4 alone still uses the existing
eager/eager template defaults. The new composition selects the existing SoA
owner and routes all eligible eager, steady replay, startup removal and startup
add-only vector pairs through the existing `addTwoSumPair`; no kernel is copied.

This reuses the same two vectors and data members as ordinary SoA. The source
test asserts equal size/alignment for the selected deferred8/startup8 types;
record the actual `sizeof`/`alignof` on each compiled target before any
performance comparison. A source assertion is not a target measurement.
On AArch64, requested backend 4 reports arithmetic backend 2 plus separate
storage and the two explicit schedule receipts. On other targets it reports
scalar backend 0 and retains separate storage with scalar Neumaier arithmetic.
This receipt describes the selected mechanism, not a claim about instructions
or SIMD execution for every lag.

Scalar seam/frontier lanes, `differenceAtLag`'s local pending replay, energy
and normalization remain ordinary Neumaier. Newest-add/count-increment then
oldest-remove/count-decrement and per-frame zero clearing remain literal.
Pending lengths stay 0–7, readiness and publication clocks stay unchanged,
and no callback-end flush or retained audio ring is introduced. Underflow/FZ
and the scalar-query versus vector-materialization boundary require explicit
qualification. If those queries differ from a selected-policy flush under a
claimed exact environment, retain the changed bits and stop qualification;
do not flush inside the getter, change its contract or weaken the comparison.

The new [example](../../examples/cpp_neumaier_soa_twosum.cpp) reports requested
and actual arithmetic/storage/schedule traits while feeding deterministic
samples in 128-frame groups. It emits no audio or timing result. CMake targets
are `dsp-lab-neumaier-soa-twosum-example` and installed `cpp-neumaier-soa-twosum`.
Run `python -m unittest discover -s tests -p test_runtime_neumaier_soa_twosum.py -v`
for source projection, old-specialization complete traces, strict pending/query,
frontier, quiet/FZ, lifecycle/allocation and example gates. The
[host validation receipt](../validation/neumaier-soa-twosum29-validation.json)
records source-bound Apple arm64 checks. Other targets and complete consumers
remain separate gates; no prospective CPU benefit is established by this
composition or intrinsic counts.

### Existing examples and complete-consumer qualification

[`cpp_neumaier_policies.cpp`](../../examples/cpp_neumaier_policies.cpp) prepares
the two separate optional policies outside its fixed 128-sample loop and feeds
every deterministic diagnostic sample at 44.1 kHz in order. It produces a small
text report, without audio rendering or timing. Build the example from a
matching installed header as C++17:

```sh
c++ -std=c++17 -O2 -ffp-contract=off -I"$(dsp-lab cpp --include-dir)" examples/cpp_neumaier_policies.cpp -o /tmp/dsp-lab-neumaier-policies
/tmp/dsp-lab-neumaier-policies
```

The example can also be built as CMake target `cpp-neumaier-policies` from the
consumer examples project or `dsp-lab-neumaier-policies-example` from the root
project with `DSP_LAB_BUILD_EXAMPLES=ON`. The caller must establish the stated
FP environment before using the AArch64 TwoSum instance. Compile and run the
example against the exact installed header being qualified.

The merged header requires unchanged old scalar/neon4 API/type/layout/object
and output checks; isolated direct arithmetic and complete tracker state,
query, reset/move/prepare-failure and repair checks for each option; and the
complete consumer's quality, quiet tails, automation, stereo, state and response
gates. Keep acceptance thresholds and retained failures. Root separately
qualifies complete 44.1 kHz fixed128 callbacks against 2.902494 ms with headroom,
deadline misses and untrimmed tails. Callback execution, acquisition/model age,
output queue, transformed response and physical delay are separate quantities.
This analysis mechanism makes no admission, default, CPU or latency claim.

See [the common API](../RUNTIME_DSP.md#runtime_pitch_neumaierhpp) for preparation,
units, invalid-input handling, readiness and the remaining real-time contract.

## Method references

The existing scalar magnitude-selected compensation follows A. Neumaier,
“Rundungsfehleranalyse einiger Verfahren zur Summation endlicher Summen,”
*ZAMM* 54 (1974), 39–51,
[DOI:10.1002/zamm.19740540106](https://doi.org/10.1002/zamm.19740540106).
The reused TwoSum helper is the standard error-free addition transform;
see T. Ogita, S. M. Rump and S. Oishi, “Accurate Sum and Dot Product,”
*SIAM Journal on Scientific Computing* 26(6) (2005), 1955–1988,
[DOI:10.1137/030601818](https://doi.org/10.1137/030601818), and its references
to D. E. Knuth, *The Art of Computer Programming*, volume 2, section 4.2.2.

These references explain arithmetic methods under their assumptions. They do
not qualify this rolling composition, FZ behavior, delayed query materialization
or consumer CPU/deadline performance. Existing [rolling-pitch rounding and
measurement contracts](rolling-pitch.md) and the [startup contract](neumaier-startup.md)
continue to apply; the composition introduces no new summation algorithm.

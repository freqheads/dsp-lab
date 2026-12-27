# Explicit heap-staged reader and cache setup

These optional C++17 methods move large **temporary setup banks** to the heap.
They do not change a thread stack, start a worker, add audio buffering, select
a consumer default or change runtime read arithmetic. Existing `prepare`
signatures, zero-allocation sinc setup behavior and stack requirements remain.
Call either setup path while processing/readers/sessions are quiescent.

## Sinc readers

```cpp
bool WindowedSincReader<T,Taps,Phases>::prepareHeapStaged(
    double cutoff, SincPhaseInterpolation interpolation) noexcept;
bool FloatStoredSincReader<T,Taps,Phases,FloatPhases>::prepareHeapStaged(
    double cutoff, SincPhaseInterpolation interpolation) noexcept;
bool PreparedFloatDeltaSincReader<T,Taps,Phases,FloatPhases>::prepareHeapStaged(
    double cutoff, SincPhaseInterpolation interpolation,
    SincFloatDeltaPolicy policy) noexcept;
```

Units/domain, coefficient design/normalization, narrowing, nearest/linear
fallback, precision/rounding policy and successful state are the same as the
corresponding ordinary method. Invalid cutoff/interpolation, or an unsupported
delta policy, returns false before allocating. A failed scratch allocation or
failed design returns false without changing any previous bank/flag. Each
allocation uses nothrow new; the methods retain their no-exception signature.
Both success and failure release scratch before returning. Allocator/new-handler
side effects are setup behavior; no FP-status/trap-timing equivalence is claimed
for allocation.

The strict reader obtains one temporary double bank of
`(Phases+1)*Taps*sizeof(double)` bytes. FloatStored obtains one stage containing
its temporary strict reader and narrowed bank, and its nested strict design
obtains the other temporary bank: two allocations total. The prepared-delta
wrapper uses those same two allocations and its existing inline delta bank.
No persistent pointer/owner or lazy setup is added; object size/alignment,
copy/move behavior, source-history ownership, read policies and latency remain.
Neither sinc reader has stream state or a reset method. Reprepare outside
processing to replace a bank.

## Projected plans and caches

`ChebyshevSincBasisPlan::prepareHeapStaged(reference) noexcept` accepts the same
strict, FloatStored or PreparedFloatDelta reader reference overloads as
`prepare(reference)`. It obtains one temporary full double export bank with
nothrow allocation, then runs the shared literal projection/commit path.
Unprepared/nearest references, failed allocation/export/projection return false
and preserve the complete previous projected plan. An invalid reference can
still incur one staging attempt before its export is refused; zero attempts
are also valid when an unused allocation is elided. The separate
overload taking an already projected plan delegates to the ordinary plan-copy
method and allocates nothing.

```cpp
bool CachedChebyshevHistory<...>::prepareHeapStaged(
    const Histories&, float maximumMagnitude, const Reference&);
bool CachedPower9History<...>::prepareHeapStaged(
    const Histories&, float maximumMagnitude, const Reference&);
```

Each cache projects its input reference through the heap-staged plan method,
then reuses its existing prepared-plan setup path. The float/double bound,
conversion, frame storage, raw-history owner identity, reset/session epoch,
fallback and processing behavior remain on the existing methods.
CachedChebyshev checks the same history/bound/capacity metadata before projecting.
CachedPower9 retains its projection-before-cache-validation order.

The added export-bank allocation returns false on failure. **Existing cache
frame-vector allocation can still throw**; these cache methods are not
`noexcept`. Both false-return and existing allocation-exception transactions
preserve the prior complete cache/stream/session state. New scratch is released
before the existing frame allocation. A projected-plan copy reference needs
no new export bank; cache-frame allocation still follows the ordinary contract.
No history is moved, and the caller must keep each raw owner at its stable
prepared address. Existing reset and processing methods acquire no new
allocation or synchronization.

## Qualification boundary

Existing default preparation remains available, with its existing large-stack
requirement; including this header does not fix an unmodified default caller.
The opt-in path must pass original/default/heap complete coefficient and output
streams under the consumer's actual contraction recipe and contraction off,
invalid/nonfinite and every new allocation-failure transaction, owner/reset/
session checks, processing allocation checks, and a separately controlled
small-stack **setup-only** test. Inline context and compiler changes still
require complete-consumer unfitted checks.

A small-stack preparation success is not a worker-pipeline, callback deadline,
CPU, host-project, device, audio-quality or listening result. Keep failed
attempts and source/build identities. No thread/global stack-size workaround,
placement or worker policy is part of these methods.

[`cpp_heap_staged_setup.cpp`](../../examples/cpp_heap_staged_setup.cpp) is a
complete standalone example using the optional reader and Power9 cache setup.
It keeps owners at stable addresses, checks setup refusal before processing,
and introduces no worker or timing harness. CMake's
`dsp-lab-heap-staged-setup-example` builds it with `DSP_LAB_BUILD_EXAMPLES=ON`.
The Python checks are `test_runtime_heap_staged_setup.py`; CTest adds contract
and controlled setup-stack cases under production/off contraction.

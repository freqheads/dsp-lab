# Optional four-lag replay ordering (C++17)

Header: `<dsp_lab/runtime_pitch_neumaier.hpp>`; namespace: `dsp_lab::runtime`.
This isolated source prototype is based on published DSP Lab
`a565afbbbfeeaeebe193451c12f1a19dc6deb69a`. Candidate package metadata is
`1.2.0.dev30`; no published pin or default is changed by this experiment.

```cpp
using Tracker = dsp_lab::runtime::NeumaierRollingYin<
    dsp_lab::runtime::RollingYinBackend::neon4SoATwoSumInterleaved4,
    dsp_lab::runtime::RollingYinLagUpdate::deferred8,
    dsp_lab::runtime::RollingYinStartupLagUpdate::deferred8>;
```

The appended `RollingYinBackend::neon4SoATwoSumInterleaved4` value is ordinal 5.
It requests `RollingYinReplayOrder::interleaved4` (1). Existing backend values
0–4 retain `RollingYinReplayOrder::serialPairs` (0), their exact original type
names, three-argument template arity and defaults. Unknown backends or backend 5
without both explicit deferred8 schedules fail at instantiation on every target.
This is a compile-time policy; there is no runtime switch, conversion or
mixed-policy state transfer. Rebuild consumers selecting this new distinct type.
The shared backend ordinal is not a consuming plugin's public selector number.

`requestedBackend` is 5 and `compiledBackend()` reports the existing TwoSum
arithmetic backend 2 on AArch64, or scalar backend 0 elsewhere. Storage is
separate. `requestedReplayOrder` is the selected constant. `compiledReplayOrder()` returns
the request on AArch64 and `serialPairs` on other targets, where the original
scalar arithmetic fallback remains. These traits describe routing, rather than
proving emitted instructions or throughput. Existing backend, storage, schedule,
pending bound, `sizeof` and alignment receipts remain separate.

## Work and arithmetic

The original replay advances one two-lag NEON pair through all pending frames,
then advances the next pair. The optional path holds both independent pairs in
registers and advances them together, sharing newest/oldest sample broadcasts.
It retains each lag's original chronological operations: separately rounded
newest square, compensated add, nonzero-count increment, separately rounded
oldest square, compensated removal, nonzero-count decrement, then exact-zero
clearing of both high and low. Add-only startup prefixes omit only the same
unsupported removals as before. The existing TwoSum helper and FMUL rounding
boundary are reused without reassociation, reciprocal approximation or precision
change. Scalar energy, cumulative normalization, current-query replay and
resolver methods are unchanged.

Four-lag execution requires complete contiguous history spans for all pending
frames and all four lags. Ring seams fall back to the original paired routines;
startup frontier lags and remaining pair/scalar tails retain their original
paths. Pending lengths, eight-sample flushes, first readiness, estimate cadence,
history/window/lag geometry and publication clocks are unchanged. No work is
deferred beyond the original publication boundary, and no output/audio queue is
introduced. The caller's frequencies are Hz; windows, lags and cadence count
input samples exactly as in the [rolling contract](rolling-pitch.md).

No members, retained scratch or allocations are added. Preparation, reset,
invalid input, move and transactional failure behavior remain those of the
selected tracker. Prepare/move outside processing and serialize every operation
on an instance. Use stable RNE, masked traps and the qualified FZ policy; the
tracker does not query or alter FP state. Inter-lag instruction and exception
timing can differ inside a flush, so an unmasked-trap/arbitrary-mode or universal
FP status claim is outside the contract.

## Qualification and example

The [runnable example](../../examples/cpp_neumaier_interleave.cpp) prepares once,
feeds deterministic full-rate samples in fixed 128-frame groups and prints
policy/readiness traits. It emits no audio or timing result. With a matching
installed header:

```sh
c++ -std=c++17 -O2 -fno-fast-math -I"$(dsp-lab cpp --include-dir)" examples/cpp_neumaier_interleave.cpp -o /tmp/dsp-lab-neumaier-interleave
/tmp/dsp-lab-neumaier-interleave
```

Run `python -m unittest discover -s tests -p test_runtime_neumaier_interleave.py -v`
and the existing SoA/TwoSum/startup tracker suites. Source projection must restore
the exact published29 header; compiled tests compare against that preimage,
including direct high/low/count state, current queries before materialization,
pending lengths, startup frontiers, wraps, full-rate geometry, quiet/cancellation,
reset/moves/preparation failure and allocation controls. Retain every failed
comparison. Inspect actual ARM code for register spills and code growth before
any complete-consumer or callback claim. The new validation receipt reports
the executed source/compiler/FP scope separately; exact kernel tests alone do
not qualify consumers, hardware deadlines, latency or listening.

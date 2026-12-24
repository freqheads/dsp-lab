# Adaptive limiter runtime building blocks

These optional headers retain the measured research implementation. Consumers own
topology, thresholds and acceptance; no existing runtime defaults change.


# LTI finite-difference variation model 

`makeLtiSecondDifferenceModel(const std::vector<float>& up, const std::vector<float>& down, unsigned factor, std::size_t nativeDelay)` constructs the phase-zero cascade residual against delayed identity. Coefficients must be finite and nonempty; factor is positive, sizes must fit size_t and available memory, delay is inside computed response support. Configuration allocates and can throw for invalid arguments or allocation failure; do it outside real-time processing. The model fields are read-only to callers after construction.

`LtiSecondDifferenceModel::errorBound(const VariationSummary&) const` evaluates nonnegative DC, first-difference, second-difference and Float triangle terms, in input linear amplitude units. `allows(summary, relativeBudget, absoluteBudget)` requires finite nonnegative summary/budgets and a bound below both absoluteBudget and relativeBudget*peak. Callers own their policy budgets and full-consumer acceptance. The formula follows the finite discrete Taylor expansion; Double coefficient arithmetic is not outward-rounded interval proof, and the Float allowance does not prove arbitrary vendor/state/nonlinear/gain code. No algorithmic signal delay.

`VariationAccumulator<Channels>::push(std::array<double,Channels>)` owns previous samples and the maximum magnitudes/differences over a scanned finite sequence. The first two points initialize derivative context. Nonfinite input makes its summary invalid until reset. `value()` returns the summary; reset clears context. No allocation.

`VariationWindow<Channels,Window>::push(...)` owns three fixed-size rolling maxima and two previous frames per channel. Both template dimensions are positive. Reset means known zero prehistory. Nonfinite input resets maxima and invalidates the next Window finite observations. Ownership is per instance with no concurrent mutation; no allocation, exceptions or signal latency in push/reset.

Consumers must provide every observation in chronological order, including any externally certified spans, and sufficient older support for their complete FIR before using bounds. Cast/interpolation/gain/nonlinearity/latency and arithmetic policy remain explicit consumer responsibilities. This is an experimental numerical mechanism, not a hearing threshold, generic vendor equivalence certificate or CPU claim. Runnable bounded model and negative-control example: examples/runtime_lti_variation_guard.cpp.


`allows` additionally accepts `referenceFloor=0` in input-amplitude units. It must be finite and nonnegative; the relative comparison becomes bound≤relativeBudget*max(summary.peak,referenceFloor). Default0 preserves earlier behavior. This optional absolute-reference mechanism requires explicit consumer policy/acceptance; it is not a hearing threshold.


# Lived unsafe extrema proposal

`LivedUnsafeExtrema<A,B,N>::push(a,b,witness,finite)` returns either caller-proven negative classification or current trailing maximum/minimum. Inputs are ordered magnitude/knee values; caller owns arithmetic and policy. The component allocates no memory, owns its N-entry chronology, and has zero audio latency. Reset clears chronology and counters. Counter values count paired queue pushes, not cycles. Unsigned observation clocks require reset before wraparound.

A witness may only be supplied if one observation proves the caller's predicate false for every future window containing it. For the Fatstack policy `maxPeak * bound < min(1,minKnee) * .98`, finite `peak * bound >= min(1,knee) * .98` suffices with nonnegative finite bound. Window maximum cannot decrease below that peak and window minimum cannot exceed that knee while the observation remains. The witness lasts through observation t+N-1, independent of later knee automation. Nonfinite input cancels witness elision, reconstructs the prior finite history, and uses sequential queues until N finite observations have passed. MonotonicWindow's public finite-only contract means empirical nonfinite agreement is bounded evidence, not a new universal shared guarantee.

`appendCertified(a,b)` records an externally certified finite observation, returning false unless N preceding sequential observations are finite. It never classifies or advances a consumer's audio cursor. The caller must independently prove the classification and update all policy counters/hold eligibility. Complete-ring storage remains current even if consumer history trails by up to64 observations, including an established certified-linear permit path. A future unsafe observation sees every pending predecessor. No reconstruction uses committed plugin history. Failure to append certified samples would make later reconstruction stale; this is a required integration contract.

The probe exercises stereo magnitudes, fast unsafe/quiet alternation, moving low knees, signed zero, nonpositive knees, nonfinite observations,81-frame witness expiry and a steady quiet certificate. Shared source must be compiled from this selected DSP Lab pin. No plugin topology or production API/pin is changed. Full consumer integration, startup/reset/automation audio, binary package closure, CPU and ARM runtime remain unqualified.


# Exact-plan contiguous signal-history copy 

`CmsisFirF32::signalPlanCompatibleWith(other) const noexcept` compares live configure-time exact-interned identities. Worker008's immutable plan rules, failed-configuration invalidation, configure-time registry/allocations and unconfigured fail-closed contract remain. No coefficients are scanned and no lock/allocation occurs in these audio calls.

`copySignalHistoryFrom(other) noexcept` returns false without copying for incompatible or unconfigured kernels. For the qualified native scalar/NEON CMSIS layout it copies exactly `numTaps-1` Float words from the persistent history prefix, preserving all bits and source order; scratch is not copied or compared. Input/output sample processing, coefficients, latency, reset and signal histories remain unchanged. MVE uses the original complete-state copy instead because its alternate prefix layout is not qualified. Concurrent mutation/processing of either object is forbidden; caller owns lifecycle and setup success.

Polyphase's same-named methods first validate every phase, then copy histories. They require a Kernel implementing these explicit methods and otherwise instantiate no new requirement on other kernel users. Self-copy is supported. Phases retain independent state; no stereo summing or arithmetic regrouping. Scratch is rewritten by each kernel before it is read by subsequent calls under the declared CMSIS implementation/version; this is not a promise for arbitrary future vendor backends.

Example: prepare equal left/right FIR or Polyphase plans; after a channel's identical input history has been proven from reset, require right.signalPlanCompatibleWith(left) and right.copySignalHistoryFrom(left) before skipping right's duplicate processing. The Fatstack adapter validates both up/down plans before copies, and invalidates mono sharing permanently on divergent Float input words, including signed zero.

This differs from worker019's dirty-run proposal: it copies the entire live prefix contiguously, with no per-word scan or diagnostic counters. It also composes worker008's identity to avoid runtime coefficient comparisons. Source evidence for the retained actual native CMSIS object prefix is archived in agent019/SOURCE-PROOF.json. Complete native consumer qualification follows a separately frozen plan. ARM execution, allocation-fault paths, future vendor layouts, CPU savings, fidelity over1x and listening remain separate gates.


# PlanarOutputView proposal

`PlanarOutputView<Sample, Channels>` is a nonowning prepared planar destination. `bind(Sample*const*, size_t frames)` returns false and clears the view for null outer pointer, any null channel or zero frames. Otherwise it copies channel pointers and capacity; caller retains all channels until clear/rebind/destruction and guarantees each channel has the declared writable frame capacity. Channels must not overlap unless the caller explicitly owns the resulting write ordering. `channel(c)` requires c < Channels and valid(); frame indices must be below capacity(). No bounds checks occur in the audio loop.

No allocations, sample arithmetic, conversion, normalization or latency. `clear()` resets pointers/capacity; no pointed-to samples are changed. No ownership transfer or implicit reset of samples; no exceptions. The Fatstack adapter binds only ceiling0 after begin(), writes identical history-derived values after the core has finished each observed chunk, and suppresses the redundant copy(). Future core chunks write disjoint ranges. For other ceilings it clears the view.

Apply proposal.patch to a selected DSP Lab pin, include runtime_planar_output_view.hpp. Example: `float l[64],r[64]; float* p[2]={l,r}; PlanarOutputView<float,2> v; if(v.bind(p,64))v.channel(0)[0]=0; v.clear();`. The caller must establish stream lifetime and capacity; no concurrent rebinding or writes.


## Float FIR and clipping helpers

`FirF32::configure(coefficients, maximum, stride=1)` and
`PolyphaseFirF32<Kernel>::configure(coefficients, factor, maximum)` allocate
owned state off the audio thread. Coefficients are newest-first. FIR process
consumes the entire input and emits phase-zero outputs at the explicit stride;
polyphase process emits interleaved phases. Dimensions are checked at setup.
`process` rejects invalid pointers/counts with false; callers must check their
setup and bounds. Buffers must be disjoint for polyphase. Reset clears histories;
reserve may allocate. FIR group delay follows the supplied taps, not a hidden
compensator. No concurrent mutation is supported. CMSIS and scalar accumulation
order can differ: cross-backend sample equality is not promised.

`CubicTanhLut<Intervals, Clamp>`, `HermiteTanhBlock<Intervals>` and
`softClipWithTanh` provide optional approximate nonlinear evaluation with caller
selected interval counts and knees. These are approximations, not arithmetic
replacements for existing consumers without fresh qualification. Their tables
are constructed outside processing; the process methods allocate no memory and
add no signal delay. Preserve the header's finite-domain/endpoint handling and
validate whole-consumer error. The Fatstack integration uses the frozen 512
interval configuration. MVE history layout is not qualified by that integration.

`dsp_lab.cmsis.compile_f32` has the same explicit source, target flags, NEON,
loop-unroll and immutable-revision contract as `compile_f64`.
`compile_fir(..., sample_type='f32'|'f64')` selects precision explicitly. Both
return required defines/include paths and compiled object hashes; neither fetches,
installs nor changes CMSIS. Setups and coefficients are not plugin-specific.
Temporary output ownership and cleanup remain with the caller.

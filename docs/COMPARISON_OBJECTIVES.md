# Define the comparison before interpreting measurements

Record the question, reference and candidate revisions, exact physical controls,
source inputs, sample rate, block geometry, warmup/reset/event schedule and
latency policy. Keep raw input/output hashes and absolute levels. Functional
correctness, reference fidelity, listening acceptance and hardware qualification
are separate objectives. A metric does not select an acceptance threshold.

The consuming project owns fixture profiles, source/component assumptions,
controls, expected behavior and acceptance decisions. DSP Lab supplies explicit
measurement and capture mechanisms. Preserve historical metric behavior and
record any new analysis independently; do not silently replace an old score.

Raw waveform comparisons use the caller's explicit offset and no gain or timing
fit. Correlation alignment is a separate opt-in operation. Report host latency
and any independently measured residual latency separately. Never normalize or
align away the behavior under investigation.

For phase evolution, identify the component and justify its frequency bound,
channel, window and hop. A spectral peak need not be a fundamental. The shared
phase projection does not isolate a band or establish stationarity. Constant
phase offsets may be acceptable to a functional objective while phase drift,
resets or a changed response to an event remain material. Preserve raw phases
and principal increments instead of making a reset detector from a single
aliased phase observation. Even a declared safe hop requires the actual signal
to obey that declaration; interference and phase jumps can violate it.

Silence, weak/undefined components, clipping, regressions and incomplete windows
belong in the evidence. Record thresholds only when the study defines them;
synthetic numerical tests of an estimator are not sonic-fidelity thresholds.

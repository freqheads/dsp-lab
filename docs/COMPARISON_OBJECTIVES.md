# Define and preserve comparison objectives

A comparison needs a concrete question before choosing fixtures, metrics or
thresholds. DSP Lab shares infrastructure; the plugin repository records the
target behavior and decides what constitutes a pass.

## Record the objective

In the plugin's comparison guide or case manifest, identify:

- The question and reference: plugin/version/format or hardware/firmware,
  candidate source/build, and the behavior being investigated.
- Control policy: exact names, units, settings/readback, routing, presets and
  automation. Same knob positions do not guarantee the same transfer function.
- Inputs: synthetic probes and representative real material, channel layout,
  levels, source hashes, explicit resampling/trimming, random seeds and profiles.
- Host timing: rates, blocks, fresh/reset/reused instances, warmup/preroll/tail,
  reported latency, independently measured delay and compensation policy.
- Measurements and acceptance: named metrics, tolerances chosen for the
  question, what remains exploratory, and which tests require listening or
  physical hardware. Preserve failed cases and explain exclusions.

Examples of useful objectives include transparent dry/bypass reconstruction,
pitch/formant accuracy, nonlinear harmonics, envelope response, spectral-band
behavior, stereo independence, automation transitions, preset/state continuity,
silence release, CPU/latency limits and UI-to-native binding correctness. A browser
preview comparison is a separate objective from audio or hardware equivalence.

## Separate types of evidence

Functional correctness, similarity to a reference, listening acceptance, build
success and hardware qualification are distinct. A finite output, a small
spectral error, a screenshot, or a host-double test cannot substitute for the
others. Label baselines as measurements when no fidelity threshold is defined.
Do not invent a universal sonic-equivalence or pixel-error threshold.

Keep raw/unfitted results. If an exploratory method fits delay, gain, polarity,
windowing or level, record it as a separate result and retain the unfitted
comparison. A host's latency field may differ from residual delay in returned
audio. Never silently trim failures, discard startup/tails, normalize one
processor, change fixture/RNG conventions, or tune acceptance thresholds to make
the latest candidate pass.

## Reproducibility and ownership

Use fresh output directories and preserve binary/input/asset/source hashes,
the full DSP Lab pin, environment/tool versions, settings and readback. Keep
large recordings and proprietary binaries local; commit scalar reports and
provenance. Disposable audio belongs in `audio_workspace()` or `dsp-lab run`.

Infrastructure belongs in DSP Lab: signal/metric primitives, capture and host
transport, scheduling, temporary storage, inspection, browser interactions,
screenshots and report machinery. Fixture profiles, calibration, native ABI
semantics, firmware/device startup, selectors, target thresholds and conclusions
belong to the consuming plugin. Preserve existing sample bytes and metrics when
moving mechanisms; version intentional changes rather than rewriting history.

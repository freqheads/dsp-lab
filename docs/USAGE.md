# Use DSP Lab

For interactive external analysis tools on POSIX, use the [PTY transport and strict register parser](api/terminal.md). The synthetic `examples/terminal_registers.py` runs without a vendor runtime. Tool readiness, device selection, fixture readback and interpretation remain explicit consumer responsibilities.

For plugin preview pages, use `dsp-lab browser-check TARGET --output NEW_DIR`.
Add `--checks plugin-owned-checks.mjs` for control/preset assertions. See the
[browser guide](BROWSER_CHECKS.md) and [API reference](api/browser.md). Before
choosing audio or visual acceptance metrics, record the
[comparison objective](COMPARISON_OBJECTIVES.md).

Run `dsp-lab --help` or `dsp-lab COMMAND --help` for all flags. Every command is
also available as `python -m dsp_lab COMMAND`.

## Generate deterministic input

```sh
dsp-lab signal tone work/input/tone.wav --sample-rate 48000 --frequency 1000 --level-db -12
dsp-lab signal noise work/input/noise.wav --sample-rate 44100 --level-db -18 --seed 42
dsp-lab signal impulse work/input/impulse.wav --seconds 1
dsp-lab signal sweep work/input/sweep.wav --frequency 20 --end-frequency 20000
```

The CLI generates stereo float32 audio with explicit rate, duration, level,
frequency and seed. Default duration is three seconds and default rate is
48 kHz. Exports are explicit and can replace the requested file; use a fresh
location when preserving an experiment.

Shared `dsp_lab.signals` functions implement time axes, tones, noise, logarithmic
sweeps, fades, level windows and stereo assembly. Plugin-specific named probe
suites, random-draw recipes, thresholds, and regression tests stay in each
plugin repository and compose those shared functions. There are no plugin
profiles built into DSP Lab.

For a stationary fundamental-frequency measurement, use
`dsp_lab.pitch.yin_f0(audio, sample_rate, fmin=30, fmax=2200)`. Its full-rate
search takes no expected note and returns the complete difference curves,
every below-threshold period candidate, RMS and periodicity evidence. Define
the region, frequency bounds, floor and acceptance in your experiment. Strong
harmonics can still cause octave errors; read the [pitch API](api/pitch.md)
before interpreting confidence as pitch accuracy.

## Render and capture

For a VST3/AU effect, install `analysis,host` and create a JSON object with exact
host parameter names and values. Enum strings can contain significant spaces.

```sh
dsp-lab capture-effect /absolute/path/Effect.vst3 work/input/noise.wav \
  --settings settings.json --plugin-name 'Component name' \
  --sample-rate 48000 --block 128 --output work/reference-001
```

Omit `--plugin-name` for a single-component bundle. Default block size is 512.
The input must be finite stereo float32 at the requested sample rate. Parameter
readback is checked (default absolute numeric tolerance `1e-6`, explicitly
configurable with `--parameter-atol`); a rounded host display may require a plugin-specific raw
parameter adapter. Capture does not infer units, convert parameter scales,
normalize output, or silently warm up a plugin.

By default, the host resets the plugin and compensates its reported latency in
the returned audio. `--no-reset` requests raw timing via Pedalboard's
`reset=False` behavior. Record and validate the residual delay with your probe;
reported latency is not automatically an additional offset to subtract.
The manifest records both settings. Use the repository's instrument adapter
for MIDI input or firmware boot; `capture-effect` rejects instruments.

A successful run writes `output.wav` and `manifest.json`. Failures write
`failure.json` and return a nonzero exit status. An output directory must be new;
partial runs are kept for diagnosis. Manifests record every file hash in a plugin
bundle, not just the wrapper directory name. Captured audio remains local.

## Compare audio

```sh
dsp-lab compare reference.wav candidate.wav --output comparison.json
dsp-lab compare float-reference.wav float-candidate.wav \
  --format float32 --sample-rate 44100 --output comparison.json
```

The default reader accepts stereo integer PCM WAV at 16, 24, or 32 bits. It
rejects empty/truncated data. The float reader requires finite stereo float32
at the selected rate. Files must have the same sample rate and frame count;
resampling and duration selection are explicit preparation steps.

The report includes per-channel DC, peak/RMS, clipping/silence indicators,
residual, SNR, correlation, level difference, 10 ms envelope error, and
channelwise windowed spectral magnitude error. The generic comparison uses a clipping threshold of `1 - 2^-15`; a consumer
can select its own acceptance criteria from the measured results.
Undefined correlation/SNR for silence is JSON `null`. At least 1024 overlapping
frames are required. Metrics do not constitute a compatibility verdict.

Use `--offset-frames N` only for a measured uncompensated delay. A positive
value means the candidate arrives later; comparison trims its start and the
reference's end. Default offset is zero. No gain/polarity fit or automatic
alignment is applied. A consumer may explicitly choose shared correlation alignment or harmonic
analysis instead; those operations are separate from the default explicit-offset
comparison.

For absolute band-level thresholds, use
[`dsp_lab.spectral.band_power_dbfs`](api/spectral.md) (also available in
`metrics`). It reports window-weighted RMS dBFS separately for each frame,
band and channel, with zero/floor flags and exact frame support. Supply Hz
band pairs, NFFT and hop; defaults are periodic Hann and complete frames only,
with no padding or peak normalization. This new normalization leaves historical
`metrics.band_energy_db` values and archived comparisons unchanged.

## Run a test without retaining audio

```sh
dsp-lab run -- /absolute/path/to/test --output '{audio_dir}/probe.wav'
dsp-lab check-no-audio --repo /absolute/path/to/plugin-checkout
```

`run` sets an owned temporary working directory and `TMPDIR`, `TMP`, `TEMP`,
`TEST_AUDIO_DIR`, replacing `{audio_dir}` in command arguments. Use absolute
paths for executables, presets, inputs, and reports that must survive cleanup.
The child exit code is propagated. Scratch files are removed on normal exit,
error, and graceful SIGTERM. SIGKILL or a machine crash cannot run cleanup.
`check-no-audio` reads the Git index, including staged content with misleading
extensions, so later working-tree changes cannot hide an indexed WAV.

## Inspect a binary or capture debugger output

```sh
dsp-lab inspect /absolute/path/to/plugin-executable --output symbols.json
dsp-lab inspect /absolute/path/to/plugin-executable --mode disassemble \
  --tool /absolute/path/to/llvm-objdump --output disassembly.json
```

Pass the executable inside a `.vst3` bundle, not the bundle directory.
The JSON records the command, executable hash, output, and DSP Lab version.
Architecture-specific addresses and interpretation belong in plugin research.
For interactive debugging, launch your usual debugger against the plugin's
host/renderer. For a batch debugger, `dsp-lab run -- /absolute/path/to/debugger ...`
provides disposable scratch storage; direct logs to an absolute report path.
DSP Lab does not attach automatically to processes or prescribe target addresses.

## Use shared functions in an experiment

```python
from pathlib import Path
from dsp_lab.campaign import completed_cases
from dsp_lab.provenance import sha256, toolchain, write_json
from dsp_lab.workspace import audio_workspace

# run_case is your plugin adapter: it owns settings, startup, and validation.
def run_case(case):
    with audio_workspace() as scratch:
        # Render with absolute inputs/executable paths into scratch here.
        return {"id": case["id"], "status": "planned"}

for row in completed_cases(run_case, [{"id": "probe-001"}], jobs=2):
    write_json(Path("reports") / (row["id"] + ".json"),
               {"dsp_lab": toolchain(), **row})
```

`completed_cases` bounds concurrency and yields completed results; the caller
owns unique case IDs, case directories, failure records, and aggregate reports.
Exceptions propagate. It does not retry, resume, or cache work implicitly.
`write_json` replaces reports atomically and rejects NaN/infinity. `sha256`
streams file bytes. Native stdin/stdout renderers can use
`dsp_lab.hosts.render_float32(command, stereo_frames)` for length/finite checks;
command arguments and control/calibration encoding remain in the adapter.

## Compose measurements without moving plugin policy

`dsp_lab.metrics` supplies `rms`, `db`, `aligned_by_correlation`,
`harmonic_levels`, `harmonic_trajectory_projection`, and `band_energy_db`. Callers supply the desired numeric dtype,
maximum lag, harmonic analysis region/count, spectral band edges, FFT/overlap,
and energy floor. Plugin adapters keep their named report fields, thresholds,
reference recipes and expected results locally. For MIDI, `encode_event` requires
an explicit `bend_range_semitones`; the consumer owns that mapping policy.

For known nonstationary synthetic sources, `harmonic_trajectory_projection`
accepts an independent per-frame phase in cycles, explicit harmonic indices and
a finite region/window. It retains complex/magnitude/power projections and
support/conditioning/leakage diagnostics. See the runnable
[harmonic source example](api/harmonics.md#supplied-phase-trajectories-for-nonstationary-sources).
An expected-band projection does not establish independent F0, voicing, sonic
or latency correctness; it never supplies an expected F0 to a renderer.

## Reuse the APIs, firmware tools and C++ helpers

Use the [API task map and reference](API.md) before writing custom infrastructure.
The [examples](../examples/README.md) are runnable end-to-end workflows.
`dsp-lab firmware --help` covers generic word decoding, bounded chunk inspection
and pluggable disassembly; [FIRMWARE.md](FIRMWARE.md) documents their formats.
`dsp-lab cpp --include-dir` and `--cmake-dir` locate the optional native API.

## Reuse build-time animation pixels

Install the `images` extra and use `dsp_lab.images.factor_opaque_frames` with
equal-size opaque Pillow RGBA frames and an explicit `max_output_pixels` budget.
The result owns a detached base, shared transparent patches and inclusive frame
ranges. `reconstruct_frame` restores each original frame exactly. Keep export
formats and renderer/control integration in the consuming project. The helper
does no file I/O, resizing, frame removal or lossy conversion. See the
[pixel and ownership contract](api/images.md), or run the synthetic example:

```sh
python examples/image_frames.py
```

For compiled FIR/oversampling experiments, see the [optional FIR/CMSIS API](api/cmsis_fir.md), including strict-FP source builds and the non-real-time timing helper. The consumer owns its coefficients, workload and acceptance criteria.

See [diagnostic runtime profiling](RUNTIME_PROFILE.md) for callback/worker CPU,
bounded JSON reports and read-only exported-ZIP collection. Diagnostic clocks
include overhead and require separate target-device qualification.

For explicit LPC coefficient conditioning, include the optional
`<dsp_lab/runtime_lpc_conditioning.hpp>` header and call
`expandLpcBandwidth(source, dimensionlessScale, output)` at a model-update
boundary. It preserves original fit-error metadata and supports in-place use
without allocating or buffering audio. See the [API and runnable C++
example](api/lpc-conditioning.md) for bounds and numerical limits; conditioning
alone does not establish stable, bounded or sonically acceptable consumer output.

For a uniformly sampled scalar curve, include the optional
`<dsp_lab/runtime_spline.hpp>` and prepare a bounded
`UniformNaturalCubicSpline<Capacity>` with explicit knots, origin and spacing.
Value and derivative queries allocate nothing and reject extrapolation. Setup
failure invalidates that instance; prepare an inactive instance when retaining
a published model matters. The [API and C++ example](api/spline.md) specify
natural boundaries, overshoot and numerical limits. The caller supplies all
signal and model-update policies.

For exact caller-supplied supports and independent channel reports, use [`quality.windowed_residual_metrics`](api/quality.md). It promotes both signals before subtraction and reports unfitted residual RMS/NRMS, peak/frame, raw levels/DC and right-frame-owned residual differences without choosing windows or acceptance thresholds.


### Optional derived FIR history cache

`examples/cpp_cached_chebyshev_history.cpp` demonstrates preparing a cached
fractional-delay FIR basis from an existing public reader's full double bank,
writing only the existing certified raw owners, and completing an original
all-channel fallback after a cache miss. Include
`<dsp_lab/runtime_cached_chebyshev_history.hpp>` explicitly and select precision
and backend in the cache type. The ordinary runtime umbrella/default calls do
not select this approximate path. See [the runtime API](RUNTIME_DSP.md#cached-chebyshev-fir-history-and-coordinate-policy-views)
for setup stack/allocation, normal-domain, ownership, reset, coordinate-view
lifetime and floating-environment rules. Qualify the complete consumer's quality,
latency and target callback budget before adopting it.


### Optional paired real transforms

`<dsp_lab/runtime_paired_real_fft.hpp>` provides `PairedRealFFT<Capacity,T>` with explicit prepared plan, caller-owned workspace, sizes, numerical range ratio and inverse coefficient scale. It uses one complex transform for two real channels, with transactional output and exact-zero channel handling. This transform count does not establish CPU savings. Read the numerical/ownership contract in [runtime DSP](RUNTIME_DSP.md#optional-two-real-transform-composition); build `examples/cpp_paired_real_fft.cpp` with the shared include path or CMake's `DSP_LAB_BUILD_EXAMPLES`.


### Batched reads from unchanged cached histories

`CachedChebyshevHistory::beginReadSession` can amortize owner/configuration checks across a caller-staged batch. Each query is tentative; validate the full scope before publishing any result, and recompute the whole original batch if validation fails. See [runtime sessions](RUNTIME_DSP.md#cached-history-read-sessions) and the complete `examples/cpp_cached_read_session.cpp`. This adds no queue or automatic CPU guarantee.


### Prepared normal-domain binary scaling

`<dsp_lab/runtime_binary_scale_product.hpp>` provides `PreparedBinaryScaleProduct<float/double>` for explicit positive-normal `period`, power-of-two divisor and bounded integer indices. Prepare once, then query rounded products and add any offset separately. Failed setup retains old state; callers own the complete fallback for new unsupported parameters. Read [the arithmetic contract](RUNTIME_DSP.md#normal-domain-prepared-binary-scale-products) and run `examples/cpp_binary_scale_product.cpp`; reduced division counts are not a CPU measurement.


Optional fixed-capacity producer-certified periodic float tables can share
coordinate/weight work across channels. See `CertifiedFloatPeriodicTable` in
[RUNTIME_DSP.md](RUNTIME_DSP.md) and `examples/cpp_certified_periodic.cpp`.
Use complete original per-channel mixed fallbacks for ineligible data.

## Local acquisition inputs

Use [qualified local paths and completed tar APIs](api/local_inputs.md) for explicit
filesystem/symlink policy and bounded selected extraction. Consumers retain
receipt schemas, namespaces and acceptance policy. See the synthetic
[example](../examples/local_inputs.py); no plugin or network is needed.

The fixed-point runtime also provides the five-product second-order section
`fixedSecondOrder24Q22`, with separate input/output histories and explicit reset.
See [its signed24/Q22 contract](RUNTIME_DSP.md#fixed-second-order-signed24q22-recurrence)
and the runnable `examples/cpp_runtime_fixed_filters.cpp`. It ships in the same
header and requires no extra dependency or build option.

For native fixed-point arithmetic with only live shift conditions available,
`shiftLeftDsp56300AccumulatorVariable56` returns the raw result and N/V from an
explicit raw24 control word. See the [runtime contract](RUNTIME_DSP.md#pure-variable-left-shift-and-conditions)
and accumulator C++ example; the optional architecture runner qualifies all64
counts separately from complete consumer or hardware behavior.


When only an arithmetic-right-shift result is live, use
`shiftRightDsp56300AccumulatorVariable56(raw56, raw24Control)` from the same C++
header. It handles all64 low6 counts and negative-floor sign filling without a
complete caller status word. See the [argument, mode and failure contract](RUNTIME_DSP.md#pure-variable-arithmetic-right-shift)
and the existing accumulator example. CPU-mode and consumer-sequence validation
remain the caller's responsibility.

For native analysis of complete processor stack snapshots, the
[explicit DSP56300 stack API](RUNTIME_DSP.md#explicit-dsp56300-stack-snapshots)
operates on caller-supplied packed SSH/SSL slots, numerical SP/SC and actual
current SR. It distinguishes raw SSH writes from call-pair writes and provides
checked failure without mutation. `examples/cpp_runtime_stack.cpp` is a synthetic
integration; device entry/context and firmware-specific acceptance stay in the
consumer.

For native raw56 rounding with an actual full status word, use
[the accumulator-rounding API](RUNTIME_DSP.md#raw56-accumulator-rounding-with-actual-status).
Both rounding modes and three scaling modes are explicit in the supplied SR;
returned values retain 56-bit width and actual flags. The synthetic C++ example
requires no firmware, host, audio or Python runtime.

For an ordinary raw24 data-word bit set with an actual full status snapshot,
use `setDsp56300Word24Bit`. The previous data bit supplies C; all other status
bits remain unchanged. See the [runtime contract](RUNTIME_DSP.md#raw24-data-word-bit-set-with-actual-status)
and `examples/cpp_runtime_word_bits.cpp`. SR destinations, memory transactions
and processor execution remain separate caller responsibilities.

For offline literal-output audits, [terminal literal provenance](api/terminal_literals.md)
provides explicit presentation normalization, raw character offsets and ordered
anchored matches inside a caller-selected command span. The caller retains raw
captures and owns span selection and acceptance; no terminal behavior or output
values are inferred. See `examples/terminal_literals.py`.


The checked middle24 rotate-through-C/complement and raw24 bit-change APIs
are documented in [the runtime contract](RUNTIME_DSP.md#middle-word-rotate-and-complement-raw24-bit-change).
See `examples/cpp_runtime_seed_bit_ops.cpp` and the CMake
`dsp-lab-runtime-seed-bit-ops-example` target; native contracts run via
`python -m unittest discover -s tests -p test_runtime_seed_bit_ops.py -v`.
These operations use explicit current status and do not infer parallel bus effects.

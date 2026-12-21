# Use DSP Lab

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
`harmonic_levels`, and `band_energy_db`. Callers supply the desired numeric dtype,
maximum lag, harmonic analysis region/count, spectral band edges, FFT/overlap,
and energy floor. Plugin adapters keep their named report fields, thresholds,
reference recipes and expected results locally. For MIDI, `encode_event` requires
an explicit `bend_range_semitones`; the consumer owns that mapping policy.

## Measure frequency without matching random starts

Use `metrics.spectral_peak` for the strongest frequency in a justified band,
and `spectral_peak_track` to measure it in complete sliding windows:

```python
from dsp_lab.metrics import spectral_peak, spectral_peak_track

peak = spectral_peak(audio, 48000, 420, 460, channel=0)
track = spectral_peak_track(audio, 48000, 420, 460,
                            window_frames=24000, hop_frames=12000)
```

Both return frequency measurements without altering, aligning or normalizing
audio. Choose the band from the declared experiment, not from whichever band
makes two signals agree. A peak is not automatically the fundamental: missing
fundamentals, stronger harmonics, grain sidebands and spectral leakage require
separate interpretation. Silence returns `None`; a peak on a search boundary
is flagged. Zero padding refines interpolation but does not add observations.
Use raw audio, level/harmonic/band measurements and event timing alongside this
diagnostic. Constant starting-phase differences and growing pitch/drift errors
are different questions; these functions do not declare audible equivalence.

For a separately established stationary fundamental, `metrics.harmonic_profile`
also reports absolute harmonic levels/phases and `phi_h - h*phi_1` wrapped to
one turn. This describes harmonic phase relationships independently of a
constant time origin, without shifting audio or fitting two signals together.
It can expose waveform-shape changes hidden by magnitude-only comparisons.
Weak harmonics/fundamentals have undefined phase fields. Grain sidebands and
drifting/inharmonic signals need separate analysis; a dominant spectral peak
alone does not justify calling this a waveform signature.

## Measure phase evolution without aligning audio

For an independently established, sufficiently isolated component, select a
fixed carrier, declared component-frequency band, channel, region and window:

```python
from dsp_lab.metrics import phase_evolution

result = phase_evolution(audio, 48000, carrier_hz=440,
                         band_hz=(430, 450), window_frames=4096,
                         hop_frames=256, channel=0, window='hann',
                         amplitude_floor=1e-6, start_frame=0,
                         stop_frame=len(audio))
```

Each complete window returns raw `phase_radians` at its sample center,
carrier-relative `residual_phase_radians`, the projection amplitude and the
adjacent principal `residual_phase_increment_radians`. A constant phase offset
does not change an isolated component's increments. Detune or drift accumulates
phase; a reset also changes an increment. This measurement does not classify
which mechanism occurred. It does not shift, resample, normalize, correct or
fit audio. A grain/formant dominant peak is not automatically a fundamental.

`band_hz` declares a bound; it does **not** filter the input. Resolve interference
and choose a suitable projection window before interpreting phase. The window's
frequency response attenuates off-carrier energy; an above-floor projection
alone does not prove isolation or stationarity. Below-floor windows retain their
amplitudes and have `None` phases and rates; gaps start a new phase segment.
Incomplete tails are explicitly counted and never padded or interpolated.

The hop permits residual phase-rate ambiguity at multiples of
`sample_rate/hop_frames`. `phase_rate_hz` and `period_frames` are supplied only
when the declared band is strictly within carrier plus/minus half that spacing
and the observed principal rate lies inside the declared band. Otherwise the
conditional values are `None`, with the raw principal diagnostic retained.
These values describe the interval-average phase advance, including any jump;
they are not instantaneous frequency. Accumulated principal increments are not
a uniquely unwrapped physical phase, and an actual out-of-band component can
still alias into the declared interval. Keep raw phases, ambiguity metadata and
the [comparison objective](COMPARISON_OBJECTIVES.md) with the result; the API
does not decide a numerical fidelity threshold.

## Reuse the APIs, firmware tools and C++ helpers

Use the [API task map and reference](API.md) before writing custom infrastructure.
The [examples](../examples/README.md) are runnable end-to-end workflows.
`dsp-lab firmware --help` covers generic word decoding, bounded chunk inspection
and pluggable disassembly; [FIRMWARE.md](FIRMWARE.md) documents their formats.
`dsp-lab cpp --include-dir` and `--cmake-dir` locate the optional native API.

For an embedding application that already links compatible `dsp56kEmu`, the
optional [bounded capture API](CPP.md#optional-bounded-dsp56300-capture) records
chosen register/memory values and caller-owned external scalar context at
debugger callbacks. External samplers are explicitly `noexcept`, preallocated
and opt-in; no sampler means unchanged legacy JSON. The caller owns units,
epochs, synchronization and safe stop/detach/unload order. A sampled counter is
not an automatically proven source-to-output timestamp. Device boot, capture
sites and qualification against untouched audio remain with the consumer.

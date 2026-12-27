# DSP Lab API guide

For hash-verified reuse of retained reference captures, see the
[archive validation API](api/archive.md). Capture controls and reset/timing
expectations stay with the experiment; the shared helper verifies their declared
policy and the input, output and plugin bytes without loading a plugin.

DSP Lab is a general audio and firmware-analysis toolkit. No FreqHeads plugin,
MPC SDK, commercial plugin, firmware image, or organization-specific setup is
needed to use its public APIs. Start with this guide before writing new host,
binary-reader, comparison, or experiment infrastructure.

- [Complete generated Python reference](reference.md): signatures, class methods, docstrings.
- [Machine-readable API index](api-index.json): the same public symbols for agents/tools.
- [Runnable examples](../examples/README.md): audio, firmware, chip backends and C++.
- [Firmware and backend guide](FIRMWARE.md): format choices and architecture extensions.
- [C++ API/build guide](CPP.md): headers, CMake and optional decoder driver.
- [Scalar UI widgets](UI_SCALAR_WIDGETS.md): meter-cap and ColourBar reference rectangles.
- [Generic line/fill geometry](UI_PLOTTER.md): compatibility helper, not an MPC scalar Plotter model.
- [Spectrum display smoothing](UI_SPECTRUM.md): stateless adjacent-value kernels with explicit edges.
- [Worker-owned real-time resources](RT_RESOURCE.md): bounded leases and deferred reclamation.

## Install and choose an API

```sh
python -m pip install 'freqheads-dsp-lab[analysis,midi] @ git+https://github.com/freqheads/dsp-lab.git@v1.1.0'
```

The base package is standard-library-only. Firmware analysis and the optional
C++ headers work with the base installation. Audio analysis needs `analysis`,
MIDI encoding needs `midi`, and real VST3/AU hosting additionally needs `host`.
Exact build-time image-frame factoring needs `images` (Pillow and NumPy).
See [installation](BUILD_INSTALL.md) for a virtual environment and offline builds.

| Task | Reuse these APIs |
| --- | --- |
| Generate input | `signals.generate`, or compose `time_axis`, `tone`, `normal_noise`, `linear_fade`, `level_window`, `stereo` |
| Read audio | `audio.read_stereo`, `audio.read_float32_stereo`, `waveform.read_wav` |
| Export PCM24 | `pcm.write_pcm24` |
| Compare renders | `quality.windowed_residual_metrics`, `waveform.compare`, `metrics.rms`, `db`, `band_energy_db`, `harmonic_levels`, `harmonic_trajectory_projection`, `aligned_by_correlation` |
| Measure stationary fundamental | `pitch.yin_f0` with explicit full Hz bounds; [contract and limits](api/pitch.md) |
| Evaluate blocked sample-online YIN | `experimental::BlockedRollingYin8` with explicit eight-divisible window; [nonexact arithmetic and timing contract](api/blocked-yin.md) |
| Host an effect | `hosts.load_plugin`, `hosts.apply_controls`, `capture.capture_effect` |
| Call a native renderer | `hosts.render_float32` |
| Encode MIDI | `midi.encode_event` with explicit `bend_range_semitones` |
| Schedule cases | `campaign.completed_cases` |
| Evaluate optional Faust/Signalsmith candidates | [Runnable external DSP studies and preservation gates](api/faust.md) |
| Measure CPU work serially | `<dsp_lab/benchmark.hpp>` and `benchmark.paired_order`, `validate_sample`, `summarize_pairs`; [timing contract](api/benchmark.md) |
| Pace explicit experiment callbacks | Optional `<dsp_lab/callback_cadence.hpp>`; [absolute releases, lateness and rebase](api/callback-cadence.md) |
| Observe actual callback thread/core | Optional `<dsp_lab/runtime_thread_observation.hpp>`; [native validity and worker-only read-only scheduling lookup](api/thread-observation.md), composed with existing `profile::ThreadClock`/`Session` |
| Place a quiescent known-live worker | Optional `<dsp_lab/runtime_thread_placement.hpp>`; [singleton/pool eligibility, explicit restore and no-reservation contract](api/thread-placement.md) |
| Own temporary files | `workspace.audio_workspace`, `workspace.run_case` |
| Record evidence | `provenance.sha256`, `toolchain`, `write_json` |
| Reuse exact animation pixels | `images.factor_opaque_frames`, `images.reconstruct_frame`; [pixel/ownership contract](api/images.md) |
| Read binary words | `firmware.WordFormat`, `WordReader`, `decode_words`, `encode_words`, `sign_extend` |
| Read containers/records | `firmware.ChunkSpec`, `iter_chunks`, `iter_record_payloads` |
| Reconstruct/diff memory | `firmware.SparseMemory` |
| Compare traces | `firmware.compare_traces`, `read_jsonl_trace` |
| Add a chip decoder | `Architecture`, `Instruction`, `DisassemblerBackend`, `BackendRegistry`, `JsonCommandBackend` |
| Inspect standard executables | `inspection.inspect_binary` |
| Use C++ word helpers | `<dsp_lab/words.hpp>` and CMake target `DSPLab::analysis` |
| Evaluate optional four-lane Vital float interpolation | `runtime_vital.hpp`, `vitalInterpolate4`, and explicit `DSPLab::vital_runtime` opt-in; [external pin and GPL contract](VITAL_RUNTIME.md) |
| Evaluate optional degree-nine power-basis cached histories | `<dsp_lab/runtime_cached_power9_history.hpp>` and explicit `CachedPower9History`; [setup, session, fallback and numerical contract](api/cached-power9.md) |
| Compute scalar meter/bar rectangles | `<dsp_lab/ui_scalar_widgets.hpp>` and `dsp_lab::ui::{scalarMeterCapGeometry,scalarColourBarGeometry}` |
| Release optional worker-owned storage safely | `<dsp_lab/rt_resource.hpp>` and `dsp_lab::rt::SpscResource<T>` |
| Transfer bounded records between one producer and consumer | Optional `<dsp_lab/rt_spsc_queue.hpp>`; [queue ownership and spans](api/spsc-queue.md) |
| Run an optional bounded polling worker | Optional `<dsp_lab/rt_bounded_worker.hpp>`; [lifecycle, full/empty, FP and latency policies](api/bounded-worker.md) |
| Compute generic line/fill geometry | `<dsp_lab/ui_plotter.hpp>` and `dsp_lab::ui::scalarPlotterGeometry` (not an MPC scalar model) |
| Smooth neighboring display values | `<dsp_lab/ui_spectrum.hpp>` and `dsp_lab::ui::smoothSpectrumNeighbors` |

## Audio arrays, units and timing

Public analysis arrays use **(frames, channels)**; stereo APIs require two
channels. The host backend uses channel-first buffers internally; capture and
transport helpers perform the explicit transpose. Rates/frequencies are Hz,
time durations are seconds, offsets are integer samples, and ordinary amplitudes
are linear ratios. `level_db` is peak level for tones/impulses and standard
deviation for Gaussian noise. No implicit normalization or resampling occurs.

```python
from dsp_lab.signals import generate
from dsp_lab.waveform import compare

reference = generate('tone', sample_rate=48000, seconds=1,
                     frequency=1000, level_db=-12)
candidate = reference * .5
report = compare(reference, candidate, 48000)
assert abs(report['level_delta_db'] + 6.020599913) < 1e-6
```

`compare(reference, candidate, rate, offset=0)` requires equal input shapes and
at least 1024 overlapping frames. A positive offset means the candidate arrives
later: its start and the reference's end are trimmed. It fits neither timing,
gain nor polarity. `aligned_by_correlation(..., maxlag=N)` is a separate,
explicitly selected timing-fit operation.

The generic comparison returns these stable measurement fields:

| Field | Meaning |
| --- | --- |
| `original_frames`, `compared_frames` | Frame counts before/after explicit trimming |
| `candidate_offset_frames`, `sample_rate` | Applied offset and rate |
| `reference`, `candidate` | RMS/peak dBFS, DC per channel, clipped-sample count, silence flag |
| `residual_rms_dbfs` | RMS of candidate minus reference, in dBFS |
| `snr_db`, `correlation` | `None` when undefined for silent inputs |
| `level_delta_db` | Candidate RMS level minus reference RMS level |
| `envelope_rmse` | Linear 10 ms RMS-envelope error |
| `spectral_magnitude_rmse_db` | Windowed channelwise magnitude-spectrum error; `None` for silent reference bins |
| `normalization`, `status` | Measurement policy markers; no fidelity verdict |

Use parameterized measurement primitives when a study needs different bands or
windows. Keep the study's policy and expected results in its own repository:

```python
from dsp_lab.metrics import band_energy_db, harmonic_levels

bands = band_energy_db(reference, 48000, [0, 500, 2000, 24001],
                       nperseg=2048, noverlap=1536, power_floor=1e-10)
harmonics = harmonic_levels(reference, 1000, 48000, start_frame=0,
                            stop_frame=48000, min_frames=1024, max_harmonics=8)
```

## Capture effects and call native renderers

```python
from dsp_lab.capture import capture_effect

manifest = capture_effect('/absolute/path/Effect.vst3', 'input.wav', 'new-run',
                          {'gain': -3.0}, sample_rate=48000, block=128,
                          reset=False, parameter_atol=.05)
```

A capture directory must be new. Settings use the plugin's physical units and
exact enum strings. All controls are set before their readbacks are checked;
readbacks are converted to plain JSON scalar types. With `reset=True`, Pedalboard
resets and compensates reported latency in its returned audio. With
`reset=False`, raw timing is retained. Measure residual delay instead of assuming
reported latency is an additional shift to apply.

A successful manifest includes `dsp_lab`, `input`, `plugin_sha256`, `settings`,
`readback`, `parameter_atol`, `sample_rate`, `block_size`, `reset`,
`host_latency_compensation`, `reported_latency_samples`, `output`, and
`normalization`. The input/output objects contain paths and SHA-256 hashes;
plugin bundle hashes cover its files. Failed runs retain `failure.json` and
propagate the error. Instrument startup and device-specific state belong in a
consumer adapter; reuse the loader, control helper and transport underneath it.

`hosts.render_float32(command, source, *, timeout=None)` sends interleaved little-endian stereo
float32 on stdin and validates equally sized finite output on stdout. Pass argv,
not a shell command. Diagnostics belong on stderr. The adapter owns command
flags, controls, warmup and device protocol. Optional `timeout` is elapsed
seconds forwarded to `subprocess.run`; `None` retains the unbounded default.
`subprocess.TimeoutExpired` propagates after the immediate child is killed and
waited for. Caller-owned scratch and descendant/process-group cleanup remain
the caller's responsibility; use `workspace.audio_workspace`/`run_case` for
their declared lifetimes and keep a whole-study budget separate. This timeout
does not bound initial input validation or supply an audio callback deadline.

## Cases, scratch files and reproducibility

```python
from pathlib import Path
from dsp_lab.campaign import completed_cases
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import write_json, toolchain

def run_case(case):
    with audio_workspace() as scratch:
        # Call a renderer using absolute inputs; retain only needed evidence.
        return {'id': case['id'], 'status': 'planned'}

for row in completed_cases(run_case, [{'id': 'one'}], jobs=2):
    write_json(Path('reports') / (row['id'] + '.json'),
               {'dsp_lab': toolchain(), **row})
```

Workers yield in completion order. Exceptions propagate; retries, resumption,
case IDs, directory naming and aggregate sorting are explicit caller decisions.
Do not run timing benchmarks concurrently with other cases on the same CPU.
`run_case(command, ...)` in `workspace` owns a temporary working directory and
substitutes `{audio_dir}`. Give surviving reports absolute paths.

`write_json` rejects NaN/infinity and atomically replaces its destination.
`sha256` hashes file bytes in chunks. `toolchain` records version and pip's source
commit when available; editable installs are marked. Pin a full commit or release
in an experiment environment, and record exact native/reference binaries and
inputs alongside sample rate, block size, reset and latency policy.

`ArtifactSnapshot` reuses captured file digests and parsed JSON within one
explicit validation operation. Create a fresh instance for every child boundary
and close it before executing that child:

```python
from dsp_lab.provenance import ArtifactSnapshot

with ArtifactSnapshot() as artifacts:
    manifest = artifacts.read_json('/absolute/final-manifest.json')
    identity = artifacts.identity('/absolute/final-manifest.json')
    binary_digest = artifacts.sha256('/absolute/plugin.so')
    # Keep every existing source, policy, process-exit and cleanup check here.
# The next operation creates a new ArtifactSnapshot and reads real content again.
```

JSON-first hashes and parses the same collected bytes once. Hash-first keeps
only a streaming digest; a later JSON request rereads and rehashes those bytes,
then requires the same digest and file version before parsing. Returned values
are fresh ordinary dict/list/scalar copies, safe to pass to `write_json`.
Missing/unreadable files and JSON errors propagate; inconsistent versions fail
without silently refreshing. Any collection/parse failure poisons that scope.
Close clears its owned records. No global or cross-child cache is introduced.

This is an operation-local captured view of quiescent files. It does not supply
an atomic filesystem/tree snapshot or prove live contents under arbitrary
concurrent mutation. Strict paths and descriptor/path version checks reject
normal replacement/mutation; metadata never replaces initial content hashing.
Binary bytes are not retained; JSON needs memory for its bytes and parsed tree.
The helper changes no files, DSP, acceptance gates or timing measurements.

## Firmware, chips and C++

The firmware API uses explicit storage formats and architecture descriptors;
it never infers a device from a filename. [FIRMWARE.md](FIRMWARE.md) covers
complete examples, extension points, command transport and machine schemas.
[CPP.md](CPP.md) documents the header-only native API and CMake integration.

## Errors and compatibility

Malformed formats, invalid values and inconsistent measurements generally raise
`ValueError`; missing memory words raise `KeyError`, invalid image indices raise
`IndexError`, and external process failures propagate `subprocess.CalledProcessError`
or `TimeoutExpired`. File access follows normal `OSError` behavior. Capture
failures preserve diagnostics; ordinary report writers replace the specified
report. Firmware commands reject an output path equal to their binary input.

Documented public Python/C++ APIs and the external decoder protocol are the
integration surface. Internal CLI routing modules and underscore names are not
extension contracts. Version 1.1 adds firmware, C++, and JSON-safe control helpers;
1.0 audio/experiment entry points remain supported. Exact numeric settings,
firmware formats, models, fixtures, interpretation and device-specific tests
belong to the consuming project, regardless of organization.

For local inspection, `python -m pydoc dsp_lab.firmware` works without a web
service. Maintainers regenerate the reference/index using
`python tools/build_api_docs.py --output docs`; a searchable standalone HTML
reference is available with `--output build/api --html`.

## Browser preview checks

Use `dsp_lab.browser.browser_check` for owned Chrome sessions, interactions,
screenshots and provenance. See the [browser API](api/browser.md) for Python and
JavaScript contracts and the [browser guide](BROWSER_CHECKS.md) for consumer suites.

## Blind listening preparation

Use `dsp_lab.listening.prepare_abx` for reproducible, unchanged local audio stimuli,
counterbalanced trials and a separate private assignment key. Read [the listening
guide](LISTENING.md) for API contracts and the limits of discrimination evidence.

For exact complex harmonic projections with recording-time phase, see the
[harmonic API contract](api/harmonics.md). This complements the existing Hann-window
`harmonic_levels` measurement without changing historical metrics.
`metrics.harmonic_trajectory_projection` accepts independently supplied phase in
cycles for nonstationary source-band projections, and retains raw components,
normalization, signed-basis conditioning and leakage. Expected-band projection
does not select or certify an independent F0.

## Native runtime audio processing

The [prepared prefix FFT API](api/prepared-fft.md) documents
`runtime_prepared_fft.hpp`: fixed-capacity setup-owned tables reused by every
smaller power-of-two prefix, with checked pointer/count execution and explicit
normalization, reset and numerical-boundary contracts.

The [causal LPC API](api/lpc.md) documents `runtime_lpc.hpp`: bounded order-24
sample/supplied-basis analysis, all-pass lag bases, current-model inverse
evaluation and warped all-pole synthesis, with explicit state,
numerical, failure and phase contracts and a runnable example.

The [optional Burg LPC API](api/burg-lpc.md) documents `runtime_burg_lpc.hpp`:
classical forward/backward-error analysis returning the same `LpcModel`, with
fixed caller-owned scratch, explicit reflection clipping and transactional
model/diagnostics output. It is a separate estimator; choosing it requires
consumer qualification.

The [uniform natural-spline API](api/spline.md) documents
`runtime_spline.hpp`: bounded uniform-grid scalar curves with explicit origin,
spacing, natural boundaries, setup invalidation, value/derivative queries and
no extrapolation or implicit consumer envelope/gain policy.

The [prepared fractional-reader API](api/resampling.md) documents
`runtime_resampling.hpp`: a shared DC-normalized Lanczos phase bank for checked
past-history reads and cyclic-table interpolation, with explicit support,
capacity, cutoff and phase policies.

Use the [C++ runtime API reference](RUNTIME_DSP.md) for the complete signatures,
parameter contracts, arithmetic policies, examples and validation of FFT,
filtering, smoothing, delay, compression, saturation and limiting blocks.
`DSPLab::runtime` is header-only and independent of the Python analysis engine.
The Python `cpp` module supplies installed-header discovery, immutable-source
comparison and SDK build adapters; see the generated reference for signatures.

For double-precision block FIR, polyphase interpolation and explicit optional
CMSIS-DSP kernel builds, read the [FIR API](api/cmsis_fir.md). CMSIS is an
external, opt-in dependency; ordinary DSP Lab runtime users do not need it.

## Build-time image-frame reuse

Use `images.factor_opaque_frames(frames, max_output_pixels=..., base=...)` to
reuse identical opaque RGBA pixel runs as deduplicated transparent patches and
inclusive frame ranges. Dimensions, frame count and pixel bytes are preserved.
The output budget is required; the caller owns/closes the detached images and
keeps export formats, renderer integration and control mappings locally. Read
the [image API](api/images.md) for source-over semantics, allocation limits and
a runnable example.

## Finite-workload performance checks

Use `cpp.benchmark_programs` for serial, alternating process timings with retained raw durations and deterministic stdout checks. See [runtime performance](RUNTIME_PERFORMANCE.md) for arguments, cleanup and limits. Process timing is separate from audio equivalence and device deadlines.

See [diagnostic runtime profiling](RUNTIME_PROFILE.md) for callback/worker CPU,
bounded JSON reports and read-only exported-ZIP collection. Diagnostic clocks
include overhead and require separate target-device qualification.

For unfitted per-channel RMS/NRMS, peak/DC/level and residual-adjacency measurements on exact caller-supplied supports, use [`quality.windowed_residual_metrics`](api/quality.md). Floors and all acceptance thresholds remain caller policy.

The [optional compact RNE spline factors](api/spline-compact.md) document explicit owner/preparation APIs, independent factor oracles and FP lifetime/exception-timing limits.

The [experimental bounded exponential API](api/bounded-exp.md) describes optional normal-input attempts, FP environment rejection, retained original APIs and Decimal sample gates.

Optional C++ exact value reuse is documented in the [exact unary cache API](api/exact-unary-cache.md).

The additive [experimental causal FFT-YIN API](api/fft-yin.md) documents raw
curves, generic resolution, explicit setup/collector policies, ambiguity and
unavailable-query RMS. Existing rolling tracker entry points remain unchanged.

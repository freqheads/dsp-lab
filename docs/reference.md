# Generated Python API reference

Generated from public source signatures and docstrings. Start with [API recipes](API.md)
for module selection, units, output schemas, and integration examples.

## dsp_lab.signals.generate

```python
dsp_lab.signals.generate(kind, *, sample_rate=48000, seconds=3.0, frequency=1000.0, end_frequency=20000.0, level_db=-12.0, seed=42)
```

Build a stereo float32 stimulus from explicit physical settings.

Frequencies and sample rate are in Hz; duration is in seconds. level_db
controls sine/impulse peak amplitude or Gaussian noise standard deviation.
No implicit fades, normalization, or plugin-specific recipes are applied.

## dsp_lab.signals.level_window

```python
dsp_lab.signals.level_window(time, *, start, end, inside, outside)
```

Return inside/outside linear levels, using strict start/end boundaries in seconds.

## dsp_lab.signals.linear_fade

```python
dsp_lab.signals.linear_fade(time, duration, seconds)
```

Return linear fade-in/out multipliers; duration and fade length are seconds.

## dsp_lab.signals.log_sweep

```python
dsp_lab.signals.log_sweep(time, start_frequency, end_frequency, amplitude=1.0)
```

Return a logarithmic chirp ending at the last supplied sample timestamp.

## dsp_lab.signals.normal_noise

```python
dsp_lab.signals.normal_noise(scale, shape, *, seed=42, discard=())
```

Return reproducible Gaussian samples with an explicit RNG draw history.

scale is the standard deviation; shape can be a frame count or array shape.
discard contains (scale, shape) draws to consume first, so a consumer can
reproduce an existing fixture sequence without retaining discarded audio.

## dsp_lab.signals.stereo

```python
dsp_lab.signals.stereo(left, right=None)
```

Pack left/right sample vectors as (frames, 2) float32; omit right to duplicate left.

## dsp_lab.signals.time_axis

```python
dsp_lab.signals.time_axis(sample_rate, frames)
```

Return sample timestamps in seconds, starting at zero and excluding the end.

## dsp_lab.signals.tone

```python
dsp_lab.signals.tone(time, frequency, amplitude=1.0)
```

Return a sine at frequency Hz and linear peak amplitude for supplied timestamps.

## dsp_lab.metrics.HarmonicTrajectoryProjection

```python
dsp_lab.metrics.HarmonicTrajectoryProjection(harmonic_indices: Tuple[int, ...], complex_sums: Tuple[complex, ...], components: Tuple[complex, ...], magnitudes: Tuple[float, ...], powers: Tuple[float, ...], sample_rate: float, start_frame: int, stop_frame: int, frames: int, channel: int, window: str, window_sum: float, window_sum_squares: float, coherent_gain: float, effective_frames: float, component_scale: float, phase_span_cycles: float, step_frequency_range_hz: Tuple[float, float], signed_harmonics: Tuple[int, ...], basis_gram: Tuple[Tuple[complex, ...], ...], basis_rank: int, condition_number: Optional[float], max_basis_leakage: float, image_leakage: Tuple[float, ...]) -> None
```

Detached immutable values from a supplied-phase harmonic projection.

Tuple fields ``harmonic_indices``, ``complex_sums``, ``components``,
``magnitudes``, ``powers`` and ``image_leakage`` have H entries in caller
order. Complex sums are raw weighted sample sums; components are complex
peak-amplitude coefficients, magnitudes their absolute values, and powers
are magnitude squared / 2 in squared sample units. Powers are sinusoidal
mean-square proxies, not an additive decomposition of signal energy.

Support is [start_frame, stop_frame), ``frames`` samples, and one channel.
``window_sum``, ``window_sum_squares``, ``coherent_gain`` (sum / frames),
``effective_frames`` (sum squared / sum of squares), and ``component_scale``
(2 / sum) record the gain convention. ``phase_span_cycles`` spans the first
through last selected sample centers; ``step_frequency_range_hz`` bounds
sample-to-sample phase increments times sample_rate, not a continuous-time
instantaneous-frequency estimate.

``signed_harmonics`` orders the diagnostic basis as DC, +H, -H.
``basis_gram[i][j]`` is mean_window(exp(2j*pi*(k_j-k_i)*phase_cycles)).
Its off-diagonals quantify finite-window coupling; ``image_leakage`` is
abs(Gram[+h,-h]), and ``max_basis_leakage`` includes DC and every other
signed basis. ``basis_rank`` uses B*float64_epsilon*largest singular value
for B=2*H+1. ``condition_number`` is the Gram's singular-value ratio, or
None when numerically rank deficient. These diagnostics neither correct
projections nor bound contamination by unmodeled signals. No conditioning
threshold or pass/fail policy is imposed. Complex values require explicit
real/imaginary encoding for JSON. No audio, mutable arrays, or reset state
are retained or owned by this result.

## dsp_lab.metrics.aligned_by_correlation

```python
dsp_lab.metrics.aligned_by_correlation(reference, candidate, *, maxlag, channel=0)
```

Trim two (frames, channels) arrays using a measured correlation peak.

maxlag bounds the search in samples; channel selects the timing reference.
A negative returned lag means the candidate is later. This operation fits
timing and is separate from waveform.compare(), whose default offset is zero.

## dsp_lab.metrics.band_energy_db

```python
dsp_lab.metrics.band_energy_db(audio, sample_rate, edges, *, nperseg, noverlap, power_floor)
```

Measure channelwise, time-resolved STFT energy inside explicit frequency bands.

audio is (frames, channels), edges are Hz, and nperseg/noverlap are samples.
power_floor is a linear energy floor before 10*log10. The caller supplies
every spectral-analysis setting instead of inheriting a plugin objective.

## dsp_lab.metrics.db

```python
dsp_lab.metrics.db(value, *, floor=1e-12)
```

Convert a linear amplitude ratio to dB, clamping to the supplied positive floor.

## dsp_lab.metrics.harmonic_components

```python
dsp_lab.metrics.harmonic_components(audio, frequency, sample_rate, *, start_frame=0, stop_frame=None, max_harmonics=10, channel=0)
```

Project a finite region onto exact harmonics with a rectangular window.

Audio is (frames, channels), frequency/sample_rate are Hz, and region bounds
are integer sample indices. Return complex peak-amplitude components in
harmonic order, omitting harmonics at/above Nyquist. Phase uses absolute
recording time (frame zero), so changing start_frame does not reset phase.
This is an unfitted Fourier projection, not fitted delay/gain or FFT-bin
interpolation. Choose coherent steady regions explicitly: leakage and
nonstationarity can otherwise contaminate components. No windowing or DC
subtraction is inferred. Requires NumPy; malformed/nonfinite inputs raise
ValueError. Values are complex, so callers must encode real/imaginary parts
explicitly when writing JSON.

## dsp_lab.metrics.harmonic_levels

```python
dsp_lab.metrics.harmonic_levels(audio, frequency, sample_rate, *, start_frame=0, stop_frame=None, max_harmonics=10, min_frames=0, channel=0)
```

Measure windowed harmonic amplitudes in dB for a caller-selected region.

frequency/sample_rate are Hz; start_frame/stop_frame are sample indices.
The channel, minimum region length, and harmonic count are caller policy.
Harmonics at or above Nyquist are omitted; short regions return an empty list.

## dsp_lab.metrics.harmonic_trajectory_projection

```python
dsp_lab.metrics.harmonic_trajectory_projection(audio: object, phase_cycles: object, sample_rate: float, *, harmonic_indices: Sequence[int], start_frame: int = 0, stop_frame: Optional[int] = None, channel: int = 0, window: str = 'hann') -> dsp_lab.metrics.HarmonicTrajectoryProjection
```

Project real audio onto explicitly supplied harmonic phase trajectories.

``audio`` is finite real (frames, channels); ``phase_cycles`` is a finite
real (frames,) unwrapped fundamental phase in cycles, supplied independently
by the caller for every audio frame. Phase is never reset at start_frame.
``sample_rate`` is positive Hz; bounds select [start_frame, stop_frame),
at least three frames. ``harmonic_indices`` is a nonempty sequence of unique
positive integers; its order is preserved. Over the selected region every
phase increment must be positive and, multiplied by the largest requested
harmonic, strictly below 0.5 cycles/sample. This sampled Nyquist check cannot
exclude between-sample modulation or aliasing already present in the audio.
``window`` is 'hann' (symmetric numpy.hanning, as in harmonic_levels) or
'rectangular'. No harmonic is silently omitted and no channel is mixed.

In float64/complex128 arithmetic, P_h=sum(w*x*exp(-2j*pi*h*phase_cycles)),
C_h=2*P_h/sum(w), magnitude=abs(C_h), power=abs(C_h)**2/2. These are raw
unfitted projections: no gain, phase, polarity, delay, DC removal, basis
inversion, resampling or audio alteration is performed. For a stationary
trajectory, Hann magnitudes agree with harmonic_levels up to floating-point
expression ordering. Finite support couples positive/negative harmonics
and DC; inspect the returned signed-basis Gram, rank, image leakage and
conditioning before interpreting a coefficient as a sinusoid's amplitude.
Leakage from arbitrary unmodeled content has no universal bound here.

A projection onto an expected trajectory is NOT independent F0 selection,
tracking, voicing, pitch-correctness, sonic or latency evidence. A known
synthetic glide/vibrato can qualify the source's expected bands; consumers
retain separate independent-pitch and complete-renderer acceptance tests.
No expected pitch is communicated to any renderer by this analysis API.

Returns detached immutable scalar/tuple values; caller owns inputs and
output lifetime. There is no state, reset, file I/O or plugin interaction.
NumPy is imported only on use. Invalid shape, phase/Hz range, bounds,
channel, harmonics, window, nonfinite/complex input, or arithmetic overflow
raises ValueError. Working storage is O(frames*(2*H+1)+(2*H+1)**2).

## dsp_lab.metrics.rms

```python
dsp_lab.metrics.rms(audio, *, dtype=None)
```

Measure linear RMS; dtype lets the caller explicitly choose accumulation precision.

## dsp_lab.quality.windowed_residual_metrics

```python
dsp_lab.quality.windowed_residual_metrics(reference, candidate, *, supports, normalization_floor, level_floor)
```

Measure residuals independently in exact caller-supplied frame supports.

``reference`` and ``candidate`` are equal, nonempty finite real numeric
arrays shaped (frames, channels). Both are converted separately to float64
BEFORE candidate-reference subtraction. ``supports`` is a nonempty iterable
of integer (start, stop) pairs with 0 <= start < stop <= frames. Boolean
indices are invalid; NumPy integer indices are accepted. Supports may
overlap, repeat or be out of order, and their exact order/bounds are retained.
No windows, masks, exclusions, channels, gain, delay or phase are inferred.

Return a detached JSON-safe dict with one ``supports`` entry per supplied
support and one ``channels`` entry per channel. For each support/channel:
``reference_rms_fs``, ``candidate_rms_fs`` and ``residual_rms_fs`` are linear
RMS; ``nrms`` is residual RMS / max(reference RMS, normalization_floor).
``max_abs_error_fs`` is max(abs(candidate-reference)); its ``*_frame`` is
the first absolute recording-frame index attaining that maximum, including
the support's first frame when all residuals are zero. Raw per-signal RMS,
DC, absolute peak, samples strictly beyond 1 FS, and floored RMS dBFS are
returned independently. ``level_delta_db`` is candidate minus reference
floored RMS dBFS; ``peak_increase_fs`` is candidate peak minus reference
peak; ``residual_dc_fs`` is the mean signed residual. No limiting or
normalization is applied to input samples. Floors are caller-supplied
strictly positive finite real scalars, in linear amplitude/sample units.

Adjacent RESIDUAL differences use right-frame ownership: for each integer
k in [max(start, 1), stop), measure e[k]-e[k-1], where e=candidate-reference.
Thus a support starting after frame zero explicitly reads its predecessor
residual and cannot lose a boundary edge. ``adjacent_start_frame``,
``adjacent_stop_frame``, ``adjacent_frames`` and
``adjacent_predecessor_frame`` expose that edge support/dependency.
``max_adjacent_residual_difference_fs`` and
``adjacent_residual_rms_fs`` summarize those edges, not raw audio slopes.
The maximum's ``*_frame`` is its first right-hand recording frame. A
support containing only recording frame zero has no edge: both values are
zero and its maximum frame and predecessor are None.

All arithmetic/accumulation is float64. RMS and means use peak scaling to
avoid square/sum overflow and preserve very quiet nonzero values. Invalid
audio, shapes, supports or floors, or unrepresentable float64 residuals,
edge differences or ratios raise ValueError; no NaN/infinity is returned.
NumPy is imported only on use. Inputs are never changed; no audio, array,
file, plugin, sample-rate policy, reset state or threshold is retained.
Working storage is O(frames*channels + largest_support*channels); reporting
costs O(number_of_supports*channels). This is a measurement, not a sonic,
pitch, spectral, listening, latency or acceptance verdict.

## dsp_lab.spectral.band_power_dbfs

```python
dsp_lab.spectral.band_power_dbfs(audio, sample_rate, bands, *, nfft, hop, window='hann', floor_dbfs=-300.0)
```

Measure window-weighted RMS power in explicit frequency bands.

``audio`` is finite real (samples, channels), with 1.0 the full-scale sample
amplitude; values above full scale are permitted. ``sample_rate`` and each
``(low, high)`` pair in ``bands`` are Hz. Bands must be nonempty, ordered,
nonoverlapping and within [0, sample_rate/2]; gaps are allowed. Bands are
half-open [low, high), except the final band includes Nyquist if its high
edge is exactly sample_rate/2. Frequencies refer to FFT-bin centers: there
is no fractional-bin allocation. A band containing no bins has zero power.

``nfft`` (>=2) and ``hop`` (>=1) are integer samples; hop may exceed nfft.
Frames start at 0, hop, 2*hop, ... . Only complete nfft-sample frames are
retained, including for short/empty input. There is no centering, boundary
extension, zero padding, detrending, resampling or file-peak normalization.
``window`` is 'hann' (periodic Hann, default), 'boxcar', or an explicit finite
real nfft-element vector with positive finite squared sum. The window is
used at its supplied scale; its scale cancels in the normalization.

For X = rfft(frame*window), each bin's linear power is
weight*abs(X)**2 / (nfft*sum(window**2)). Weights are 1 for DC and the
even-nfft Nyquist bin, and 2 otherwise (including the last odd-nfft bin).
Summing all bins equals sum((frame*window)**2)/sum(window**2), independently
per channel. This is window-weighted RMS power, not coherent peak amplitude
or a PSD. 0 dBFS means RMS 1.0; a unit-peak coherent sine away from DC and
Nyquist measures -3.0102999566 dBFS when its complete main lobe is included.

Return a dictionary of NumPy arrays: ``power``, ``levels_dbfs``,
``zero_power`` and ``floored`` all have (frame, band, channel) layout.
``power`` is unfloored Float64 linear power; levels are
10*log10(max(power, 10**(floor_dbfs/10))). ``zero_power`` marks computed
power == 0 (including possible floating-point underflow); ``floored`` marks
power strictly below the floor. Floor equality is not flagged. Frame
``frame_start_samples``/``frame_stop_samples`` describe half-open support;
``frame_center_samples``/``frame_center_seconds`` use its midpoint
start+(nfft-1)/2, including half samples. ``metadata`` is JSON-compatible
normalization, window, bin-count, boundary, channel and floor provenance.
No stereo/channel aggregate or acceptance verdict is inferred. Inputs are
not modified; output arrays are owned by the caller. NumPy is required only
at call time. Invalid shapes/parameters, nonfinite samples or arithmetic
overflow raise ValueError. An unrepresentable linear floor is rejected.

## dsp_lab.pitch.yin_f0

```python
dsp_lab.pitch.yin_f0(audio, sample_rate, *, fmin, fmax, threshold=0.15, rms_floor=1e-06, start_frame=0, stop_frame=None, channel=0)
```

Estimate stationary fundamental frequency using full-rate YIN.

``audio`` is a finite real mono ``(frames,)`` or ``(frames, channels)``
array. Frequencies and ``sample_rate`` are Hz, region bounds are integer
frame indices, and ``rms_floor`` is a nonnegative linear sample amplitude.
The selected region must contain at least ``2*(floor(sample_rate/fmin)+1)``
frames. Only the selected channel is analyzed; no channels are mixed.

Search every integer lag from ``ceil(sample_rate/fmax)`` through
``floor(sample_rate/fmin)``. Each squared-difference sum uses the SAME
``N-max_lag-1`` source frames. Cumulative mean normalization starts at lag
one, including lags below the search minimum. Pick the first descending
local minimum strictly below ``threshold``, then refine its period by a
quadratic displacement bounded to +/-0.5 sample and the supplied Hz range.
There is no expected/target pitch, resampling, amplitude normalization,
window, frame omission, or previous-pitch state. To avoid cancellation from
DC, evaluate the translation-invariant difference on ``x-x[0]``. This
deterministic numerical conditioning leaves the input and raw RMS unchanged.

Return a detached, finite JSON-compatible dictionary. ``voiced`` means
the input RMS meets its floor and a below-threshold minimum exists.
``frequency_hz`` and ``period_samples`` are None otherwise; ``reason`` is
``voiced``, ``below_rms_floor``, or ``no_threshold_minimum``. ``confidence``
is one minus the selected integer-lag normalized difference, a periodicity
measure, NOT a calibrated probability or an octave-certainty guarantee.
``candidates`` retains every below-threshold local minimum in increasing
lag order, including subharmonic alternatives. ``lags_samples``,
``difference`` and ``normalized_difference`` retain the whole curve from
zero through max_lag+1, including the right-neighbor analysis sample.
``analysis`` records region, settings, channel, and fixed comparison length.

This is one stationary-region estimate, not a tracker or voicing classifier.
Strong harmonics, missing fundamentals, modulation, noise and out-of-band
input can produce octave errors or plausible in-band period multiples.
Consumers must retain alternatives and define their own confidence and
functional acceptance rules. The function neither mutates nor owns audio,
writes files, loads plugins, nor opens a workspace. Requires NumPy.
Invalid shape/region/settings, nonfinite/complex data, insufficient frames,
or energy outside float64's finite range raise ValueError.

## dsp_lab.audio.read_float32_stereo

```python
dsp_lab.audio.read_float32_stereo(path, sample_rate=48000)
```

Read stereo IEEE float32 WAV without changing amplitude, rate, or channel count.

## dsp_lab.audio.read_stereo

```python
dsp_lab.audio.read_stereo(p, sample_rate=44100)
```

Read finite stereo WAV at the selected rate, normalizing integer PCM to float.

Unsigned PCM8 is centered at 128; signed PCM uses its negative full-scale
magnitude. Floating-point input retains its scale. No resampling is done.

## dsp_lab.pcm.write_pcm24

```python
dsp_lab.pcm.write_pcm24(path, audio, rate)
```

Write (2, frames) channel-first audio as stereo signed 24-bit PCM.

Reject nonfinite/out-of-range samples instead of silently clipping them.
The 8388607 multiplier intentionally maps positive full scale exactly;
exported integer PCM is interleaved left/right, least-significant byte first.

## dsp_lab.midi.encode_event

```python
dsp_lab.midi.encode_event(kind, note, value, *, bend_range_semitones)
```

Encode a standard note/controller event with an explicit bend range.

note and note velocity use MIDI integers. Wheel/pressure/sustain values use
0..1; bend values and bend_range_semitones use semitones. Event timestamps
are assigned by the consumer, independently of this message encoding.

## dsp_lab.waveform.compare

```python
dsp_lab.waveform.compare(reference, candidate, rate, offset=0)
```

Compare equal-size stereo arrays at a known rate with an explicit sample offset.

No automatic alignment, gain fitting or polarity correction is performed.
Positive offset means the candidate arrives later, so its start is trimmed.
Return scalar measurements; the consumer defines its acceptance criteria.

## dsp_lab.waveform.read_wav

```python
dsp_lab.waveform.read_wav(path)
```

Read stereo signed PCM16/24/32 WAV into (frames, 2) float64 at its stored rate.

## dsp_lab.waveform.stats

```python
dsp_lab.waveform.stats(audio)
```

Summarize level, per-channel DC, silence and near-full-scale sample counts.

## dsp_lab.hosts.apply_controls

```python
dsp_lab.hosts.apply_controls(plugin, controls, *, numeric_atol=1e-06)
```

Set an explicit control map, then return JSON-safe physical-unit readbacks.

All requested controls are set before any readback is accepted, so coupled
controls cannot silently invalidate an earlier check. Names, units, enum
strings and tolerance come from the caller. Host wrapper objects are
converted according to the requested bool/string/numeric type.

## dsp_lab.hosts.load_plugin

```python
dsp_lab.hosts.load_plugin(path, **kwargs)
```

Load through the optional host backend without importing it for WAV-only work.

## dsp_lab.hosts.render_float32

```python
dsp_lab.hosts.render_float32(command, source)
```

Run an external renderer using stereo interleaved little-endian float32 I/O.

source is (frames, 2). command already contains the consumer-specific control
arguments. Validate byte count and finite samples; do not normalize, align,
compensate latency, or mix stderr into the binary stdout stream.

## dsp_lab.capture.capture_effect

```python
dsp_lab.capture.capture_effect(plugin_path, input_path, output_dir, controls, *, sample_rate=48000, block=512, reset=True, plugin_name=None, parameter_atol=1e-06)
```

Capture one float32 stereo input with a fresh effect instance.

The caller owns parameter names/units and readback tolerance. sample_rate is
Hz and block is frames per process call. reset selects the host's reset and
latency-compensation behavior. output_dir must be new; failed runs retain
failure.json, while successful runs include audio and a provenance manifest.

## dsp_lab.archive.validate_capture_archive

```python
dsp_lab.archive.validate_capture_archive(manifest_path, input_path, output_path, *, plugin_path, expected=None, readback=None, numeric_atol=1e-06)
```

Validate immutable capture files and explicit consumer policy before reuse.

Args:
    manifest_path: Existing finite JSON object with ``status='captured'``,
        ``plugin_sha256`` and input/output hashes. Audio hashes may use
        nested ``input.sha256``/``output.sha256`` (DSP Lab captures) or
        flat ``input_sha256``/``output_sha256`` fields. When both are
        present, both must agree with current bytes.
    input_path: Exact input file whose bytes must match the manifest.
    output_path: Exact retained output file; it is hashed, never rendered.
    plugin_path: Existing reference file/bundle to compare against every
        archived ``plugin_sha256`` entry. No plugin or licensing code loads.
    expected: Optional finite JSON object of top-level manifest fields to
        match exactly, e.g. settings, sample_rate, block_size, reset and
        normalization. Nested objects are compared completely; extra
        top-level manifest fields are preserved. Bool is distinct from int.
    readback: Optional requested scalar control dictionary. Each requested
        bool/string must match its type/value; numeric controls must be
        finite and within ``numeric_atol`` absolute units. Extra archived
        readback controls are permitted.
    numeric_atol: Finite nonnegative tolerance in caller control units.

Returns:
    Parsed manifest dictionary, unchanged. The helper does not copy files,
    rewrite provenance, choose timing policy or assert sonic equivalence.

Raises:
    ValueError: Malformed/nonfinite metadata, missing required identity,
        mismatched bytes, policy or controls. Missing/unreadable files raise
        their normal ``OSError`` subclass. All checks are read-only.

## dsp_lab.workspace.audio_workspace

```python
dsp_lab.workspace.audio_workspace()
```

Keep a single case's generated media out of the repository and reports.

## dsp_lab.workspace.run_case

```python
dsp_lab.workspace.run_case(command, **kwargs)
```

Use absolute input/executable paths; {audio_dir} names scratch outputs.

## dsp_lab.hygiene.audio_header

```python
dsp_lab.hygiene.audio_header(head)
```

Recognize supported audio/array signatures even when the filename is misleading.

## dsp_lab.hygiene.violations

```python
dsp_lab.hygiene.violations(repo)
```

Return indexed paths containing audio/sample arrays, inspecting staged Git blobs.

## dsp_lab.profiling.read_profile_zip

```python
dsp_lab.profiling.read_profile_zip(path, *, prefix, max_files=256, max_file_bytes=2097152, max_total_bytes=33554432)
```

Read selected schema-1 runtime-profile reports without extracting files.

``prefix`` is an explicit relative POSIX directory in the caller's export.
Only its direct ``*.json`` members are read. Paths, symlinks, duplicate names,
duplicate JSON keys, nonfinite numbers and invalid report envelopes fail.
Bounds are positive integers; compressed streams are read with a byte cap.
Empty selections fail. Returns source/member SHA-256 hashes and unmodified
parsed reports; no averaging or timing/overhead correction is applied.
Caller owns the ZIP and chooses where a resulting report is written.

## dsp_lab.provenance.bundle_hashes

```python
dsp_lab.provenance.bundle_hashes(path)
```

Hash one existing file or every regular file of a directory bundle.

Returns ``{relative_posix_path: sha256}`` for a directory, or
``{filename: sha256}`` for a single file. Paths and contents are explicit;
no plugin is loaded. Missing paths and empty directories are rejected.
Symbolic-link files are hashed by their target bytes, like :func:`sha256`.

## dsp_lab.provenance.sha256

```python
dsp_lab.provenance.sha256(path)
```

Hash file bytes in bounded chunks so large captures do not need to fit in RAM.

## dsp_lab.provenance.toolchain

```python
dsp_lab.provenance.toolchain()
```

Identify the package and, when pip recorded it, its source commit.

Direct Git installs carry a commit in direct_url.json. Ordinary wheel
installs may only identify the version; editable installs are marked so
mutable development code is distinguishable in capture evidence.

## dsp_lab.provenance.write_json

```python
dsp_lab.provenance.write_json(path, value)
```

Write finite JSON, then atomically replace the report without exposing partial bytes.

## dsp_lab.paths.local_path

```python
dsp_lab.paths.local_path(value, *, exists=True, linux_filesystems=('ext2', 'ext3', 'ext4', 'xfs', 'btrfs', 'tmpfs', 'overlay', 'zfs', 'ramfs'))
```

Return an absolute lexical Path on a qualified local filesystem.

Reject traversal, URI/UNC/backslash spellings and any symlink component,
including dangling links. With exists=False, qualify the closest existing
ancestor; this does not require a fresh target. macOS requires a /dev/ df
device, Linux requires a filesystem in the explicit allowlist. Unknown OS
or filesystem fails closed. This read-only check does not authorize access
or defend against concurrent path/mount replacement. ValueError indicates
rejected input; filesystem/subprocess errors propagate. No audio imports.

## dsp_lab.paths.relative_path

```python
dsp_lab.paths.relative_path(root, value, *, exists=True, linux_filesystems=('ext2', 'ext3', 'ext4', 'xfs', 'btrfs', 'tmpfs', 'overlay', 'zfs', 'ramfs'))
```

Qualify a strict POSIX receipt-relative string beneath a local root.

Empty/dot/traversal components, absolute and backslash names are rejected.
Root must exist and pass local_path; target uses the supplied exists policy.
Return Path, with local_path errors and read-only/race limitations.

## dsp_lab.tar_io.inspect_plain_tar

```python
dsp_lab.tar_io.inspect_plain_tar(path, *, max_regular_bytes, prefix=(), allowed_members=None, select_extensions=None, expected_regular_bytes=None, expected_regular_files=None, case_sensitive=False, destination=None)
```

Validate every plain-tar member, optionally extracting selected files.

Args:
    path: Existing uncompressed tar, opened read-only. No network access.
    max_regular_bytes: Positive integer bound on all regular-file bytes.
    prefix: Explicit tuple of POSIX directory components required on every
        member; removed from extracted names. Default imposes no prefix.
    allowed_members: Optional iterable of exact full member names; any
        unlisted member (including a directory) rejects the archive.
    select_extensions: Optional iterable of lowercase/dotted suffixes,
        matched case-insensitively. None selects every regular file.
    expected_regular_bytes: Optional exact total bytes before extraction.
    expected_regular_files: Optional exact regular-file count.
    case_sensitive: False also rejects casefold-colliding member names.
    destination: Optional NEW directory for selected files. Existing targets
        and symlink ancestors reject; only a directory created by this call
        is removed on extraction failure. Parent must already exist.

Returns:
    Dictionary with regular_bytes, regular_files, selected_files and members
    (name, relative_path, bytes, selected, and extracted sha256 if requested).
    Directories are validated but omitted from members. Order is tar order.
    Input archive and unselected contents remain unchanged.

Raises:
    ValueError for unsafe names, duplicate/colliding paths, links/specials/
    sparse members, bound/count mismatch, missing 1024-byte zero terminator,
    invalid framing or truncated contents. OSError/tarfile errors propagate.
    The complete archive is validated before destination creation. Extraction
    uses exclusive file creation and bounded streaming; no extractall call.
    This is a local trusted-parent API, not a concurrent filesystem attacker
    sandbox. Call paths.local_path separately when locality is required.
    Memory is proportional to member metadata, not file contents.

## dsp_lab.campaign.completed_cases

```python
dsp_lab.campaign.completed_cases(function, cases, jobs=2)
```

Yield results as bounded independent cases finish, propagating worker errors.

function owns each case's settings, files, and validation. Consumers choose
IDs, output directories, result ordering, retry/resume policy and summaries.
Keep benchmark timing separate from concurrently executed workloads.

## dsp_lab.benchmark.paired_order

```python
dsp_lab.benchmark.paired_order(pair_count)
```

Return sequential A/B, B/A run orders for an explicit positive pair count.

Each two-tuple contains ``reference`` and ``candidate`` exactly once. Across
two pairs this forms ABBA. The caller executes them serially, recording the
order and source/build/environment identity. No worker, command, timer or
random generator is started. Invalid/bool counts raise ``ValueError``.

## dsp_lab.benchmark.summarize_pairs

```python
dsp_lab.benchmark.summarize_pairs(pairs)
```

Return raw pairs and unfitted descriptive wall/process-CPU statistics.

``pairs`` is a nonempty iterable of mappings containing ``reference`` and
``candidate`` timing records accepted by :func:`validate_sample`. Members
of each pair must have equal iterations and equal declared warmup counts.
Optional ``order`` must contain both canonical labels once; other finite
JSON pair metadata is retained. No requirement is imposed on the number of
pairs or a speedup threshold; those are experiment policy.

Raw elapsed times normalize by the explicit iteration count. Per-pair
speedup is reference/candidate; reduction percent is
``100 * (1-candidate/reference)``. Summaries report min/median/max and median
absolute deviation (MAD), not confidence intervals or a significance claim.
If either CPU total in any pair is zero, paired CPU ratio/reduction summary
fields are ``None`` rather than dropping that pair. Every raw record stays
in ``pairs``. Output/checksum equality, compiler/hardware comparability,
callback deadlines, listening acceptance and pass/fail remain caller policy.
No processes, files, fits, retries, exclusions or concurrent jobs are used.
Invalid/empty inputs and nonfinite derived ratios raise ``ValueError``.

## dsp_lab.benchmark.validate_sample

```python
dsp_lab.benchmark.validate_sample(sample)
```

Copy one raw timing record, rejecting malformed/nonfinite measurements.

Required fields: ``wall_seconds`` (positive), ``cpu_seconds`` (nonnegative)
and ``iterations`` (positive integer, excluding bool). Optional
``warmup_iterations`` is a nonnegative integer. Times are raw elapsed totals
for the batch, including timer/call/fence overhead, before normalization.
Zero CPU time is retained for low-resolution clocks; a paired CPU ratio
involving zero is undefined. Additional finite JSON metadata/checksums are
preserved in the detached result. Does not read files, run a command, alter
controls or assert that workload output/quality is correct. The consumer
must independently validate/consume output and declare the clock backend.
Raises ``ValueError`` without mutating the input.

## dsp_lab.inspection.inspect_binary

```python
dsp_lab.inspection.inspect_binary(path, mode='symbols', tool=None)
```

Run an installed symbol/disassembly tool against one executable file.

mode chooses an nm-compatible symbol reader or objdump-compatible -d output.
No shell is involved. Return the exact command, executable digest and tool
output; architecture-specific interpretation remains with the consumer.

## dsp_lab.terminal.PtyRead

```python
dsp_lab.terminal.PtyRead(data: bytes, eof: bool, timed_out: bool) -> None
```

One fresh raw output chunk; timeout/EOF never imply protocol success.

## dsp_lab.terminal.PtySession

```python
dsp_lab.terminal.PtySession(argv, *, cwd, env, fresh_worker, max_output_bytes=4194304, rows=40, columns=160)
```

Own a POSIX child and PTY, with explicit argv/cwd/environment.

Call only from a fresh dedicated single-threaded worker process, attested
explicitly with ``fresh_worker=True``. The active Python-thread guard only
rejects observable violations; it cannot detect native/ObjC/BLAS threads or
prove fork safety. Do not call from a threaded application. No shell is used.
``env`` replaces, rather than updates, the child
environment. Bytes are preserved, including terminal echoes/ANSI controls.
The cumulative transcript is bounded by ``max_output_bytes``; overflow
raises ``BufferError``. Use as a context manager to terminate/reap the child
process group and close the PTY. A denied signal closes the FD but leaves
``cleanup_complete=False`` and raises; retry ``close()`` after restoring
permission or recover the owned process externally. No installation,
runtime discovery, readiness detection or application protocol is implied.
POSIX-only imports are lazy so importing DSP Lab works on other platforms.

### dsp_lab.terminal.PtySession.close

```python
close(self)
```

Terminate/reap the owned child group and close FD; denied cleanup retries.

``closed`` describes only the terminal FD. ``cleanup_complete`` becomes
true only after group signals were accepted (or the group was absent)
and the owned leader was reaped. Grandchildren cannot be reaped by this
process. Permission failures remain visible and leave completion false;
a subsequent close retries cleanup without closing an FD twice.

### dsp_lab.terminal.PtySession.read_until_quiet

```python
read_until_quiet(self, *, timeout, quiet, require_output=True)
```

Read fresh bytes until quiet seconds, EOF or timeout seconds.

Both durations must be finite positive seconds and quiet <= timeout.
With require_output=True, initial silence waits until timeout. A quiet
return is only a transport observation: consumers must validate fresh
command responses and exact readback before interpreting a tool result.
On timeout partial bytes remain in both result and transcript.

### dsp_lab.terminal.PtySession.send_line

```python
send_line(self, command)
```

Write one UTF-8 command plus CR; reject embedded command separators.

## dsp_lab.browser.BrowserCheckFailed

```python
dsp_lab.browser.BrowserCheckFailed(message, output_dir)
```

A browser launch, suite, protocol or timeout failure.

``output_dir`` points to the preserved diagnostics. An existing output
directory is rejected separately by FileExistsError, before it is modified.

## dsp_lab.browser.browser_check

```python
dsp_lab.browser.browser_check(target, output_dir, *, checks=None, browser=None, node='node', viewport=(1320, 850), timeout=120.0, launch_timeout=15.0, fail_on_console_error=True, metadata=None)
```

Run browser checks in a fresh, owned Chrome/Chromium process.

Args:
    target: Local HTML file/directory, file URL, or explicit HTTP(S) URL.
    output_dir: New directory for JSON, logs and screenshots. Never reused.
    checks: Optional consumer ``.mjs`` exporting ``default async (page)``.
        Omitting it checks document content and loaded image/font assets.
    browser: Chrome/Chromium executable; autodetected when omitted.
    node: Node.js 22+ executable. No npm dependency or browser download.
    viewport: Positive integer ``(width, height)`` viewport request in pixels.
    timeout: Positive finite deadline for the Node suite, in seconds.
    launch_timeout: Positive finite browser-readiness deadline, in seconds.
    fail_on_console_error: Fail for browser exceptions/error-level logs.
    metadata: Optional finite JSON object supplied by the plugin adapter.

Returns:
    Report dict with status, named checks, provenance and artifact names.

Raises:
    FileExistsError: Output directory exists; it remains untouched.
    ValueError: Invalid inputs before a browser is started.
    BrowserCheckFailed: Launch, test or timeout failure; diagnostics remain
        in ``error.output_dir``. Browser/profile cleanup still runs.

The process uses an ephemeral profile and loopback-only DevTools connection;
it never attaches to a user's running browser. No audio DSP, parameter
mapping or screenshot-similarity threshold is inferred. Kill/crash cannot
execute Python cleanup; ordinary failures, deadlines, Ctrl-C and main-thread
SIGTERM do. See docs/api/browser.md for the JavaScript BrowserPage API.

## dsp_lab.listening.prepare_abx

```python
dsp_lab.listening.prepare_abx(pairs, output_dir, *, answer_key, seed, trials_per_pair=4, metadata=None)
```

Create a fresh local ABX page and a separate private assignment manifest.

``pairs`` is a sequence of dictionaries with distinct string ``id``, optional
participant-visible ``label``, and two source paths ``first``/``second``.
Optional ``first_sha256``/``second_sha256`` must match the source files.
Sources must be existing WAV files. Audio bytes are copied unchanged to
opaque, per-trial filenames; X has a distinct filename even when matching A.

``seed`` is an explicit integer (not a secret); keep it with the answer key.
``trials_per_pair`` must be a positive multiple of four: every pair receives
equal counts of both A/B assignments crossed with both X choices. Trial order
is shuffled reproducibly. The output and answer-key paths must not exist,
and the key must be outside the public output tree. The private key records
source paths, hashes, assignments, seed and finite JSON metadata. The public
page contains no assignment key, hashes, seed or processor identity.

Returns paths/counts; no listener answers are collected by Python. The page
exports choices without grading or identity claims. Developer tools, timing,
source waveforms or access to the key can unblind a technically able listener;
use an independent facilitator and restrict key/source access for formal work.
Missing files raise OSError, bad arguments/identity raise ValueError, and
existing output/key paths raise FileExistsError. Failed preparation retains
its new output directory with failure.json; original captures are untouched.

## dsp_lab.images.FrameLayers

```python
dsp_lab.images.FrameLayers(base: Any, assets: Tuple[Any, ...], placements: Tuple[dsp_lab.images.FramePlacement, ...], frame_count: int, output_pixels: int) -> None
```

Owned, detached images and frozen records for an opaque frame sequence.

``base`` is a Pillow RGBA image; ``assets`` is a tuple of RGBA patch images.
``placements`` contains inclusive frame ranges; ``frame_count`` is positive.
``output_pixels`` counts base pixels plus each unique asset's bounding-box
area, including transparent holes. Images remain mutable Pillow objects:
treat them as read-only to retain exact reconstruction. Inputs are never
borrowed. The caller owns this result and must ``close()`` it, or use it as
a context manager. Separately reconstructed images are owned by the caller.

### dsp_lab.images.FrameLayers.close

```python
close(self) -> None
```

Close the detached base and all unique patch images; safe to repeat.

Input images and independently reconstructed frames are unaffected.
Image operations after closing follow Pillow's closed-image errors.

## dsp_lab.images.FramePlacement

```python
dsp_lab.images.FramePlacement(asset_id: int, x: int, y: int, first: int, last: int) -> None
```

One asset placement, active on inclusive zero-based ``first..last``.

``asset_id`` indexes ``FrameLayers.assets``. ``x`` and ``y`` are integer
pixel offsets from the base's upper-left corner. These frozen records are
produced by ``factor_opaque_frames``; there are no control/SDK semantics.

## dsp_lab.images.factor_opaque_frames

```python
dsp_lab.images.factor_opaque_frames(frames: Iterable[Any], *, max_output_pixels: int, base: Optional[Any] = None) -> dsp_lab.images.FrameLayers
```

Factor equal-size opaque Pillow RGBA frames into exact reusable patches.

``frames`` must contain at least one positive-size, 8-bit RGBA Pillow image;
all alpha bytes must be 255. ``base`` is an optional image with the same
contract and dimensions, defaulting to the first frame. Inputs are read but
never changed or closed. Output images are detached, owned by the returned
``FrameLayers``, and require ``close()`` or context-manager cleanup.

Each pixel's consecutive run of the same non-base RGBA value contributes
to the group for inclusive frame indices ``(first, last)``. Every group
becomes one minimal bounding-box patch with original colors/alpha 255 at
its pixels and (0, 0, 0, 0) everywhere else. Identical patch bitmaps are
deduplicated globally, independent of placement/range. Source-over active
patches onto a fresh base copy reproduces every input byte, with no resize,
quantization, color-space conversion, alpha approximation or file I/O.

``max_output_pixels`` is a required positive Python int (bool rejected).
It bounds the base area plus unique patch bounding-box areas, including
transparent holes. A new unique patch is rejected before its bitmap is
allocated if it would exceed this budget; duplicate placements cost no
additional output pixels. It is not a total-memory or input-size limit:
working arrays are O(width * height), plus O(frame_count) input references
and emitted placement records. There is no full sequence pixel stack.
The caller must independently bound input dimensions/frame count if needed.

Raises TypeError for invalid image/budget types, ValueError for empty frames,
non-RGBA/nonopaque/mismatched images or an exceeded pixel budget. Dependency
ImportError and allocation MemoryError propagate. On any failure newly
created output images are closed; caller input ownership is unchanged.

## dsp_lab.images.reconstruct_frame

```python
dsp_lab.images.reconstruct_frame(layers: dsp_lab.images.FrameLayers, index: int) -> Any
```

Return an owned Pillow RGBA reconstruction at zero-based ``index``.

``layers`` must be an unmodified, open result of ``factor_opaque_frames``.
Active inclusive-range patches are composited source-over onto a detached
base copy. Patch alpha is only 0 or 255, so each output channel is exactly
the base byte or original patch byte; integer alpha rounding is irrelevant.
No files are accessed. The caller must close the returned image.

Raises TypeError for non-FrameLayers input or a non-Python-int/bool index,
IndexError for an index outside ``0..frame_count-1``, and Pillow's ValueError
for closed images. Failed composition closes its new result before raising.

## dsp_lab.cpp.benchmark_programs

```python
dsp_lab.cpp.benchmark_programs(source: pathlib._local.Path, reference_includes, candidate_includes, *, compiler='c++', flags=('-std=c++17', '-O2'), candidate_flags=None, arguments=(), repetitions=5, warmups=1, timeout=120.0) -> dict
```

Time two builds of one finite deterministic workload in serial pairs.

By default include paths select implementations and compiler flags match.
Optional candidate_flags explicitly replaces flags for the candidate only.
Each process runs the complete caller-defined workload. Warmup runs are
discarded; measured pair order alternates reference-first/candidate-first.
Wall seconds include process startup/teardown and OS scheduling. This is
neither per-callback deadline evidence nor target-device CPU utilization.
Do not run concurrent workloads while collecting a benchmark. A positive
speedup does not assert output equivalence: check ``stdout_equal`` and use
an independent functional/audio oracle as well.

Return every measured wall duration/order, per-variant median, relative
median speedup (reference/candidate), stdout hashes, compiler/build/run
provenance. Stdout must be deterministic across all runs of each build;
otherwise raise ValueError. Nonzero exits raise CalledProcessError, and
timeout is seconds per compilation or process. Repetitions must be >=3,
warmups >=0, timeout positive. Scratch binaries/outputs are always removed;
caller source and include trees are never modified. No persistent audio.

## dsp_lab.cpp.cmake_dir

```python
dsp_lab.cpp.cmake_dir() -> pathlib._local.Path
```

Return the directory to pass as -DDSPLab_DIR=... to CMake.

## dsp_lab.cpp.compare_git_revision

```python
dsp_lab.cpp.compare_git_revision(source: pathlib._local.Path, repository: pathlib._local.Path, revision: str, *, source_paths=('include',), include_subdirs=('include',), extra_includes=(), compiler='c++', flags=('-std=c++17', '-O2'), arguments=(), timeout=120.0) -> dict
```

Compare a working tree probe with an immutable Git source revision.

Exports only tracked C/C++ source/header files below ``source_paths`` into
an owned temporary directory. ``include_subdirs`` are relative to both
exported and working roots. ``extra_includes`` supply shared external
dependencies to both builds. No checkout, index, branch or SDK is changed;
no Git network operation is performed. The reference commit must exist
locally. Symlinks/nonregular archive members and escaping paths are rejected.
Returns compare_programs' report plus the full reference commit and exported
source SHA256s. Exceptions and timeouts follow compare_programs; invalid
relative paths raise ValueError. This is source parity at one explicit build
recipe; it is not a vendor-reference or device qualification API.

## dsp_lab.cpp.compare_programs

```python
dsp_lab.cpp.compare_programs(source: pathlib._local.Path, reference_includes, candidate_includes, *, compiler='c++', flags=('-std=c++17', '-O2'), candidate_flags=None, arguments=(), timeout=120.0) -> dict
```

Compile one deterministic probe against two implementations and compare bytes.

``source`` is an absolute/relative C++ source file; each includes iterable
supplies include directories in priority order. ``flags`` and ``arguments``
are argv tokens passed without shell evaluation. The probe writes its
deterministic result stream to stdout and diagnostics to stderr. Each
program runs in an independent scratch directory with identical arguments.
Optional candidate_flags replaces flags for the candidate only.
No gain, latency, polarity or normalization fitting is applied. Stderr is
returned separately. Raises subprocess.CalledProcessError on compile/run
failure and subprocess.TimeoutExpired on timeout (seconds per process).
Temporary sources/binaries/results are removed on success and failure.
Returns equality, byte counts, output and actual binary SHA256s, first differing byte, compiler
version, source hash and build argv. This verifies the supplied probe and
platform, not listening acceptance or arbitrary host/device behavior.

## dsp_lab.cpp.get_include

```python
dsp_lab.cpp.get_include() -> pathlib._local.Path
```

Return the directory to pass to a C++ compiler's -I option.

## dsp_lab.cpp.include_flags

```python
dsp_lab.cpp.include_flags() -> list[str]
```

Return compiler argument tokens for the installed C++ headers.

Pass the returned list directly to a compiler subprocess (never shell-join
it). Paths containing spaces remain one argument. Does not fetch or copy
headers, allocate native state, or require Python in a compiled plugin.

## dsp_lab.cpp.run_mpc_build

```python
dsp_lab.cpp.run_mpc_build(sdk: pathlib._local.Path, arguments: list[str], *, extra_flags=(), optimization=None, target_flags=None)
```

Invoke an external MPC SDK builder with installed headers and explicit flags.

``sdk`` is its checkout directory; ``arguments`` are the builder's argv
tokens including the plugin path. ``extra_flags`` are compiler argv tokens,
appended last after the shared include path. The SDK file is never edited.
Optional optimization is O1/O2/O3/Os/Oz for release only; SDK debug flags
are preserved. The selected release flag is applied after SDK flag assembly.
target_flags optionally maps native/arm32/arm64 to argv sequences appended
only inside the corresponding build method. This allows external objects,
defines and includes to differ by target without changing the SDK checkout.
Values are copied; flags never leak between sequential builds or failures.
External source/object paths and container mounts remain the caller's policy.
Raises ValueError if its COMMON_FLAGS/main/Builder interface is incompatible.
Returns the builder's result; build failures retain the builder's behavior.
This setup-only API imports the user-selected SDK Python code in process.

## dsp_lab.cpp.runtime_mounts

```python
dsp_lab.cpp.runtime_mounts(mounts) -> list
```

Return SDK-style (host, guest) mounts including installed runtime headers.

Existing mounts are retained; the explicit header mount maps to
/dsp-lab-include and longest host paths come first for nested-path
translation. The input iterable is not mutated. No container is started and
no directory is copied. Intended for builders that mount external include
directories when compiling inside Docker/Podman.

## dsp_lab.cpp.vital_include_flags

```python
dsp_lab.cpp.vital_include_flags(framework_dir: pathlib._local.Path) -> list[str]
```

Validate an explicit external Vital pin and return compiler argv tokens.

``framework_dir`` contains upstream ``poly_values.h``. The installed source
lock fixes its origin/revision and SHA256; missing or different bytes raise
ValueError before compilation. No file is downloaded, copied or modified.
The returned opt-in, exact-header and system-include tokens are passed as a
list to a compiler; use shlex.join only when a shell recipe is unavoidable.
They add the optional GPL-3.0-or-later dependency to the consuming binary;
see docs/VITAL_RUNTIME.md for arithmetic and distribution contracts. This
setup-only check neither selects a processing stage nor alters FP flags.

## dsp_lab.cmsis.compile_f32

```python
dsp_lab.cmsis.compile_f32(source, output, **kwargs)
```

Compile the f32 FIR kernels; see compile_fir for build policies.

## dsp_lab.cmsis.compile_f64

```python
dsp_lab.cmsis.compile_f64(source, output, **kwargs)
```

Compile the f64 FIR kernels; see compile_fir for build policies.

## dsp_lab.cmsis.compile_fir

```python
dsp_lab.cmsis.compile_fir(source, output, *, sample_type='f64', **kwargs)
```

Compile explicit pinned sources, never fetch or modify them.

sample_type is f32 or f64. compiler and flags are argv sequences; neon and
loop_unroll are explicit booleans. expected_revision verifies Git HEAD.
The returned defines/includes must also be used by the C++ consumer.
Output must be fresh. Diagnostics/source/object hashes remain in build.json
on success or failure; caller owns eventual artifact cleanup.

## dsp_lab.firmware.words.WordFormat

```python
dsp_lab.firmware.words.WordFormat(storage_bytes: int, payload_bits: int, byteorder: str, signed: bool = False, bit_offset: int = 0) -> None
```

Describe storage bytes, meaningful payload bits, byte order and signedness.

For example, a 24-bit DSP may use three packed bytes on disk or a 24-bit
payload in a four-byte debugger slot. These are distinct explicit formats.
Padding bits must be zero; bit_offset selects low padding before the
payload. Signedness applies to the payload, not its storage slot.

## dsp_lab.firmware.words.WordReader

```python
dsp_lab.firmware.words.WordReader(data: bytes, format: dsp_lab.firmware.words.WordFormat, *, base_address: int = 0, address_step: int = 1)
```

Read words by index or address without allocating an entire decoded snapshot.

``base_address`` is the address of index zero; ``address_step`` is the
number of address units occupied by each word. Indexing validates the
selected payload. Use ``decode_words`` when every word must be validated.

### dsp_lab.firmware.words.WordReader.word_at

```python
word_at(self, address: int) -> int
```

Read a processor address, rejecting misalignment and out-of-image access.

## dsp_lab.firmware.words.decode_words

```python
dsp_lab.firmware.words.decode_words(data: bytes, format: dsp_lab.firmware.words.WordFormat, *, expected_words=None) -> list
```

Decode and validate every word; optionally require an exact word count.

## dsp_lab.firmware.words.encode_words

```python
dsp_lab.firmware.words.encode_words(values: Iterable[int], format: dsp_lab.firmware.words.WordFormat) -> bytes
```

Encode signed/unsigned payloads with zero storage padding and explicit endianness.

## dsp_lab.firmware.words.read_hex_words

```python
dsp_lab.firmware.words.read_hex_words(text: str, *, word_bits: int) -> list
```

Parse whitespace-separated hexadecimal words and validate their unsigned width.

## dsp_lab.firmware.words.sign_extend

```python
dsp_lab.firmware.words.sign_extend(value: int, bits: int) -> int
```

Interpret an unsigned ``bits``-wide payload as a signed two's-complement value.

## dsp_lab.firmware.containers.Chunk

```python
dsp_lab.firmware.containers.Chunk(tag: bytes, header_offset: int, payload_offset: int, payload: bytes) -> None
```

One decoded header with absolute byte offsets and an uninterpreted payload.

## dsp_lab.firmware.containers.ChunkSpec

```python
dsp_lab.firmware.containers.ChunkSpec(tag_bytes: int = 4, length_bytes: int = 4, byteorder: str = 'big', alignment: int = 1, length_includes_header: bool = False) -> None
```

Describe a tag/length header and payload alignment, without assuming IFF.

Alignment is relative to the supplied ``start`` position. Length fields
describe payload bytes unless ``length_includes_header`` is selected.
Container magic, model names and section meanings belong to the caller.

## dsp_lab.firmware.containers.iter_chunks

```python
dsp_lab.firmware.containers.iter_chunks(data: bytes, *, spec: dsp_lab.firmware.containers.ChunkSpec = ChunkSpec(tag_bytes=4, length_bytes=4, byteorder='big', alignment=1, length_includes_header=False), start: int = 0, end=None) -> Iterator[dsp_lab.firmware.containers.Chunk]
```

Yield bounded chunks, rejecting incomplete headers, payloads and padding.

## dsp_lab.firmware.containers.iter_record_payloads

```python
dsp_lab.firmware.containers.iter_record_payloads(data: bytes, *, record_size: int, payload_offset: int, payload_size: int, trailer_bytes: int = 0)
```

Yield ``(index, record_offset, payload)`` for a caller-described fixed record.

Counter fields, record identifiers and checks belong in the device adapter.
A fixed trailer may be excluded explicitly; partial records are rejected.

## dsp_lab.firmware.memory.MemoryDifference

```python
dsp_lab.firmware.memory.MemoryDifference(space: str, address: int, before: Optional[int], after: Optional[int]) -> None
```

One changed word; None means the address is absent from that image.

## dsp_lab.firmware.memory.SparseMemory

```python
dsp_lab.firmware.memory.SparseMemory(*, word_bits: int, spaces)
```

Store unsigned words in caller-named address spaces with explicit write policy.

### dsp_lab.firmware.memory.SparseMemory.diff

```python
diff(self, other)
```

Return ordered changed addresses; compare words exactly without numeric fitting.

### dsp_lab.firmware.memory.SparseMemory.read

```python
read(self, space: str, address: int, count: int, *, fill=None, address_step: int = 1) -> list
```

Read consecutive words; missing addresses raise KeyError unless fill is supplied.

### dsp_lab.firmware.memory.SparseMemory.to_dict

```python
to_dict(self) -> dict
```

Return a detached dictionary suitable for a caller's existing report format.

### dsp_lab.firmware.memory.SparseMemory.write

```python
write(self, space: str, address: int, values, *, overlap: str = 'error', address_step: int = 1) -> list
```

Atomically write consecutive addresses; return addresses already present.

``error`` rejects every overlap, ``replace`` overwrites it, and ``verify``
permits only identical existing words. A rejected write changes nothing.
address_step selects the spacing between words (for example, four byte
addresses per word). Routing, packed commands and entry points stay in
the adapter.

## dsp_lab.firmware.traces.compare_traces

```python
dsp_lab.firmware.traces.compare_traces(reference, candidate, *, fields, atol=0.0, rtol=0.0, max_differences=20)
```

Compare selected numeric fields at matching record indices.

Defaults compare integer/register words exactly, without float conversion.
Nonzero atol/rtol explicitly enable approximate comparison. Missing fields,
nonfinite values and unequal record counts are errors, not skipped records.

## dsp_lab.firmware.traces.read_jsonl_trace

```python
dsp_lab.firmware.traces.read_jsonl_trace(path)
```

Read nonempty JSON-object lines; field meanings remain part of the caller's schema.

## dsp_lab.firmware.backends.base.Architecture

```python
dsp_lab.firmware.backends.base.Architecture(name: str, word_bits: int, address_step: int = 1) -> None
```

Describe instruction words and how their indices advance processor addresses.

## dsp_lab.firmware.backends.base.BackendRegistry

```python
dsp_lab.firmware.backends.base.BackendRegistry()
```

Register decoder factories explicitly, with opt-in installed-plugin discovery.

### dsp_lab.firmware.backends.base.BackendRegistry.create

```python
create(self, name, **options)
```

Construct a registered backend with its documented backend-specific options.

### dsp_lab.firmware.backends.base.BackendRegistry.load_entry_points

```python
load_entry_points(self, *, group='dsp_lab.disassemblers')
```

Load explicitly requested installed factories from the standard entry-point group.

Optional plugins are ordinary installed Python code. Discovery is never
performed just by importing DSP Lab or constructing a registry.

### dsp_lab.firmware.backends.base.BackendRegistry.names

```python
names(self)
```

Return registered names without instantiating or importing optional tools.

### dsp_lab.firmware.backends.base.BackendRegistry.register

```python
register(self, name, factory, *, replace=False)
```

Add a callable factory; reject accidental duplicate backend names.

## dsp_lab.firmware.backends.base.DisassemblerBackend

```python
dsp_lab.firmware.backends.base.DisassemblerBackend(*args, **kwargs)
```

Implement this batch interface to add a processor without changing DSP Lab.

A backend may use a Python library, a native extension, or one external tool
invocation. It owns decoding; the common driver checks input coverage and
address accounting. Listings are candidates, not proof of executable code.

### dsp_lab.firmware.backends.base.DisassemblerBackend.disassemble

```python
disassemble(self, words: Sequence[int], *, base_address: int) -> Iterable[dsp_lab.firmware.backends.base.Instruction]
```



## dsp_lab.firmware.backends.base.HexWordBackend

```python
dsp_lab.firmware.backends.base.HexWordBackend(*, word_bits=8, address_step=1)
```

Produce a lossless raw-word listing when instruction semantics are unavailable.

### dsp_lab.firmware.backends.base.HexWordBackend.disassemble

```python
disassemble(self, words, *, base_address)
```



## dsp_lab.firmware.backends.base.Instruction

```python
dsp_lab.firmware.backends.base.Instruction(address: int, words: tuple, text: str) -> None
```

One listing record, including the exact input words consumed by the decoder.

## dsp_lab.firmware.backends.base.disassemble

```python
dsp_lab.firmware.backends.base.disassemble(words, backend: dsp_lab.firmware.backends.base.DisassemblerBackend, *, base_address: int = 0)
```

Yield validated instructions; reject invented words, gaps and incomplete coverage.

The backend's address_step defines address units independently of storage
byte width. No device memory map, entry point or firmware version is assumed.
Consume the iterator fully to validate coverage of the complete input.

## dsp_lab.firmware.backends.command.JsonCommandBackend

```python
dsp_lab.firmware.backends.command.JsonCommandBackend(*, architecture: dsp_lab.firmware.backends.base.Architecture, command, timeout=30)
```

Adapt a process that reads one JSON request and writes an instruction list.

Request keys: schema_version, architecture, word_bits, address_step,
base_address and words. Response: a JSON list of objects with address, words
and text. Diagnostics belong on stderr; argv is executed without a shell.

### dsp_lab.firmware.backends.command.JsonCommandBackend.disassemble

```python
disassemble(self, words, *, base_address)
```



## dsp_lab.firmware.backends.dsp56300.Dsp56300Backend

```python
dsp_lab.firmware.backends.dsp56300.Dsp56300Backend(*, executable, timeout=30)
```

Run a compiled DSP56300 driver once, with temporary word input and explicit base.

Build the packaged driver against the optional upstream DSP56300 library.
The backend does not identify models, reconstruct containers or infer code
entry points. Those decisions belong to a device adapter.

### dsp_lab.firmware.backends.dsp56300.Dsp56300Backend.disassemble

```python
disassemble(self, words, *, base_address)
```



## dsp_lab.firmware.backends.dsp56300.driver_source

```python
dsp_lab.firmware.backends.dsp56300.driver_source() -> pathlib._local.Path
```

Return the packaged C++ wrapper source to build with the upstream disassembler.

## dsp_lab.firmware.suite56.parse_suite56_registers

```python
dsp_lab.firmware.suite56.parse_suite56_registers(response, *, required)
```

Parse one fresh response, requiring every explicitly named register.

``response`` is raw bytes (Latin-1) or text. ``required`` is a nonempty
iterable of distinct lowercase register names. Return observed hexadecimal
register values as ints. Missing, duplicate, out-of-range fields or unknown
required names raise ValueError; no zero defaults or cross-response merging.
ANSI controls are stripped. Accumulator extensions are 8 bits; other
supported registers are bounded to 24 bits. A complete valid response says
nothing about whether it reflects the requested fixture: verify readback.

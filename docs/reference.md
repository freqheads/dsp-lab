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

## dsp_lab.metrics.harmonic_levels

```python
dsp_lab.metrics.harmonic_levels(audio, frequency, sample_rate, *, start_frame=0, stop_frame=None, max_harmonics=10, min_frames=0, channel=0)
```

Measure windowed harmonic amplitudes in dB for a caller-selected region.

frequency/sample_rate are Hz; start_frame/stop_frame are sample indices.
The channel, minimum region length, and harmonic count are caller policy.
Harmonics at or above Nyquist are omitted; short regions return an empty list.

## dsp_lab.metrics.harmonic_profile

```python
dsp_lab.metrics.harmonic_profile(audio, frequency, sample_rate, *, max_harmonics=10, channel=0, amplitude_floor=1e-06)
```

Measure absolute levels and phase relationships of a periodic component.

audio is finite (frames, channels), at least 16 frames; frequency and
sample_rate are positive Hz with frequency below Nyquist. The caller must
establish the fundamental and stationarity. A grain/formant dominant peak
is not automatically a fundamental. max_harmonics is a positive integer;
harmonics at or above Nyquist are omitted. amplitude_floor is a positive
linear amplitude reliability floor, not a matching tolerance.

Returns one dict per harmonic: harmonic, amplitude_dbfs, phase_radians,
level_relative_fundamental_db and shape_phase_radians. Unreliable phases
and ratios are None. shape_phase_radians is wrapped phi_h - h*phi_1, which
removes a constant time origin analytically for a stationary periodic
waveform. It is NOT a fitted audio shift or a waveform-similarity score.
Raw levels and absolute phases remain available; caller audio is untouched.
Hann-windowed projections can be unreliable for short/inharmonic/drifting
signals even above the floor; no stationarity or acceptance is inferred.

## dsp_lab.metrics.phase_evolution

```python
dsp_lab.metrics.phase_evolution(audio, sample_rate, *, carrier_hz, band_hz, window_frames, hop_frames, channel, window, amplitude_floor, start_frame=0, stop_frame=None)
```

Measure carrier-relative phase evolution without fitting or aligning audio.

audio is real finite (frames, channels); rate/carrier/band endpoints are Hz.
Select an explicit channel, region, window ('hann' or 'boxcar'), positive
linear amplitude_floor, window_frames >=16 and hop_frames >=1. Complete
windows only are measured; an incomplete tail is counted but not padded.
Each window is demeaned and projected on a fixed cosine/sine carrier about
its sample-center (start + (window_frames-1)/2). phase_radians is that raw
carrier-centered phase, with cosine phase0; residual_phase_radians removes
only the declared carrier's advance from frame0. Caller audio is untouched.

band_hz=(low,high), with 0<low<carrier<high<Nyquist, is a DECLARED component
frequency bound, NOT a band-pass filter or a fitted/selected frequency.
Projections include leakage/interference and attenuate off-carrier signals
according to the window response. The caller must establish an isolated
component and suitable window/band; a grain/formant peak need not be f0.
Above-floor amplitude alone does not establish reliability or stationarity.

Returns policy plus rows with window bounds, real/imaginary quadrature
projection, amplitude, phase and adjacent
principal residual_phase_increment_radians. principal_frequency_hz equals
carrier + increment/(2*pi*hop_seconds); phase_rate_hz/period_frames are
supplied only when the declared band lies STRICTLY inside carrier +/-
rate/(2*hop) and that principal rate lies inside the band. This is an
interval-average phase rate, including any phase jump, not an instantaneous
frequency or reset detector. Other rates separated by rate/hop are aliased;
actual band violations, jumps or multi-component beating can be ambiguous
even when the declared bound is safe. No alternate unwrap branch is chosen.

accumulated_principal_residual_radians sums principal increments; it is NOT
a uniquely unwrapped physical phase. Constant phase offsets change raw
phases but cancel from increments for an isolated resolved component.
Windows at/below amplitude_floor have None phases/rates. Gaps break the
accumulation into separately numbered segments; no phase bridges a gap.
Invalid/nonfinite geometry, policy, audio or projection raises ValueError.
There is no normalization, timing/pitch/gain fit or fidelity verdict.

## dsp_lab.metrics.rms

```python
dsp_lab.metrics.rms(audio, *, dtype=None)
```

Measure linear RMS; dtype lets the caller explicitly choose accumulation precision.

## dsp_lab.metrics.spectral_peak

```python
dsp_lab.metrics.spectral_peak(audio, sample_rate, low_hz, high_hz, *, channel=0, oversampling=8, amplitude_floor=1e-12)
```

Measure the strongest Hann-windowed peak within an explicit Hz band.

audio has shape (frames, channels), with at least 16 finite frames. The
positive search band must end below Nyquist. oversampling is an integer
FFT zero-padding factor from 1 to 32; it does not add signal information.
DC is removed for this measurement only. A three-bin log-parabolic
interpolation refines an interior peak; boundary peaks are not refined.

Returns frequency_hz (or None for silence), amplitude_dbfs, edge_peak,
bin_spacing_hz and observation_seconds. Silence means every demeaned input
sample is at or below the positive linear amplitude_floor. amplitude_dbfs
is the interpolated Hann amplitude estimate, not an acceptance criterion.
Peak frequency is not necessarily fundamental frequency: the caller must
choose a justified band and qualify weak/absent fundamentals, modulation
and mixtures. edge_peak marks a search-boundary result requiring review.

Does not align, resample or modify caller audio and does not infer a match.
Invalid geometry, nonfinite input or a band with no FFT bins raises
ValueError. Sub-bin precision must be qualified for the measured material.

## dsp_lab.metrics.spectral_peak_track

```python
dsp_lab.metrics.spectral_peak_track(audio, sample_rate, low_hz, high_hz, *, window_frames, hop_frames, channel=0, oversampling=8, amplitude_floor=1e-12)
```

Measure bounded spectral peaks in complete caller-sized sliding windows.

Uses spectral_peak with identical band/channel/padding/floor policy for
every window. Returns a list of measurement dicts with start_frame and
center_seconds. Incomplete final windows are excluded; a signal shorter
than window_frames raises ValueError. No automatic search-band tracking,
temporal smoothing, phase alignment, silence replacement or drift fit is
applied. The caller interprets frequency changes and search-edge flags.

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

## dsp_lab.campaign.completed_cases

```python
dsp_lab.campaign.completed_cases(function, cases, jobs=2)
```

Yield results as bounded independent cases finish, propagating worker errors.

function owns each case's settings, files, and validation. Consumers choose
IDs, output directories, result ordering, retry/resume policy and summaries.
Keep benchmark timing separate from concurrently executed workloads.

## dsp_lab.inspection.inspect_binary

```python
dsp_lab.inspection.inspect_binary(path, mode='symbols', tool=None)
```

Run an installed symbol/disassembly tool against one executable file.

mode chooses an nm-compatible symbol reader or objdump-compatible -d output.
No shell is involved. Return the exact command, executable digest and tool
output; architecture-specific interpretation remains with the consumer.

## dsp_lab.cpp.cmake_dir

```python
dsp_lab.cpp.cmake_dir() -> pathlib._local.Path
```

Return the directory to pass as -DDSPLab_DIR=... to CMake.

## dsp_lab.cpp.get_include

```python
dsp_lab.cpp.get_include() -> pathlib._local.Path
```

Return the directory to pass to a C++ compiler's -I option.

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

# Use DSP Lab

Run `dsp-lab --help` or `dsp-lab COMMAND --help` for all flags. Every command is
also available as `python -m dsp_lab COMMAND`.

## Generate deterministic input

```sh
dsp-lab probes focus-v1 work/focus-input
dsp-lab probes fatstack-v1 work/fatstack-input --name noise
```

`focus-v1` preserves 22 original three-second, 48 kHz stereo float32 probes:
tones, stepped tones, multitone, noise, bursts, and asymmetric stereo.
`fatstack-v1` preserves 19 original three-second, 44.1 kHz float32 probes:
sines, a logarithmic sweep, amplitude steps, and seeded stereo noise.
The profiles retain original random-number ordering and fades. They have
separate names because changing those details invalidates historical captures.
Exports are explicit and can replace same-named probe files. Pick a fresh output
location when preserving an experiment. Validators can call `probe(name)` to
process a single fixture without writing audio.

## Render and capture

For a VST3/AU effect, install `analysis,host` and create a JSON object with exact
host parameter names and values. Enum strings can contain significant spaces.

```sh
dsp-lab capture-effect /absolute/path/Effect.vst3 work/focus-input/noise.wav \
  --settings settings.json --plugin-name 'Component name' \
  --sample-rate 48000 --block 128 --output work/reference-001
```

Omit `--plugin-name` for a single-component bundle. Default block size is 512.
The input must be finite stereo float32 at the requested sample rate. Parameter
readback is checked; a rounded host display may require a plugin-specific raw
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
channelwise windowed spectral magnitude error. The PCM comparison keeps
Virion's original clipping threshold (`1 - 2^-15`) for compatibility.
Undefined correlation/SNR for silence is JSON `null`. At least 1024 overlapping
frames are required. Metrics do not constitute a compatibility verdict.

Use `--offset-frames N` only for a measured uncompensated delay. A positive
value means the candidate arrives later; comparison trims its start and the
reference's end. Default offset is zero. No gain/polarity fit or automatic
alignment is applied. FATSTACK's existing adapter deliberately retains its
historical cross-correlation alignment and harmonic report; those metrics are
separate from this explicit-offset comparison.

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

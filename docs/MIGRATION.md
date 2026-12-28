# Initial extraction and compatibility

DSP Lab 0.1.0 extracts shared mechanisms from these exact source revisions:

| Source repository | Baseline commit |
| --- | --- |
| `fatstack-mpc` | `595f362f943de1eaccaa604bb067921ba79ba4c0` |
| `focus-dynamics-mpc` | `73e874ff2cffcd276c5b17f0ade8c706b7f84431` |
| `virion-mpc` | `257184710384c6f64b289fa2d14376a2631f57c2` |
| `voxshift-mpc` | `863a9cc4d96eadc1d1fa304ddde2813e91405f86` |

Source repositories are under https://github.com/freqheads/. FreqHeads MIT
notices are retained in the distribution. Virion source was supplied by the same
owner for this extraction; its repository did not contain a root license file
at the recorded baseline. This package's license applies to the shared source
published here and does not relicense firmware or third-party dependencies.

## Current boundary (1.1.0)

The first extraction was refined to keep all plugin-specific configuration and
tests in their source repositories. DSP Lab contains generic mechanisms:

| Mechanism | Shared module |
| --- | --- |
| Temporary workspaces, indexed-audio checks, SDK WAV validation | `workspace`, `hygiene`, `sdk_audio` |
| Time axes, tones, noise, sweeps, fades, level windows and stereo assembly | `signals` |
| WAV format validation and PCM24 encoding | `audio`, `pcm` |
| Scalar metrics, correlation alignment, harmonics and configurable spectral bands | `metrics` |
| Generic explicit-offset stereo comparison/report | `waveform` |
| Host loading, raw float32 transport and message pumping | `hosts`, `messages` |
| Explicit MIDI event encoding | `midi` |
| Capture provenance, hashes and atomic reports | `capture`, `provenance` |
| Bounded independent case execution | `campaign` |
| Read-only platform symbol/disassembly tool invocation | `inspection` |

FATSTACK and Focus keep their named probes, numeric settings, band choices,
analysis windows, report naming and acceptance thresholds in `tools/compare.py`,
composing shared signal/measurement functions. Virion keeps its fixture patches,
bend-range selection, firmware setup, campaign definitions and reference criteria
in its comparison adapters. All plugin-specific tests remain in those projects.
DSP Lab's tests use generic synthetic arrays and host doubles; they do not
contain plugin patches, named fixture profiles or plugin-specific expectations.

Target-specific binary reconstruction, debug addresses, firmware boot, SDK
volatile-parameter identities, DSP research and archived evidence also remain
with their plugins. VoxShift retains its Little AlterBoy/native comparison harness, selected probe
recipes and plugin-specific tests while importing generic signal, transport,
provenance and measurement functions.

Compatibility entry points and capture policies are retained. New capture
manifests identify DSP Lab. No reference audio, binaries, firmware, or dense
sample arrays are moved into the shared repository. Earlier tags remain
historical snapshots; consumers select explicit release commits.

Validation compares every original plugin probe, legacy metric dictionaries,
MIDI bytes, PCM output and native renderer transport against the original source,
then runs the consuming plugin's own tests. Shared tests exercise only generic
API behavior and failure paths.

## Firmware/C++ extension in 1.1

Firmware storage/word decoding, bounded chunk/record iteration, generic sparse
memory writes and sign extension now have public processor-neutral APIs.
Virion's research scripts delegate these mechanics while retaining their Virus
container rules, loader opcodes, addresses, table identities and tests locally.
The processor-only DSP56300 driver is packaged as an optional backend; Virion's
previous source path forwards to it. Other chips register another decoder
without changing the shared readers, memory or trace APIs.

C++17 headers and CMake targets expose the same word/storage concepts without
a Python runtime. Runnable examples, generated API docs/index and the backend
protocol schemas document integration for projects outside FreqHeads.

## Parameterized runtime DSP extraction

The runtime C++ kernels were extracted from original FreqHeads implementations:
FATSTACK `ab6db95` (Float/FMA filter, smoothing, compressor and soft clipping),
Focus DX `fcb4798` (FFT butterflies, grouped filter arithmetic, gain-envelope law
and archived lookahead limiter), Virion `b497c61` (fractional delay, transposed
biquad and double smoothing), and VoxShift `a6bdc5f` (FFT, rational drive, DC
blocking and dry delay). Full immutable source IDs live in each consumer's
`tests/runtime_reuse.py`; shared algorithms contain no vendor plugin binaries,
firmware, measured coefficient tables or captured audio. Retain consumer
copyright/license notices. FATSTACK's fastapprox implementation and BSD notice
stay in FATSTACK and are supplied through math callbacks; they are not copied
into the MIT runtime. Sound-specific signal chains and coefficient design stay
with each plugin. See [the API and compatibility contracts](RUNTIME_DSP.md).

## Local input and completed tar mechanisms

The standard-library `paths` and `tar_io` mechanisms were extracted from
Virion `2de4e2e1682ce37e439e33eb1583eb8f366ac40b`
(`comparison/user_preset_corpus.py` and `comparison/mpc_user_preset_snapshot.py`).
Their generic path qualification, archive validation, selected extraction and
owned cleanup now accept explicit consumer policy. Receipt schemas, source
identities, device acquisition and preset parsing stay in the consumer. Existing
MIT licensing is retained; no private presets, firmware, capture audio or vendor
implementation is included. Shared failure tests use synthetic archives.

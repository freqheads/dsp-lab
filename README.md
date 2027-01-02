# FreqHeads DSP Lab

Optional POSIX interactive-tool transport and strict Suite56 register parsing are documented in [the terminal guide](docs/api/terminal.md). Supply your own runtime and licensed simulator; neither is bundled or installed. Try `python examples/terminal_registers.py` for a synthetic example.

For offline log audits, [terminal literal provenance](docs/api/terminal_literals.md) supplies explicit presentation normalization, source ranges and ordered anchored matches inside caller-selected command spans.

Generate repeatable audio, capture plugin output, compare renders, and analyze
binary words, memory images and processor listings through reusable Python and
C++ interfaces. DSP Lab works independently of any plugin project or organization.
FATSTACK, Focus DX, Virion and VoxShift are examples of its consumers. Installing a
released plugin on your MPC or in a DAW does not require DSP Lab.

For an explicit optional SIMD experiment, the [Vital adapter](docs/VITAL_RUNTIME.md)
adds four-lane float interpolation using an externally supplied, pinned GPL
header. Default runtime builds retain their existing dependency and license scope.

## Install

Use Python 3.9 or newer and Git. The Python package needs no C++ build; native helpers are optional.

```sh
git clone https://github.com/freqheads/dsp-lab.git
cd dsp-lab
python3 -m venv .venv
source .venv/bin/activate
python -m pip install '.[analysis,midi]'
dsp-lab --version
```

On Windows, activate with `.venv\Scripts\Activate.ps1`. To host VST3/AU effects,
also install `python -m pip install '.[host]'` and your own plugin. Hosting uses
Pedalboard 0.9.26; available plugin formats depend on the operating system.

For a plugin checkout, install its `requirements-dsp-lab.txt` instead. It pins
the exact shared implementation used by that plugin's experiments.

## Try a comparison

Create one parameterized stereo float32 tone at 48 kHz, then compare it with itself:

```sh
dsp-lab signal tone work/input/tone.wav --frequency 1000 --level-db -12
dsp-lab compare work/input/tone.wav work/input/tone.wav \
  --format float32 --output work/identity.json
```

The JSON report includes residual level, correlation, spectral and envelope
errors, input hashes, and the DSP Lab version. The identical file has a residual
of -240 dBFS, the report's numeric floor. Comparisons apply no gain fitting,
normalization, or automatic time shift. A metric is evidence about that probe,
not proof that two plugins sound identical.

## Capture an effect

Create `settings.json` containing the parameter names and values advertised by
your plugin; `{}` uses its defaults. Then run:

```sh
dsp-lab capture-effect /absolute/path/YourEffect.vst3 work/input/tone.wav \
  --settings settings.json --output work/capture
dsp-lab compare work/input/tone.wav work/capture/output.wav \
  --format float32 --output work/capture/comparison.json
```

Each capture uses a fresh instance and a new directory. Its manifest records
settings/readback, input and plugin hashes, block size, sample rate, reset and
host latency behavior. Use the plugin repository's adapter for instruments,
firmware startup, special parameter conversions, and native engine comparisons.

## Reuse runtime DSP (C++17)

The header-only audio runtime shares FFT, filter, smoothing, delay, compressor,
clipper and limiter mechanisms with explicit numerical/behavior policies.
It also provides an exact two-lane signed32 widening dot product with explicit
overflow preconditions and a portable/AArch64 NEON implementation.
Link `DSPLab::runtime` or include `<dsp_lab/runtime.hpp>`. The
[runtime API reference](docs/RUNTIME_DSP.md) documents every block, parameter,
state/reset rule and latency, with examples and verification commands.
Plugins retain their sound-specific signal chains and tuning. Compiled plugins
have no DSP Lab/Python runtime dependency.

An optional [CMSIS-DSP AArch64 backend](docs/CMSIS_DSP.md) provides compiled
block biquads and float multiplication. It requires an explicit dependency and
backend/arithmetic choice; portable defaults and existing consumers stay intact.

Checked [accumulator arithmetic and explicit status](docs/RUNTIME_DSP.md#explicit-accumulator56-arithmetic-and-status)
and [logical accumulator operations](docs/RUNTIME_DSP.md#logical-operations-on-accumulator-middle-words)
add raw56/status results with documented modes, sticky flags and bounded MAC
admission; actual caller status remains an explicit input.
The [variable left-shift status helper](docs/RUNTIME_DSP.md#variable-left-shift-with-actual-status)
adds complete raw56/SR24 results for all64 variable counts while preserving the
existing bounded shift APIs.

The [accumulator-pair transfer growth classifier](docs/RUNTIME_DSP.md#accumulator-transfer-growth-terms-from-an-actual-pair)
returns separate terms from two actual full-status snapshots. Missing or
inconsistent context rejects; instruction participants and sticky-S policy
remain the caller's responsibility.

## Reuse scalar UI preview geometry (C++17)

Optional display storage can use [`rt_resource.hpp`](docs/RT_RESOURCE.md): a
worker allocates, publishes and reclaims one generation while a real-time reader
borrows it through a bounded lease. Reader acquisition never retries, allocates
or deletes storage. The guide documents actor, lifetime and teardown requirements.

The allocation-free `<dsp_lab/ui_scalar_widgets.hpp>` helper computes scalar
meter-cap and bottom-up ColourBar rectangles, with explicit pixel rounding,
inset, minimum-fill and clipping policies. The
[scalar widget API](docs/UI_SCALAR_WIDGETS.md) documents the contract and example.
It has no graphics, image-cache or audio dependency. The older
[`ui_plotter.hpp`](docs/UI_PLOTTER.md) remains generic mathematical geometry;
its earlier MPC scalar-widget interpretation is superseded because native MPC
Plotter needs vector data. These helpers do not implement host transport or
qualify hardware rendering.

For spatial display smoothing, `<dsp_lab/ui_spectrum.hpp>` applies an explicit
weighted-neighbor kernel to caller-owned scalar arrays. The
[spectrum display API](docs/UI_SPECTRUM.md) documents boundary handling, buffer
ownership and finite-input policies. Consumers choose their kernel, bin layout,
power/dB conversions and display floor. It adds no temporal smoothing or image cache.

## Firmware and C++ quick starts

```sh
python examples/firmware_workflow.py --output /tmp/dsp-lab-firmware-demo
python examples/custom_chip.py
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_words.cpp -o /tmp/dsp-lab-words
/tmp/dsp-lab-words
```

These examples use synthetic data and no device firmware. A new processor plugs
into a documented backend interface; device formats and address maps remain in
its adapter. [CMake-only builds](docs/CPP.md) support C++ users without Python.

## Guides

- [Paired CPU timing](docs/api/benchmark.md): raw native wall/process-CPU batches,
  explicit ABBA ordering and unfiltered descriptive statistics.
- [Browser preview checks](docs/BROWSER_CHECKS.md): reusable Chrome lifecycle,
  interactions, screenshots and reports with plugin-owned assertions.
- [Browser API](docs/api/browser.md): Python and JavaScript contracts.
- [Comparison objectives](docs/COMPARISON_OBJECTIVES.md): define timing, inputs,
  measurements and acceptance before calling a result a match.
- [API guide](docs/API.md), [complete reference](docs/reference.md), and [machine-readable index](docs/api-index.json).
- [Runnable examples](examples/README.md): audio, firmware, custom decoder and C++ workflows.
- [Firmware/backend guide](docs/FIRMWARE.md): generic analysis and processor extensions.
- [Runtime DSP API reference](docs/RUNTIME_DSP.md): reusable audio blocks, policies, parameters and contracts.
- [Worker-owned real-time resources](docs/RT_RESOURCE.md): bounded leases and deferred reclamation.
- [Scalar UI widgets](docs/UI_SCALAR_WIDGETS.md): meter-cap and ColourBar reference rectangles.
- [Generic line/fill geometry](docs/UI_PLOTTER.md): compatibility helper; not an MPC scalar Plotter model.
- [Spectrum display smoothing](docs/UI_SPECTRUM.md): stateless weighted neighbors with explicit edge policy.
- [C++ guide](docs/CPP.md): header API, include paths, CMake and optional decoder driver.

- [Build and installation](docs/BUILD_INSTALL.md): environments, optional packages, wheels, upgrades, troubleshooting.
- [Usage](docs/USAGE.md): probes, captures, comparisons, temporary audio, binary inspection, and experiment APIs.
- [Plugin integrations](docs/PLUGINS.md): where to run each project's existing commands.
- [Agent skill](SKILL.md): repository-specific guidance for agents using or improving these tools.
- [Developer guide](docs/DEVELOPING.md): architecture, tests, contributions, and releases.
- [Migration and source provenance](docs/MIGRATION.md): extracted implementations and compatibility boundaries.

DSP Lab includes no reference plugin binaries, firmware, presets, or captured
reference audio. [MIT license](LICENSE).

The C++ runtime also provides [bounded integer event clocks](docs/RUNTIME_DSP.md#bounded-integer-event-clocks) with explicit caller time, stable event ordering, fixed capacity and transactional advance.


The C++ runtime provides a [fixed-capacity single-owner FIFO](docs/RUNTIME_DSP.md#fixed-capacity-single-owner-fifo) with explicit snapshots, drop-newest overflow and copyable inline state.

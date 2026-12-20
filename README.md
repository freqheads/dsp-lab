# FreqHeads DSP Lab

Generate repeatable audio probes, capture plugin output, compare renders, and run
experiments with the same tools across FATSTACK, Focus DX, Virion, and VoxShift.
DSP Lab is for people measuring and developing audio plugins. Installing a
released plugin on your MPC or in a DAW does not require DSP Lab.

## Install

Use Python 3.9 or newer and Git. No C++ build is needed for DSP Lab itself.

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

## Guides

- [Browser preview checks](docs/BROWSER_CHECKS.md): reusable Chrome lifecycle,
  interactions, screenshots and reports with plugin-owned assertions.
- [Browser API](docs/api/browser.md): Python and JavaScript contracts.
- [Comparison objectives](docs/COMPARISON_OBJECTIVES.md): define timing, inputs,
  measurements and acceptance before calling a result a match.

- [Build and installation](docs/BUILD_INSTALL.md): environments, optional packages, wheels, upgrades, troubleshooting.
- [Usage](docs/USAGE.md): probes, captures, comparisons, temporary audio, binary inspection, and experiment APIs.
- [Plugin integrations](docs/PLUGINS.md): where to run each project's existing commands.
- [Agent skill](SKILL.md): repository-specific guidance for agents using or improving these tools.
- [Developer guide](docs/DEVELOPING.md): architecture, tests, contributions, and releases.
- [Migration and source provenance](docs/MIGRATION.md): extracted implementations and compatibility boundaries.

DSP Lab includes no reference plugin binaries, firmware, presets, or captured
reference audio. [MIT license](LICENSE).

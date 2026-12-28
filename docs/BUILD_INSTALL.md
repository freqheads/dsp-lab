# Build and install DSP Lab

## Requirements

- Python 3.9 or later, pip, and Git for installation from source.
- macOS or Linux for the tested command paths. Windows supports the Python tools
  where their dependencies are available; native hosting/inspection varies.
- A virtual environment keeps experiment dependencies separate from system Python.

The Python distribution has no native compilation step. The optional C++17
headers and CMake configuration are included in wheels and source archives;
see [C++ builds](CPP.md) for standalone use without Python. A plugin's native renderer still needs
that plugin's documented compiler, SDK, and build process.

The [optional Vital SIMD adapter](VITAL_RUNTIME.md) requires a separately supplied,
hash-pinned GPL header and explicit CMake opt-in. Normal package installation and
the default runtime do not fetch, include or enable that dependency.

The optional [CMSIS-DSP AArch64 backend](CMSIS_DSP.md) is built separately from
source with CMake and an explicit pinned upstream source directory. Pip does
not download CMSIS or compile an architecture-specific backend automatically.

## Install a released revision

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install 'freqheads-dsp-lab[analysis,midi] @ git+https://github.com/freqheads/dsp-lab.git@v1.1.0'
python -m dsp_lab --version
```

There is no dependency on a PyPI publication of DSP Lab. On Windows, use
`py -m venv .venv` and `.venv\Scripts\Activate.ps1`.

If working in a plugin checkout, use its exact commit pin:

```sh
python -m pip install -r requirements-dsp-lab.txt
```

Install into the same interpreter used to run experiments and CMake/CTest.
For example, configure Focus with
`cmake -S . -B build -DPython3_EXECUTABLE="$(command -v python)"`.
If a test uses a separate SDK Python environment, install the requirements with
that interpreter too. Existing release downloads need none of these packages.

## Choose optional packages

Qualitative [`prepare_ab`](api/listening-ab.md) page preparation needs only the
base package and supplied WAV files. It starts no browser and requires no host,
analysis or browser-tool extra. Use the immutable commit containing the API;
an older consumer pin remains unchanged.

| Installation | Provides |
| --- | --- |
| `pip install .` | CLI help/version, temporary workspaces, Git audio checks, hashing/reporting, scheduling, binary inspection |
| `pip install '.[analysis]'` | NumPy/SciPy audio I/O, parameterized signals, metrics, PCM export |
| `pip install '.[images]'` | Pillow/NumPy exact build-time RGBA frame factoring and reconstruction |
| `pip install '.[midi]'` | Mido event encoding |
| `pip install '.[host]'` | Pedalboard 0.9.26 and NumPy; combine with `analysis` for capture commands |
| `pip install '.[analysis,images,midi,host,dev]'` | All functionality and distribution build tools |

`dsp_lab.pitch.yin_f0` needs the `analysis` extra and no host/plugin dependency.
It is a development API after commit `ca4c8fa5`; use the exact reviewed source
revision containing it when reproducing a new pitch experiment. An older
consumer pin remains unchanged until that consumer explicitly upgrades. See
the [pitch contract](api/pitch.md) for limits and a synthetic installation check.

`dsp_lab.metrics.harmonic_trajectory_projection` uses the same `analysis` extra
and no host/plugin dependency. The [harmonic contract](api/harmonics.md) includes
a runnable synthetic vibrato source check and the distinction between supplied
expected-band projection and independent pitch measurement.

A plugin installation may require a matching OS and CPU architecture. DSP Lab
uses the installed host; it does not bridge VST2 into Pedalboard. Use the MPC SDK
host or external WAV exports for VST2. Plugin licensing and startup services
must already work in your environment.

## Build a wheel and source archive

From a DSP Lab source checkout:

```sh
python -m pip install '.[dev]'
python -m build
```

This creates `dist/freqheads_dsp_lab-1.1.0-py3-none-any.whl` and a `.tar.gz` source
archive. Install the wheel with:

```sh
python -m pip install 'dist/freqheads_dsp_lab-1.1.0-py3-none-any.whl[analysis,midi]'
```

For offline use, download the wheel and all selected dependency wheels on a
machine with the same Python/OS/architecture, then use pip's `--no-index` and
`--find-links` options. A wheel installation does not need Git.

## Check the installation

For browser checks, install Node.js 22+ and Chrome/Chromium using your normal
platform tools. No npm packages or Python analysis/host extras are needed for
this command. Check `node --version`, then run:

```sh
python -m dsp_lab browser-check /absolute/path/preview.html --output work/ui-001
```

See the [browser guide](BROWSER_CHECKS.md) and [API reference](api/browser.md).

```sh
dsp-lab --help
dsp-lab --version
python -m dsp_lab --version
```

Run the self-comparison in the [README](../README.md) to exercise audio analysis.
The [usage guide](USAGE.md) explains output formats and host timing.

## Upgrade or remove

Plugin checkouts intentionally pin a full commit. Upgrade by changing that pin
and rerunning the plugin's compatibility checks; reinstalling an unmodified pin
keeps its selected implementation. For a standalone checkout, select a release
with `git switch --detach v1.1.0`, then reinstall with the chosen extras.
Remove with `python -m pip uninstall freqheads-dsp-lab`, or delete a virtual
environment you created solely for these tools.

## Troubleshooting

- **`No module named dsp_lab`**: activate the environment and install the plugin's
  requirements with the same `python` used by the failing command.
- **Missing `numpy`, `scipy`, `PIL` (Pillow), `mido`, or `pedalboard`**: install the corresponding
  extra above. Hosting is optional for WAV-only comparisons.
- **`dsp-lab` is not found**: use `python -m dsp_lab` or activate the environment.
- **Float32 WAV rejected**: the `compare` command defaults to integer PCM. Use
  `--format float32 --sample-rate 48000` or pass the sample rate of your own input file.
- **Capture directory exists**: choose a new directory. Failed captures retain a
  `failure.json`; inspect it before removing that run manually.
- **Host cannot load a plugin**: check its format, architecture, installation,
  license services, and your plugin-specific startup instructions in a working DAW.
- **Inspection tool missing**: install LLVM or your platform developer tools,
  or pass `--tool /absolute/path/to/nm` (or an objdump-compatible disassembler).

## Install the agent skill

The repository's `SKILL.md` covers both use and development, including the rule
that reusable plugin infrastructure belongs in DSP Lab and that comparison
objectives/thresholds belong in the consuming plugin. Its linked docs and API
reference must remain available with it.

For a stable source checkout, link that whole checkout into your skill directory:

```sh
mkdir -p "${CODEX_HOME:-$HOME/.codex}/skills"
ln -s /absolute/stable/path/dsp-lab "${CODEX_HOME:-$HOME/.codex}/skills/dsp-lab"
```

Do not point the link at a temporary checkout. If a `dsp-lab` skill already
exists, inspect it before updating; do not replace unrelated instructions.
Alternatively, install an instruction snapshot containing `SKILL.md`, `README.md`,
`LICENSE` and the complete `docs/` and `examples/` trees. Record the source commit alongside it.
The skill folder is then documentation, not a buildable checkout.

Skill installation does not install the Python package or change any plugin's
pin. Install the consuming plugin's `requirements-dsp-lab.txt` separately.

## Build plugins using the runtime headers

Version `1.2.0.dev12` adds optional `<dsp_lab/runtime_spline.hpp>`. Wheel/sdist
and CMake installs include it without another dependency. Link `DSPLab::runtime`
and run `examples/cpp_spline.cpp`, the root `dsp-lab-spline-example` target or
installed `cpp-spline` target. The [API](api/spline.md) specifies capacity,
natural boundaries, setup invalidation and query-domain contracts. Previous
runtime headers and existing consumer pins are unchanged.

Version `1.2.0.dev11` adds the optional
`<dsp_lab/runtime_lpc_conditioning.hpp>` header. Wheel/sdist and CMake installs
include it without a new dependency. Include it explicitly and link the existing
`DSPLab::runtime` target; run `examples/cpp_lpc_conditioning.cpp` or the CMake
`dsp-lab-lpc-conditioning-example` target to check a source build. The installed
examples project provides `cpp-lpc-conditioning`. Its [API guide](api/lpc-conditioning.md)
describes coefficient and fit-metadata semantics. Existing runtime headers and
consumer pins retain their previous implementations.

Runtime consumers install their immutable `requirements-dsp-lab.txt` pin before
compiling. Header discovery uses `dsp_lab.cpp.get_include()` / `cmake_dir()`.
Pure C++ consumers can install with CMake and link `DSPLab::runtime` without
Python. Build from a wheel with `python -m build`; headers and CMake targets ship
inside it. See [RUNTIME_DSP.md](RUNTIME_DSP.md) for examples, contracts and tests.
Rebuild consumers after changing the dependency pin; released plugins embed the
code and need neither this package nor Python on the user's MPC/DAW machine.

See [diagnostic runtime profiling](RUNTIME_PROFILE.md) for callback/worker CPU,
bounded JSON reports and read-only exported-ZIP collection. Diagnostic clocks
include overhead and require separate target-device qualification.

The optional bounded hypotenuse API is header-only and needs no extra package
or link library. Include `<dsp_lab/runtime_bounded_hypot.hpp>` explicitly and
use the [documented FP/domain contract](api/bounded-hypot.md). With examples
and tests enabled, CMake builds its example and default/off contract probes.

The cached-history push traversal uses the existing headers/targets and adds
no runtime dependency or API option. With `DSP_LAB_BUILD_TESTS=ON`, the
`dsp-lab-cached-push-spans-{default,off,rounding-aware}` tests compare frozen
dev25 and current complete observation streams; the latter two recipes require
Clang/GNU. Rebuild a consumer only after explicitly upgrading its immutable
pin. These preservation checks do not qualify whole-plugin quality or CPU cost.

Experimental FFT-YIN is header-only with no external FFT/backend dependency.
Use the immutable pin containing `runtime_fft_yin.hpp`, explicit setup options,
and [the API example](api/fft-yin.md). Enabling examples/tests adds
`dsp-lab-fft-yin-example` and `dsp-lab-fft-yin-{curve,tracker}-{default,off}`
contracts. Local Clang/GCC contraction controls require those compilers;
tests honor `CXX`/`CXXFLAGS` and the active installed/source include resource.
Rebuild consumers after an explicit pin upgrade; no Python/shared runtime is
needed in the released plugin. No ordinary tracker alias changes automatically.

---
name: dsp-lab
description: Use and develop FreqHeads DSP Lab for plugin experiments and reusable infrastructure, including audio comparisons, browser UI checks, firmware analysis, C++ APIs, builds and installation.
---

# DSP Lab

DSP Lab is the shared infrastructure layer for FreqHeads plugin work. Use it
for **any reusable infrastructure component**, not just audio measurements.
Before adding generic plumbing to a plugin, inspect DSP Lab's existing APIs.
Reuse them or extend DSP Lab with an explicit-input, plugin-independent API.
Do not create plugin-local copies of reusable mechanisms or a parallel harness.

Shared mechanisms include host/renderer transport, signals and metrics,
capture/provenance, scheduling, temporary files, inspection/debugger wrappers,
browser lifecycle/interactions/screenshots, and reusable build/test support.
Keep plugin-specific DSP, parameter mappings, fixture profiles, native ABI
semantics, device startup/calibration, UI selectors/assertions, comparison
objectives and acceptance criteria in the consuming plugin. Thin adapters are
the intended boundary, not duplication of the shared mechanism.

Locate the actual DSP Lab checkout or installed package separately. An installed
skill can contain only these instructions and references; do not mistake its
folder for a buildable source checkout. Use the consuming repo's full commit pin
and its `docs/DSP_LAB.md` when choosing the implementation to run.

## Choose the relevant guide

- Before implementing new infrastructure, consult [docs/API.md](docs/API.md),
  the generated [reference](docs/reference.md), and
  [machine-readable index](docs/api-index.json). Reuse their public functions;
  [examples/README.md](examples/README.md) supplies runnable integrations.
- For firmware word/storage formats, memory, traces and new chips, read
  [docs/FIRMWARE.md](docs/FIRMWARE.md). Keep device rules local and use the
  backend protocol or JSON command adapter for architecture decoders.
- For native consumers, read [docs/CPP.md](docs/CPP.md); use the C++17 headers
  and `DSPLab::analysis` target rather than copying word-conversion code.

- For installation/build or a missing `dsp_lab` import, read
  [docs/BUILD_INSTALL.md](docs/BUILD_INSTALL.md). A consumer's
  `requirements-dsp-lab.txt` pins the intended revision; install it into the
  interpreter that runs the experiment or CTest.
- For probes, captures, metrics, disposable audio, and inspection commands,
  read [docs/USAGE.md](docs/USAGE.md).
- For browser preview checks, read [docs/BROWSER_CHECKS.md](docs/BROWSER_CHECKS.md)
  and [the browser API reference](docs/api/browser.md). The shared driver owns
  browser transport and screenshots; each plugin owns its `.mjs` checks.
- Before defining or changing an experiment, read
  [docs/COMPARISON_OBJECTIVES.md](docs/COMPARISON_OBJECTIVES.md) and the plugin's
  comparison guide. Record what is being compared and what a pass means.
- Before changing shared code or upgrading a consumer pin, read
  [docs/DEVELOPING.md](docs/DEVELOPING.md) and any integration instructions in
  the consuming project. [docs/PLUGINS.md](docs/PLUGINS.md) lists existing examples.
- For historical behavior or extraction provenance, consult
  [docs/MIGRATION.md](docs/MIGRATION.md).

For archived-reference reuse, use [the archive API](docs/api/archive.md) to
verify bytes and caller-declared control/timing policy. For blind listening
preparation, read [docs/LISTENING.md](docs/LISTENING.md). Keep assignment keys and
seeds separate from participants; unchanged-capture discrimination includes
latency, neutral coloration and startup. A nondiscrimination result does not
prove sonic identity.

## Preserve experiment meaning

State the concrete objective before selecting metrics: functional correctness,
reference fidelity, listening acceptance, UI behavior and hardware qualification
are separate claims. Record reference version/format, physical controls/readback,
inputs/levels/stereo policy, rates/blocks, reset/warmup/preroll/tails, measured and
reported latency, and explicit acceptance thresholds. If no fidelity threshold
exists, label the output as a baseline measurement rather than a match.

Use the consumer's adapter for parameter mapping, native ABI, device startup,
firmware format and calibration. `capture-effect` handles effects; instrument MIDI and
device boot belong in the instrument adapter. Released MPC/DAW plugin installs
do not require DSP Lab.

Record the source revision and binary/input hashes, sample rate, block size,
reset/warmup behavior, and latency policy. Use a fresh capture directory. Keep
large audio local; retain scalar reports and provenance. For disposable cases,
use `audio_workspace()` or `dsp-lab run` and absolute paths for surviving reports.

Do not silently substitute metrics: the generic waveform comparison uses an
explicit offset and no fitted gain/alignment; FATSTACK's historical adapter
uses cross-correlation alignment; Focus's band objective is distinct. A host's
reported latency is not necessarily the residual delay in its returned audio.
Keep plugin-specific profiles, settings, expectations and tests in their plugin
repositories. Compose shared parameterized signal/metric functions there, and
preserve each fixture suite's samples and RNG order when extracting mechanisms.
A low metric alone does not establish complete sonic equivalence.

Firmware byte order, storage width, payload width and address units are explicit.
A chip backend carries processor semantics; device loader opcodes, addresses,
firmware versions and expected traces stay with that device. Shared tests use
synthetic data. C++ consumers can use the headers/CMake target without Python.

Keep unfitted results. Any exploratory gain/delay/polarity fitting must be
explicit and reported separately. Include representative real material as well
as diagnostic probes when assessing sound. Never change fixture samples,
normalization, exclusions or thresholds silently to make a candidate pass.

## Change and verify shared tooling

Keep mechanisms shared and target semantics local. Preserve compatibility
entry points, existing capture policies, and archived evidence. Keep optional
host/analysis imports lazy so base hygiene/workspace commands remain usable.
Document public APIs with units, shapes, timing/reset behavior, errors, cleanup,
ownership and runnable examples. Update the API reference and usage/build guides
with a new shared capability, not just the consuming plugin's README.
Run affected behavioral tests and the repository suite:

```sh
python -m unittest discover -s tests -v
python -m build
```

For an integration, test the affected plugin commands with the new package,
then pin its published full commit and verify installation from that pin.
Report which checks used actual plugins/hardware and which used host doubles.
Update user-facing usage/build documentation when behavior or setup changes;
put contribution details in the developer guide.

For local cross-repo development, use an isolated checkout and an editable install
temporarily. Before delivery, build wheel/sdist, verify packaged runtime resources,
replace editable consumer dependencies with a published full commit, and exercise
the real integration. Keep named profiles and old reports unchanged or prove
their bytes/metrics remain identical. Test failures/timeouts and cleanup as well
as successful runs. A browser preview does not replace native or hardware tests.

Keep the scope of the current task: share the needed mechanism and migrate the
affected consumers; do not silently upgrade every other plugin's pin or mutate
its active work. The skill does not expand authorization to install plugins into
DAWs/devices, alter firmware, or publish releases.

## Build and installation essentials

In a consuming plugin, install `requirements-dsp-lab.txt` into the interpreter
used by its experiments/tests. In a DSP Lab source checkout, use an editable
`.[analysis,midi,dev]` install for development; add `host` when actually hosting a
licensed reference plugin. Build/test in that checkout, not the skill directory.
Browser checks additionally require Node.js 22+ and installed Chrome/Chromium;
they have no npm or Python analysis/host dependency. Native plugin binaries use
the plugin's own documented compiler/SDK and build recipe. Released MPC/DAW
plugin installs do not require DSP Lab.

Keep this skill and its linked guides with the shared source. Install a stable
checkout or a complete instruction snapshot into `~/.codex/skills/dsp-lab` for
discovery, including its referenced docs and examples. Do not link a skill to a temporary
checkout. See the build/install guide for installing and updating the skill.

---
name: dsp-lab
description: Use or extend DSP Lab for reproducible audio experiments, firmware and memory analysis, C++ word helpers, and processor backends across any plugin or device project.
---

# DSP Lab

Use this repository's shared mechanisms for audio or firmware analysis in any
project. Keep the experiment's question, controls, and acceptance criteria
in the consuming project.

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
- Before changing shared code or upgrading a consumer pin, read
  [docs/DEVELOPING.md](docs/DEVELOPING.md) and any integration instructions in
  the consuming project. [docs/PLUGINS.md](docs/PLUGINS.md) lists existing examples.
- Before defining a comparison or choosing metrics, read
  [docs/COMPARISON_OBJECTIVES.md](docs/COMPARISON_OBJECTIVES.md). Phase evolution
  retains raw phases and alias limits; a constant offset and evolving drift
  are different behaviors, and neither defines a universal fidelity threshold.
- For historical behavior or extraction provenance, consult
  [docs/MIGRATION.md](docs/MIGRATION.md).

## Preserve experiment meaning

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

## Change and verify shared tooling

Keep mechanisms shared and target semantics local. Preserve compatibility
entry points, existing capture policies, and archived evidence. Keep optional
host/analysis imports lazy so base hygiene/workspace commands remain usable.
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

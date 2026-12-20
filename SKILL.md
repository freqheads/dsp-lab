---
name: dsp-lab
description: Run reproducible audio plugin experiments or improve FreqHeads DSP Lab and its plugin integrations, including probe generation, host capture, render comparison, and shared experiment tooling.
---

# DSP Lab

Use this repository's shared mechanisms when working on FreqHeads plugin
measurements. Keep the experiment's question, controls, and acceptance criteria
in the consuming plugin repository.

## Choose the relevant guide

- For installation/build or a missing `dsp_lab` import, read
  [docs/BUILD_INSTALL.md](docs/BUILD_INSTALL.md). A consumer's
  `requirements-dsp-lab.txt` pins the intended revision; install it into the
  interpreter that runs the experiment or CTest.
- For probes, captures, metrics, disposable audio, and inspection commands,
  read [docs/USAGE.md](docs/USAGE.md).
- Before changing shared code or upgrading a consumer pin, read
  [docs/DEVELOPING.md](docs/DEVELOPING.md) and the relevant consumer's
  `docs/DSP_LAB.md`. [docs/PLUGINS.md](docs/PLUGINS.md) identifies the consumers.
- For historical behavior or extraction provenance, consult
  [docs/MIGRATION.md](docs/MIGRATION.md).

## Preserve experiment meaning

Use the plugin's existing adapter for parameter mapping, native ABI, firmware
startup, and calibration. `capture-effect` handles effects; instrument MIDI and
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
preserve each fixture suite's samples and RNG order when extracting mechanisms. A low metric alone does not establish complete sonic equivalence.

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

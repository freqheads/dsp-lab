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
Keep plugin-specific DSP composition and specialized kernels, parameter mappings, fixture profiles, native ABI
semantics, device startup/calibration, UI selectors/assertions, comparison
objectives and acceptance criteria in the consuming plugin. Thin adapters are
the intended boundary, not duplication of the shared mechanism.

Locate the actual DSP Lab checkout or installed package separately. An installed
skill can contain only these instructions and references; do not mistake its
folder for a buildable source checkout. Use the consuming repo's full commit pin
and its `docs/DSP_LAB.md` when choosing the implementation to run.

## Clean up completed runs

Disk cleanup is part of completing every test, measurement and experiment.
Remove owned temporary artifacts as soon as the corresponding case or batch
finishes, including failed or interrupted attempts after saving their useful
failure evidence. Do not leave cleanup for another conversation or keep scratch
indefinitely for possible future reuse.

Before deleting scratch, save concise durable findings, including failures,
small scalar metrics/raw timing pairs needed to support claims, commands,
settings, seeds and source/input/artifact hashes. Preserve unique source changes
as maintained code or reproducible patches; reusable changes belong in DSP Lab.
Consolidate redundant logs and worker dumps instead of keeping entire scratch
trees. Reports must distinguish retained evidence from deleted temporary paths.

Use DSP Lab-owned workspaces and existing cleanup mechanisms; clean one case at
a time and use context managers or finally blocks so failures also release
files. Remove generated renders/audio, reference captures, sample arrays,
intermediates, disposable test hosts/binaries, object files, build/compiler
caches and experiment copies/worktrees once no active job needs them and unique
changes are saved. Recreate disposable artifacts from the retained recipe when
needed again. Do not add plugin-local generic cleanup infrastructure.

Delete only verified, owned scratch. Preserve Git stores, maintained source and
fixtures, user-provided originals, licensed/private source resources, active
work and explicitly retained release/rollback packages. Keep generated bulk data
only when the user requests retention or an established regression fixture
requires it; identify that reason and path. Never sweep shared temporary roots,
other agents' work, installed plugins or device files outside the existing
authorized scope. Verify cleanup actually completed and report any leftovers
and their reason instead of silently treating them as removed.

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
- For exact build-time image-frame reuse, read [the image API](docs/api/images.md).
  Shared factoring owns opaque RGBA run grouping, patch deduplication and output
  budgets; consumers own art, export formats, renderers and control mappings.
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

For elapsed standalone callback experiments, use the optional
[C++ callback cadence API](docs/api/callback-cadence.md) outside the measured
operation. Record rounded tick periods separately from exact cost budgets,
retain overdue releases, and explicitly rebase after planned no-callback gaps.
Sample fast-forwarding is different from elapsed quiet/idle. This scheduler
does not initialize audio hardware or control a running application.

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
`.[analysis,images,midi,dev]` install for development; add `host` when actually hosting a
licensed reference plugin. Build/test in that checkout, not the skill directory.
Browser checks additionally require Node.js 22+ and installed Chrome/Chromium;
they have no npm or Python analysis/host dependency. Native plugin binaries use
the plugin's own documented compiler/SDK and build recipe. Released MPC/DAW
plugin installs do not require DSP Lab.

Keep this skill and its linked guides with the shared source. Install a stable
checkout or a complete instruction snapshot into `~/.codex/skills/dsp-lab` for
discovery, including its referenced docs and examples. Do not link a skill to a temporary
checkout. See the build/install guide for installing and updating the skill.

## Prefer reusable DSP building blocks

For rolling analysis and interpolation work, inspect the optional compensated
tracker, certified history, float-stored sinc, coordinate-view and cached
Chebyshev APIs before adding another implementation. Keep projection, phase,
accumulator and storage precision explicit. A cache hit must retain its source
owner, write/reset epoch and original sample coordinates; every miss must use
the declared complete fallback. Prepare coefficient banks and derived storage
outside processing. Test the complete consumer and quiet-band/stereo/tail
behavior alongside kernels, and bind actual compiled headers and policies to
device callback measurements. Exact output buffering, pitch acquisition,
transformed response and callback execution are separate evidence.

Use `PairedRealFFT` for eligible real/Hermitian stereo transforms with an
explicit magnitude-ratio bound and the original independent-transform fallback.
For repeated cache reads, inspect `beginReadSession`: its values are tentative
until the complete owner/epoch validation succeeds. Stage the full batch and
use the complete declared fallback after failed validation. Do not publish
partial results or retain sessions across mutations. Neither mechanism adds
permission to change model history, update cadence or sound-quality thresholds.

`CertifiedFloatPeriodicTable` collects nonzero-normal eligibility during the
producer's existing stores and supports shared periodic reads across channels.
Preserve owner lifetime, nonwrapping epochs, complete publication and each
channel's original checked fallback. Zero remains outside this certificate.
Floating-point status evidence is specific to the compiler recipe: the retained
non-power-of-two tap experiment fails under `-frounding-math` even though the
declared production recipes pass. Consult the API's qualified scopes.

`PreparedBinaryScaleProduct` can retain a rounded product before a separate
offset within its explicit normal domain. Verify the actual target instruction
boundary and full-expression fallback. Fewer divisions did not improve the
measured VoxShift callback; require complete paired timings before claiming a
consumer speedup.

Before adding or changing runtime audio code, inspect DSP Lab's
[runtime DSP API](docs/RUNTIME_DSP.md).
Reuse a maintained block with explicit arguments for sample type, coefficients,
thresholds, interpolation, smoothing cadence/settling, arithmetic policy and
lookahead when those describe a genuine common mechanism. If a needed reusable
mechanism is missing, extend and document DSP Lab, then integrate its immutable
commit. Do not create plugin-local copies, sibling-source fallbacks or switches
on plugin names in shared code.

Keep signal-chain topology, sound-specific coefficient/transfer design, control
mappings, tables, state/presets and acceptance policy in the plugin. Distinct
algorithms can share low-level kernels without merging their behavior. Preserve
Float/double precision, explicit FMA/grouping, approximations, denormal/nonfinite
handling, update clocks, reset/warmup/tails, stereo linking and measured/reported
latency. A generic replacement with similar controls is not a neutral refactor.

For a behavior-preserving extraction, run the consumer's
`tests/runtime_reuse.py` (and its SDK argument when required) against its frozen
pre-extraction commit with the same compiler recipe. Require exact unfitted
output for the declared same-platform cohort; include automation, reset, silence,
tails, rate/block changes and opt-in profiles affected by the change. Run real
wrapper/native tests too. State remaining host, ARM/device, CPU and listening
limits; do not infer universal sound parity from one cohort.

Document each shared API's signature, units, bounds/preconditions, arithmetic,
state/reset, ownership, allocation/error behavior and latency in DSP Lab's
runtime API reference, with a runnable example and behavioral checks. Document
each consumer's settings and rationale in `docs/RUNTIME_DSP.md`. Keep shared
headers a build dependency; compiled plugins require no Python or shared runtime
installation. Follow the consumer's pinned build instructions and rebuild when
that pin changes.

Preserve numerical call boundaries when extracting inlined DSP. A standalone
kernel can match while the complete engine differs under another compiler;
compare both levels with production flags. A fixed-size shared plan can retain
the original combined algorithm boundary when smaller helper calls cannot.

The optional [blocked rolling YIN API](docs/api/blocked-yin.md) is an intentional
summation change, not an exact-preservation extraction. Keep its original
window, query clocks and full consumer objective explicit; qualify raw output,
quiet cancellation and pitch/voicing behavior before target timing. Grouped
arithmetic adds no audio queue and does not shorten pitch acquisition. Never
infer default or callback admission from a kernel or post-warmup pass.

## Evaluate generated and external DSP backends

Faust and Signalsmith are optional candidates, not automatic upgrades. Start
with [the external DSP study guide](docs/api/faust.md) and reuse benchmark,
include-discovery and provenance APIs. Pin generator/library sources and record
code-generation argv, generated/native source and binary hashes, arithmetic
flags, reset/control cadence, normalization and adapter/copy costs. Keep setup
outside measured processing. Arrange serial quiet measurements after builds.

Prefer parameterized existing kernels before adding another backend. Keep new
backends opt-in until kernel and complete-consumer checks pass the declared
production numerical and latency gates. Similar formulas or small sample errors
do not establish exact preservation. Retain rejected candidates and raw timing
pairs; do not relax thresholds, change defaults or claim whole-plugin CPU gains
from a microbenchmark. Review compiler/library/generated-code licenses before
shipping generated artifacts. The study examples introduce no mandatory Faust
or Signalsmith dependency.

# Develop and contribute to DSP Lab

This guide is for changes to DSP Lab. For running experiments, start with the
[user README](../README.md) and [usage guide](USAGE.md).

## Set up and test

```sh
git clone https://github.com/freqheads/dsp-lab.git
cd dsp-lab
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -e '.[analysis,images,midi,dev]'
python -m unittest discover -s tests -v
python -m build
```

The suite runs without commercial plugins, firmware, hardware, or network calls.
Capture tests use a host double. For a real host change, separately exercise a
locally installed plugin with `.[host]` and record OS, plugin/host versions,
block/rate, reset behavior, and observed latency. Never claim real-host parity
from a mocked capture test. CI covers macOS/Linux and Python 3.9/3.13.

## Code layout and ownership

| Module | Responsibility |
| --- | --- |
| `workspace`, `hygiene`, `sdk_audio` | Disposable audio and SDK output validation |
| `signals` | Parameterized signal primitives; consuming plugins own profiles |
| `audio`, `pcm`, `midi` | Explicit formats and sample/event encoding |
| `waveform`, `metrics` | Generic reports and parameterized measurement primitives |
| `pitch` | Full-range stationary fundamental measurement with explicit Hz bounds and retained ambiguity evidence |
| `hosts`, `messages`, `capture` | Transport, host lifecycle, capture provenance |
| `provenance`, `campaign` | Streaming hashes, atomic reports, bounded execution |
| `archive` | Read-only capture identity and consumer-declared policy checks before reuse |
| `inspection`, `cli` | Read-only tool wrappers and user commands |
| `browser`, `browser_runtime` | Owned browser lifecycle, DevTools transport, UI interactions and screenshots |
| `images` | Exact build-time opaque RGBA frame factoring, bounded patch output and reconstruction |

New public browser APIs are documented in [the API reference](api/browser.md).
Update their docstrings, the browser guide and failure-path tests together.

Keep host-specific imports lazy so base installation supports hygiene and
workspaces without NumPy, SciPy, Mido, or Pedalboard. Do not add `sys.path`
fallbacks to sibling checkouts or vendor copies into consuming plugins.

Plugin repositories own named fixture suites, plugin-specific tests, metric
policies and expected results, parameter mappings/units, native ABI adapters,
firmware protocols and offsets, sound-specific DSP composition and specialized kernels, hypothesis/campaign definitions,
acceptance thresholds, and interpretation. Put every reusable infrastructure
mechanism in DSP Lab and consume it through explicit APIs. A first consumer is
not a reason to retain clearly reusable browser/host/report plumbing locally.
Preserve unique device startup and
calibration behavior in its adapter.

## Compatibility rules

- Preserve probe samples, RNG draw ordering, endpoint conventions, and dtypes.
  Introduce a new profile/version when intentionally changing them.
- Do not replace historical metrics with a different metric under the same name.
  FATSTACK's fitted alignment and Virion's explicit offset intentionally differ.
- Make sample rate, channel ordering, block size, reset, warmup, normalization,
  and latency treatment explicit. Test phase/polarity errors, not just levels.
- Keep existing plugin entry points as thin compatibility adapters. Test
  subprocess entry points as well as imported functions.
- Record source/build/input hashes in new experiments. Preserve archived
  reports and their original source revisions; do not rewrite old evidence.
- Test failure paths: malformed/truncated WAV, silent reference, invalid
  parameter mapping, child failure, and cleanup after graceful termination.

## Submit a change

Create a branch, make a focused change, add behavioral/regression coverage, and
update user documentation for any changed command or output. Run the suite and
build above. Explain the trigger, resulting behavior, validation, and any real
host limitations in a draft pull request. Retain MIT notices when moving source;
source origins are recorded in [MIGRATION.md](MIGRATION.md).

For local cross-repository work, install DSP Lab editable into the environment
used by the plugin, then run its existing tests. Before submitting an integration,
replace the editable setup with the exact committed revision in the plugin's
`requirements-dsp-lab.txt` and verify that installation in a fresh environment.

## Release and upgrade consumers

1. Update `pyproject.toml` and `dsp_lab.__version__` together and document changes.
2. Run the suite, build wheel/sdist, and test installation outside the source tree.
3. Publish the commit and create an immutable `vX.Y.Z` Git tag. PyPI is optional.
4. Update each plugin's full commit pin, reinstall, and run affected compatibility
   tests before merging its integration PR. Keep plugin release installation
   instructions separate from these development dependencies.

The shared firmware/C++ extension uses version 1.1.0 with full commit pins. Updating shared
`main` never silently changes a consuming plugin's selected tool implementation.

## Agent skill

The repository includes [SKILL.md](../SKILL.md) for agents running experiments
or improving DSP Lab. Point an agent at that file, or install the repository as
a skill directory using your agent's normal skill installation mechanism.
Keep its routing and behavioral constraints consistent with the maintained
user and developer guides.

## Maintain the API surface and examples

Public entry points are indexed in [API.md](API.md) and generated directly from
signatures/docstrings in [reference.md](reference.md) and [api-index.json](api-index.json).
Update docstrings with shapes, units, ownership, defaults and failure behavior;
then run `python tools/build_api_docs.py --output docs`. Verify drift with
`--check`. Use `--output build/api --html` for a standalone searchable reference.
CI checks the reference on Python 3.13 and publishes the generated HTML/index
as an artifact. Keep examples runnable with synthetic data.

Firmware mechanisms and chip backends have separate contracts. Follow
[FIRMWARE.md](FIRMWARE.md) to add a backend or external decoder; device formats,
addresses, expected outputs and device-specific tests remain with the consumer.
The native API uses C++17 with no Python runtime dependency; see [CPP.md](CPP.md).
Release versions also occur in the root CMake project and packaged
`DSPLabConfigVersion.cmake`; update them with Python package metadata.

## Shared audio runtime ownership

For the separate experimental blocked accumulator, run
`python -m unittest discover -s tests -p test_runtime_blocked_yin.py -v`.
The [blocked YIN contract](api/blocked-yin.md) deliberately permits different
summation from existing trackers. Keep those existing APIs unchanged; require
independent newest-window, phase, lifecycle, allocation and FP checks for the
new class, followed by the complete consumer's declared signal and callback
gates. Its CMake tests are `dsp-lab-blocked-yin-default` and
`dsp-lab-blocked-yin-off`; `dsp-lab-blocked-yin-example` is a runnable example.

Prefer reusable runtime blocks with explicit parameters/policies before adding
plugin-local algorithms. Generic kernels belong in the C++ runtime; plugin
sound design, coefficient design, topology, mappings and acceptance stay local.
Read [RUNTIME_DSP.md](RUNTIME_DSP.md) before extending it. Preserve arithmetic,
approximations, update/reset timing and latency. Require same-platform unfitted
byte parity for declared behavior-preserving extraction probes, plus affected
plugin wrapper checks. Document contracts and run the native tests, full Python
suite, CMake install and installed-wheel consumer checks. The tests use original
procedural signals; native/device and listening claims need separate evidence.

For the additive experimental FFT-YIN family, run
`python -m unittest discover -s tests -p test_runtime_fft_yin.py -v`.
Keep ordinary rolling headers/methods untouched. The native checks cover raw
independent windows, generic resolver/finite ordinary dyadic traces, explicit
multi-rate setup, uncentered RMS on computed unavailable/held queries, guards,
budget and query chronology under default/off contraction and native ARM FZ.
Clang/GCC local contraction policy is part of the experimental API; a broad
ordinary-wrapper extraction/default-preservation claim requires separate frozen
complete traces. Retain rejected curves/work counts and wrong/skipped evidence
controls. Do not infer consumer quality or CPU admission from these contracts.

Optional CMSIS FIR changes also require `tests/cpp/fir_test.cpp` compiled with
`DSP_LAB_TEST_CMSIS`, the external pinned CMSIS headers and all four f64 FIR C
objects. Run with the same strict floating-point flags across C and C++, and
instrument the C objects as well as the test driver when using sanitizers.
The ordinary suite tests the portable FIR and build-helper failure paths without
downloading CMSIS. See the [optional FIR guide](api/cmsis_fir.md) for dependency
and arithmetic contracts; each consumer must test its complete engine separately.


The optional cached FIR history/coordinate view checks run with
`python -m unittest discover -s tests -p test_runtime_cached_history.py -v`.
Preserve old reader method bodies/default entry points and run complete consumer
comparisons under production arithmetic flags when extending this family:
adding a new inline context can change generated arithmetic despite identical
expressions. No kernel measurement transfers to a whole-plugin CPU claim.

For cache push traversal, also run
`python -m unittest discover -s tests -p test_runtime_cached_push_spans.py -v`.
Its frozen dev25 header is hash-bound and used only in reference include
precedence. Preserve it unchanged. The fixture emits every scalar status,
value-bit pattern and exception mask; `compare_programs` compares the complete
stream under each recipe separately. An injected observation-bit change must
be detected. Four rounding modes and native AArch64 FZ scopes run with masked
traps and restored caller environment; compiler support and complete-consumer
checks remain separate. Respect `CXX`/`CXXFLAGS` and use one coherent SDK header
tree on macOS. Do not infer timing gains from this preservation test.


### Qualifying optional paired real transforms

Run `python -m unittest discover -s tests -p test_runtime_paired_real_fft.py -v` for the two-real helper and complete example. This adds an optional numerical boundary and never replaces the strict complex FFT automatically. Keep the consumer's original transform lengths, scaling, audio/history support and cadence explicit. Retain quiet-channel dynamic-range/fallback failures, nonfinite/alias/transaction/reset/allocation evidence and actual source/compiler flags. Kernel DFT identities and lower transform counts do not establish complete-consumer quality or callback admission; run those gates on the target.


### Cache session contracts

Run `python -m unittest discover -s tests -p test_runtime_cached_read_session.py -v`. Preserve failed-prepare transactions and permanently disable only optional sessions on nonwrapping-token exhaustion. A tentative query is not permission to publish; test raw-only writes, successful cache mutation, reset/reprepare and final full owner validation. Keep consumer source-coordinate/reader-fallback/commit policy local. Require source-bound complete-consumer quality and actual target callbacks before making throughput or deadline claims.


### Qualify prepared binary arithmetic

Run `python -m unittest discover -s tests -p test_runtime_binary_scale_product.py -v` for normal-domain rounded-product/offset and complete-example checks. Preserve explicit product rounding before offset addition; a fused offset is an intentional negative control. Retain failed prepare state, unsupported-domain full fallback and ordinary rounding/FTZ/flag evidence. Inspect the complete consumer's target assembly under actual production and alternate contraction flags, then run full unfitted output and whole-callback gates. A local exponent proof or removed divide does not establish complete-consumer sound, latency or CPU admission.


For producer-certified periodic storage, preserve exact nonzero-normal bounds,
nonwrapping owner/address/size epochs, complete publications and independent
per-channel fallback arithmetic. Invalid preparations preserve state; exhaustion
disables certification while data stays usable. Test resets, partial writers,
stale tokens, quiet/zero stereo and raw output transactions. Do not infer FP
status equivalence under `-frounding-math` from the production Clang O2 recipe;
the non-power-of-two threshold-conversion exception scope needs qualification.

### Qualifying compact spline factors

Run `python -m unittest discover -s tests -p test_runtime_spline_compact.py -v` for independent Fraction rounding, frozen-default compatibility, invalidation/lifetime/allocation and runnable-example checks. Require the ordinary method bodies and layout to remain unchanged. Factor setup and optional preparation need not preserve FP flags/trap timing; retain this explicit contract and qualify complete consumers before any performance or admission claim.

Run `python -m unittest discover -s tests -p test_runtime_bounded_exp.py -v` for native transactional/domain/rounding checks, the runnable fallback example and independent Decimal200/240 sampled error/monotonic checks. Preserve the frozen kernel and input domain; failed gates require retaining the failure, not changing thresholds. These shared tests do not qualify the actual SDK FZ1 complete consumer or CPU deadlines.

Run `python -m unittest discover -s tests -p test_runtime_bounded_hypot.py -v`
for exact dyadic squared-midpoint RNE oracle checks, domain/fallback/allocation
contracts, default/off contraction, native ARM FZ0/FZ1 restoration, unsafe-build
rejection and the runnable example. CTest adds `dsp-lab-bounded-hypot-default`
and `dsp-lab-bounded-hypot-off`. Keep the fixed domain and error proof explicit;
consumer significance/quiet-band gates are separate and must not be relaxed.
Assembly instruction presence does not establish callback performance.

Run `python -m unittest discover -s tests -p test_runtime_neumaier_soa_twosum.py -v`
for the appended separate-storage TwoSum composition. Preserve original enum
IDs, three-argument arity, old header projection, old-policy complete traces
and ordinary scalar/query/energy bodies. Keep exact pending0..7, startup
frontiers, odd tails/ring seams, current-query versus selected flush, quiet/FZ,
default/off contraction, lifecycle and allocation failures. Do not redefine a
current query or force a flush to hide an arithmetic mismatch. Confirm actual
target size/alignment against ordinary SoA and backend/storage/schedule receipts
before complete-consumer quality and callback qualification. Method citations
are maintained in [the policy guide](api/neumaier-policies.md#method-references).

For optional four-lag replay ordering, run
`python -m unittest discover -s tests -p test_runtime_neumaier_interleave.py -v`.
Keep the default serial-pair bodies and exact published29 source projection,
per-lag chronology, pending/frontier/wrap fallbacks and caller FP contract.
Qualify actual ARM spills/code growth, all pending lengths, quiet/cancellation,
state/query/ownership/lifecycle and complete consumers before timing. The
[replay guide](api/neumaier-interleave.md) documents the default-off API and its
separate kernel/consumer/performance evidence boundaries.

Run `python -m unittest discover -s tests -p test_runtime_period_hints_cache.py -v`
for optional crossing verification scratch. The reverse projection must retain
the complete v29 source hash, and default/cached/null/short/alternating paths
must match its compiled complete state, all candidate bits and FP boundaries.
Preserve integer-lag reads, failed prepare rollback, pair caps and no processing
allocation. Keep cache values local to one verification; a kernel gate does not
establish complete-consumer quality, physical delay or callback throughput.

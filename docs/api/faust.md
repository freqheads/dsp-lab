# Optional Faust and Signalsmith performance studies

Faust is a DSP language/compiler that can emit C++; it is not automatically a
faster implementation of an existing transfer function. Signalsmith provides
C++ DSP libraries, including FFTs. Both can be evaluated without adding a
runtime dependency to DSP Lab or released plugins.

The runnable examples in `examples/faust` and `examples/signalsmith` reuse
[`measure_batch`, `paired_order` and `summarize_pairs`](benchmark.md),
`cpp.get_include`, and `provenance.sha256` / `write_json`. They introduce no
public runtime API. They are opt-in source-checkout experiments, not installed
commands or supported production backends. Plugin-specific composition and
promotion policy remain in each plugin.

## Contracts and reproduction

Install this checkout editable using the developer guide. Supply external
source trees; these commands never download, install or modify dependencies.
Use a C++17 compiler. Faust uses its official architecture/UI headers. The
examples do not bundle generated code or link libfaust into a plugin.

Dependencies used in the recorded study:

| Dependency | Immutable source identity | License |
| --- | --- | --- |
| Faust | Official `faust-2.95.5.tar.gz`, SHA256 `0ae56172af8b44199b7cecf4ac96fc613a6ead69b8e244bd524464e5e4a1b98e` | Compiler LGPL-2.1-or-later; review library notices and generated-code exceptions before distributing generated code |
| Signalsmith DSP | `ca390d28c41ea5108a528e2e81faa4088f2f8ac8` | MIT |
| Signalsmith Linear | `7bb1c8f36794d6980080ce817c91f8da8fe56a66` | MIT |

Upstreams: [Faust](https://github.com/grame-cncm/faust/releases/tag/2.95.5),
[Signalsmith DSP](https://github.com/Signalsmith-Audio/dsp),
[Signalsmith Linear](https://github.com/Signalsmith-Audio/linear).
The Faust source compiler was built locally with CMake from `build`, using
`-C build/backends/light.cmake`, Release, `INCLUDE_OSC=OFF`, `INCLUDE_HTTP=OFF`,
`INCLUDE_EMCC=OFF`, `INCLUDE_WASM_GLUE=OFF`, `USE_LLVM_CONFIG=OFF`,
`WASM_BACKEND=OFF`, `C_BACKEND=OFF`, and `OLDCPP_BACKEND=OFF`. CMake 4 needs
`CMAKE_POLICY_VERSION_MINIMUM=3.5`. No system install is needed; the resulting
executable is `build/bin/faust` inside that external source tree. Build with two
jobs and finish compilation before timing. On this macOS installation compiler
builds needed `-isystem /Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1`.

```sh
python examples/faust/study.py build \
  --faust-root /absolute/deps/faust-2.95.5 --output /tmp/faust-study-new
# Arrange a quiet machine after all builds finish.
python examples/faust/study.py measure \
  --faust-root /absolute/deps/faust-2.95.5 --output /tmp/faust-study-new --pairs 8

# dependencies contains the two pinned Git checkouts named as above.
python examples/signalsmith/study.py build \
  --dependencies /absolute/deps --output /tmp/signalsmith-study-new
python examples/signalsmith/study.py measure \
  --dependencies /absolute/deps --output /tmp/signalsmith-study-new --pairs 8
```

`build` requires a nonexistent output directory. It records generator/compiler
versions, argv, platform, source/probe/binary hashes and baseline commit in
`build.json`. `measure` verifies binary hashes, requires no existing
`results.json`, executes alternating A/B and B/A pairs serially, and atomically
records completed cases. A process failure or a 180-second per-process timeout
propagates; there are no retries or discarded outliers. A partial results file
is evidence of interruption; use a fresh build/output directory to repeat.
Deleting the explicitly selected output directory removes generated headers,
binaries and reports; external dependencies remain owned by the caller.

Both studies compile at `-O2 -fno-fast-math -ffp-contract=on`; no reassociation or
fast-math is enabled. These are an explicit exploratory host policy, not a
substitute for each consumer's production compiler recipe. Buffers and plans
are prepared before timing. Checksums are consumed afterward. Allocation
freedom was not instrumented, and no callback deadline claim is made.

## Workloads and acceptance

The preselected objective is exploratory kernel throughput and same-platform
unfitted **exact sample preservation**, without changing production defaults.
Both timing and failed quality results remain in every raw record. A numerical
failure disqualifies a transparent replacement regardless of speedup. Passing
this kernel screen would still require full-plugin automation/reset/tail,
latency, allocation and production-platform checks before promotion.

Faust tests mono planar float, 48 kHz initialization, blocks 1/37/128/511:

- `smoothing.dsp`: delta-form feedback recurrence, runtime unitless coefficient;
  coefficient jumps from .01 to .2 at block 64. Initial state is zero.
- `biquad.dsp`: normalized `fi.tf2` with b0/b1/b2=.2/.1/.05 and a1/a2=-.5/.1.
  Native reference is `biquadValue<sequential>` with explicit input/output
  histories. Faust chooses a different state topology; it is a candidate for
  measurement, not an assumed behavior-preserving mapping.
- `envelope.dsp`: already-rectified input, unitless attack=.1/release=.001,
  compared with `asymmetricEnvelope`. Detector/units/control cadence remain
  caller-owned. No compressor or limiter replacement is implied.

Each quality run covers 256 consecutive blocks: impulse, step, deterministic
LCG noise, silence for the last 64 blocks, and explicit state clear before block
128. Scalar and `-vec -vs 32` generated code are separate candidates. Bitwise
float mismatches, maximum absolute sample error and finiteness are retained.
Quality is outside timing. Timing retains state across 64 warmup and 20,000
measured blocks, using repeated positive noise, not the quality silence tail.
The fixture identity is defined by the committed generator source and its
recorded hash; no independently serialized input-file hash is claimed.

Signalsmith tests complex float N=2048 forward FFT and explicitly normalized
inverse, with both out-of-place-to-in-place bridge copies included. Setup
allocation is excluded. Quality compares all forward bins for impulse,
silence, DC and two deterministic real-noise blocks; inverse roundtrip error
is reported separately. Timings include input copying plus one forward/inverse
pair, 32 warmups and 4,000 iterations. Linear portable and macOS Accelerate
are distinct candidates. No FFT scaling is fitted. The adapter owns scratch;
shared use across threads would require separate instances.

## Recorded host results

Baseline: DSP Lab `da0340f6a0feb3c7717359eadadde87f1a2867dd` (latest main when
this study began), Apple Clang 21, macOS ARM64. Eight sequential pairs per
case. Complete raw records, commands and hashes:
[Faust](../performance/faust-2.95.5-arm64.json) and
[Signalsmith](../performance/signalsmith-arm64.json).

| Faust candidate | Median CPU reduction at block 128 | Exact output? |
| --- | ---: | --- |
| Scalar smoothing | -0.9% | Yes |
| Vector smoothing | -10.0% | Yes |
| Scalar biquad | 5.2% | No |
| Vector biquad | -54.7% | No |
| Scalar envelope | 41.6% | No |
| Vector envelope | 38.5% | No |

At block 128 the maximum absolute differences were 1.19e-7 for the biquad and
5.96e-8 for the envelope. Small errors still fail the declared exact gate.
Generated envelope code combines the multiply/add expression; the existing
native envelope intentionally preserves intermediate arithmetic boundaries.
`fi.tf2` uses direct-form II rather than the reference's input/output histories.
Neither difference is evidence of audible harm or listening acceptance.

Signalsmith median CPU reductions were 38.0% (DSP classic), 49.2% (Linear
portable), and 85.4% (Linear Accelerate), all failing exact forward-bin
preservation. Maximum complex absolute forward errors were about 2.6e-5 to
3.2e-5; maximum inverse roundtrip errors were below 4.3e-7 for this fixture.
These numbers measure FFT pairs and bridge cost, not a whole plugin.

No candidate was promoted. No production runtime, consumer pin, sound, reported
latency or release was changed. Full-plugin and hardware tests were not run:
the candidates with observed benefits already failed the prerequisite screen.

These are short exploratory measurements: no exclusive machine reservation,
affinity or frequency lock, confidence interval, cross-platform test,
nonfinite/subnormal qualification, listening study or whole-plugin speedup.
Two relevant chats confirmed no active CPU campaign; process inspection was
sandbox-blocked and the VoxShift chat did not confirm before measurements.
Very short block-1 batches are dominated by overhead/timer resolution and
should not drive decisions. Even the longer batches establish descriptive
measurements on this host only. Use longer preregistered batches and the actual
production compiler/device for a promotion campaign.

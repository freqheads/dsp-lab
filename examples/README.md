# Runnable DSP Lab examples

[`cpp_parabolic_minimum.cpp`](cpp_parabolic_minimum.cpp) demonstrates the
explicit, stateless three-point score-value helper on a known quadratic. See
its [API and fallback contract](../docs/api/parabolic-minimum.md).

The optional [prepared prefix FFT example](cpp_prepared_fft.cpp) prepares a
4096-entry plan once, then transforms 64/128/256/512/1024/2048/4096-entry prefixes
and checks that suffix values survive. Build it with `DSP_LAB_BUILD_EXAMPLES=ON`
as `dsp-lab-prepared-fft-example`, or use the installed-package CMake target
`cpp-prepared-fft`. See [its API and standalone command](../docs/api/prepared-fft.md).

- [Prepared fractional readers](cpp_resampling.cpp): synthetic periodic
  multisine interpolation and checked DC history reads;
  [API and build](../docs/api/resampling.md).
- [Optional degree-nine power-basis cache](cpp_cached_power9_history.cpp):
  Horner/Estrin setup, private session staging and whole-batch original fallback;
  [API and standalone build](../docs/api/cached-power9.md).
- [Causal LPC source/filter](cpp_lpc.cpp): native order-bounded model analysis,
  supplied all-pass lag bases, and matching inverse/synthesis reconstruction;
  [API and build](../docs/api/lpc.md).
- [Optional NEON rolling-pitch policies](cpp_neumaier_policies.cpp): separate
  interleaved/eager TwoSum and separate-storage/deferred8 Neumaier examples;
  [policy/FP contract and standalone build](../docs/api/neumaier-policies.md).
- [Optional Burg LPC analysis](cpp_burg_lpc.cpp): chronological sample fitting
  with caller-owned fixed scratch and explicit reflection clipping;
  [API and build](../docs/api/burg-lpc.md).

These examples use public APIs and synthetic inputs. They require no FreqHeads
plugin or firmware image. Run them from this checkout after installing DSP Lab.
Output directories must be new.

| Example | Run | Expected result |
| --- | --- | --- |
| [Audio workflow](audio_workflow.py) | `python examples/audio_workflow.py --output /tmp/dsp-lab-audio-demo` | A tone WAV and JSON report measuring approximately -6.0206 dB level change |
| [Firmware workflow](firmware_workflow.py) | `python examples/firmware_workflow.py --output /tmp/dsp-lab-firmware-demo` | A synthetic container, memory/listing/trace report under the chosen directory |
| [Custom chip backend](custom_chip.py) | `python examples/custom_chip.py` | Four 16-bit words decoded into three instructions at addresses 0x100, 0x102, 0x106 |
| [Image-frame reuse](image_frames.py) | `python examples/image_frames.py` | 64 exact synthetic RGBA frames represented by a base, one shared patch and 63 placements; no file I/O |
| [C++ word reader](cpp_words.cpp) | See below | Signed value -524288 from a synthetic 20-bit payload |
| [Explicit C++ callback cadence](cpp_callback_cadence.cpp) | [Build and contract](../docs/api/callback-cadence.md) | Three releases and separate operation timing; correctness example only |
| [Actual thread observation](cpp_thread_observation.cpp) | [Build and contract](../docs/api/thread-observation.md) | Native main-thread TID/current-CPU validity and worker-only read-only scheduling JSON; no audio-host or performance claim |
| [Optional Vital SIMD interpolation](cpp_vital_runtime.cpp) | [Explicit external-dependency build](../docs/VITAL_RUNTIME.md) | `0 3 0 -4`; optional GPL dependency remains outside the default runtime |

The audio example needs the `analysis` extra; the image example needs `images`.
Python firmware examples use the
standard-library-only base package. The C++ example needs a C++17 compiler:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_words.cpp -o /tmp/dsp-lab-words
/tmp/dsp-lab-words
```

Or build without Python using the repository's CMake project:

```sh
cmake -S . -B build/cpp -DDSP_LAB_BUILD_EXAMPLES=ON
cmake --build build/cpp
./build/cpp/dsp-lab-words-example
```

Run `dsp-lab firmware --help` for CLI equivalents. Before implementing a new
binary reader or experiment runner, consult [the API task map](../docs/API.md).
The [generated reference](../docs/reference.md) and
[machine-readable index](../docs/api-index.json) expose the complete public
Python interfaces. The [backend guide](../docs/FIRMWARE.md) documents adding a
real decoder or a C++ executable via the versioned JSON protocol.

## Runtime DSP building blocks (C++17)

`cpp_runtime.cpp` reuses a fixed-size FFT plan, smoothing, fractional delays and lookahead limiting
with distinct precisions, settling rules, floors, ceilings and windows:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_runtime.cpp -o /tmp/dsp-lab-runtime
/tmp/dsp-lab-runtime
```

Expected latency fields are `32 128`. CMake builds this as
`dsp-lab-runtime-example` with `DSP_LAB_BUILD_EXAMPLES=ON`, or `cpp-runtime` in
the installed-package consumer example. See [the complete API](../docs/RUNTIME_DSP.md).

## Scalar UI Plotter geometry (C++17)

This generic compatibility example does not model native MPC scalar Plotter
binding; that interpretation is superseded. Use the scalar widgets below.

[`cpp_ui_plotter.cpp`](cpp_ui_plotter.cpp) maps a scalar value of 0.25 into an
upward 12x100-pixel plot, filling from 0. It uses no drawing library or host:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_ui_plotter.cpp -o /tmp/dsp-lab-ui-plotter
/tmp/dsp-lab-ui-plotter
```

Expected output:

```text
line 0 75 12 75
fill 0 75 12 25
```

CMake builds `dsp-lab-ui-plotter-example` with `DSP_LAB_BUILD_EXAMPLES=ON`, or
`cpp-ui-plotter` in the installed-package consumer example. See the
[UI geometry contract and host limitations](../docs/UI_PLOTTER.md).

## Scalar meter caps and ColourBars (C++17)

[`cpp_ui_scalar_widgets.cpp`](cpp_ui_scalar_widgets.cpp) computes an upward
3-pixel cap and a bottom-up bar without graphics or images:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_ui_scalar_widgets.cpp -o /tmp/dsp-lab-ui-scalar-widgets
/tmp/dsp-lab-ui-scalar-widgets
```

It prints `cap 0 74 5 3` and `bar 2 77 5 25`. CMake targets are
`dsp-lab-ui-scalar-widgets-example` and the installed consumer's
`cpp-ui-scalar-widgets`. See the [API contract](../docs/UI_SCALAR_WIDGETS.md)
for integer layout rounding, minimum fill and caller-owned clipping.

## Spatial spectrum-display smoothing (C++17)

[`cpp_ui_spectrum.cpp`](cpp_ui_spectrum.cpp) applies a caller-selected five-tap
binomial kernel to a synthetic power impulse. It performs no FFT or dB conversion:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_ui_spectrum.cpp -o /tmp/dsp-lab-ui-spectrum
/tmp/dsp-lab-ui-spectrum
```

Expected output: `0.0625 0.25 0.375 0.25 0.0625`. CMake builds
`dsp-lab-ui-spectrum-example`, or `cpp-ui-spectrum` in the installed-package
consumer. The [API contract](../docs/UI_SPECTRUM.md) separates spatial averaging
from temporal smoothing and leaves the display policy to the consumer.

`cpp_runtime_performance.cpp` demonstrates independent double lanes and an exact zero-input fixed-point certificate; see [the API contracts](../docs/RUNTIME_PERFORMANCE.md).

## Optional external DSP performance studies

The [Faust and Signalsmith study guide](../docs/api/faust.md) provides dependency
pins, build/measure commands, arithmetic/reset contracts and retained raw
results. These examples reuse the public benchmark/provenance APIs and require
explicit external source trees. They do not enable production backends.

- [Compact exact RNE spline factors](cpp_spline_compact.cpp): explicit setup owner, ordinary-value/derivative checks and [FP lifetime/exception contract](../docs/api/spline-compact.md).

- [Optional bounded exponential](cpp_bounded_exp.cpp): an explicit normal-input attempt with original libm fallback and [FP/domain limits](../docs/api/bounded-exp.md).

## Qualitative local A/B page

`python examples/listening_ab.py --output /local/listening/demo --answer-key /local/private/demo-key.json`
creates a two-case page from four generated tone WAVs, preserving and reusing
their bytes. The source fixtures are temporary; the caller owns the resulting
page/assets and private key. See the [API guide](../docs/api/listening-ab.md).

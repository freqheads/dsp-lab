# Runnable DSP Lab examples

The optional [prepared prefix FFT example](cpp_prepared_fft.cpp) prepares a
4096-entry plan once, then transforms 64/128/256/512/1024/2048/4096-entry prefixes
and checks that suffix values survive. Build it with `DSP_LAB_BUILD_EXAMPLES=ON`
as `dsp-lab-prepared-fft-example`, or use the installed-package CMake target
`cpp-prepared-fft`. See [its API and standalone command](../docs/api/prepared-fft.md).

- [Prepared fractional readers](cpp_resampling.cpp): synthetic periodic
  multisine interpolation and checked DC history reads;
  [API and build](../docs/api/resampling.md).
- [Causal LPC source/filter](cpp_lpc.cpp): native order-bounded model analysis,
  supplied all-pass lag bases, and matching inverse/synthesis reconstruction;
  [API and build](../docs/api/lpc.md).
- [Optional Burg LPC analysis](cpp_burg_lpc.cpp): chronological sample fitting
  with caller-owned fixed scratch and explicit reflection clipping;
  [API and build](../docs/api/burg-lpc.md).

`cpp_runtime_delay_storage.cpp` uses `DelayLine<double,float>` to retain
Float32 samples with double delay coordinates/interpolation. Build target
`dsp-lab-runtime-delay-storage-example` has no external dependencies. Explicit
storage narrowing needs complete-consumer audio and CPU qualification; the
example makes neither claim.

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

## Exact two-lane integer dot product (C++17)

[`cpp_runtime_integer.cpp`](cpp_runtime_integer.cpp) computes five widening
signed32 products per lane using the same five coefficients. It prints raw
signed64 sums, without rounding, shifting or saturation:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_runtime_integer.cpp -o /tmp/dsp-lab-runtime-integer
/tmp/dsp-lab-runtime-integer
```

Expected output: `4194304 -4194312`. CMake builds
`dsp-lab-runtime-integer-example`, or the installed consumer's
`cpp-runtime-integer`. The [runtime contract](../docs/RUNTIME_DSP.md#integer-dot-product-api)
specifies overflow preconditions and portable/AArch64 NEON backend selection.

## Paired integer rounding and clamp (C++17)

[`cpp_runtime_integer_transfer.cpp`](cpp_runtime_integer_transfer.cpp) rounds
two independent signed64 values after division by a compile-time power of two,
using ties to even, then clamps to a caller-selected signed width:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_runtime_integer_transfer.cpp -o /tmp/dsp-lab-integer-transfer
/tmp/dsp-lab-integer-transfer
```

Expected output is `2 -2` followed by `32767 -32768`. CMake targets are
`dsp-lab-runtime-integer-transfer-example` and the installed consumer's
`cpp-runtime-integer-transfer`. The [runtime contract](../docs/RUNTIME_DSP.md#paired-integer-rounding-and-clamp-api)
specifies the positive input headroom, shift/output bounds, saturation and
architecture status-flag behavior. No consumer-specific constants are built in.

## Checked integer-rate frame mapping (C++17)

[`cpp_runtime_clock.cpp`](cpp_runtime_clock.cpp) maps an integer event and a
source-frame offset from 44100 to 48000 frames per second:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_runtime_clock.cpp -o /tmp/dsp-lab-runtime-clock
/tmp/dsp-lab-runtime-clock
```

Expected output:

```text
event 160
location -131 0.387755102041
```

Use an installed revision that contains `runtime_clock.hpp`. To test this source
checkout before installing a revision, replace the include argument with
`-Isrc/dsp_lab/include`. CMake builds `dsp-lab-runtime-clock-example` with
`DSP_LAB_BUILD_EXAMPLES=ON`; the installed consumer builds `cpp-runtime-clock`.
The [API contract](../docs/RUNTIME_DSP.md#checked-integer-rate-frame-coordinates)
defines checked integer bounds, fraction rounding and invalid configuration.
No audio converter or interpolation policy is part of this example.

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

## Local input archives

`python examples/local_inputs.py` validates a synthetic completed plain tar,
extracts selected bytes into a new owned directory and checks its metadata.
It needs only the base package and removes its temporary files.

## Fixed first-order integer filter (C++17)

[`cpp_runtime_fixed_filters.cpp`](cpp_runtime_fixed_filters.cpp) runs a synthetic
Q22 averaging recurrence on signed24 sample words and resets both history words.

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_runtime_fixed_filters.cpp -o /tmp/dsp-lab-fixed-filters
/tmp/dsp-lab-fixed-filters
```

Expected output is `4`, `2`, `1`, `0` on separate lines. CMake's
`DSP_LAB_BUILD_EXAMPLES=ON` adds `dsp-lab-runtime-fixed-filters-example`; the installed-package consumer
project adds `cpp-runtime-fixed-filters`.
The [complete contract](../docs/RUNTIME_DSP.md#fixed-first-order-signed24q22-recurrence)
defines bounds, ties-even rounding, saturation and caller-owned state.

### Retained non-restoring fractional division (C++17)

`cpp_runtime_division.cpp` demonstrates the explicit raw56/signed24 digit
recurrence, without a chip emulator. Its state includes incoming carry, the
last step's overflow and sticky overflow. See the
[runtime API contract](../docs/RUNTIME_DSP.md#non-restoring-fractional-division-with-retained-raw-state)
for scaling, iteration bounds, zero divisors and caller-owned extraction.
CMake target: `dsp-lab-runtime-division-example`.

`cpp_runtime_addressing.cpp` demonstrates both checked circular and reverse-carry
24-bit address updates, an ordered bounded write journal, its indexed lookup,
and copying its full history to a larger capacity or self-appending once.
The plain-RAM `LatestWriteJournal` separately coalesces repeated addresses
while forwarding intermediate values. The reverse-carry
example retains the signed24 stored displacement and does not impose a ring or
backing-memory policy. Build target: `dsp-lab-runtime-addressing-example`.



`cpp_runtime_event_clock.cpp` demonstrates an explicitly initialized, bounded integer event clock; its event units and final side effects belong to the caller.

### Explicit accumulator arithmetic and status (C++17)

The example also checks full-status variable ASL with raw count `0xfffff8`:
raw accumulator1 and actual SR `0x80` produce zero and SR `0xd7`. The old
example stdout remains `0 15`; see the [variable-status contract](../docs/RUNTIME_DSP.md#variable-left-shift-with-actual-status).

`cpp_runtime_accumulator_flags.cpp` adds raw56 negative-one and one with an
explicit incoming status, then prints `0 15` in hexadecimal. The returned C/Z/U
flags are part of the result. The
[complete API contract](../docs/RUNTIME_DSP.md#explicit-accumulator56-arithmetic-and-status)
states supported modes, scaling, sticky flags and the bounded fractional-MAC
admission; it does not infer a live caller's status.

```sh
c++ -std=c++17 -Isrc/dsp_lab/include examples/cpp_runtime_accumulator_flags.cpp -o /tmp/dsp-lab-accumulator-example
/tmp/dsp-lab-accumulator-example
```

The accumulator example also checks the pure N/Z/U/E classifier with an explicit
scaling mode. That API returns named conditions without accepting or producing
a complete status word; no unknown caller flags are filled.

The accumulator example also checks the pure variable-ASL helper with raw1 and
control `0xfffff8`. Its low6 count is56, producing zero with N clear and V set.
No incoming SR is supplied or inferred; see the [variable-shift contract](../docs/RUNTIME_DSP.md#pure-variable-left-shift-and-conditions).


The accumulator example also checks pure variable ASR: raw negative3 and control
`0x800001` return raw negative2. The upper control bit does not reverse direction,
and no incoming/outgoing CCR is constructed. See the [right-shift contract](../docs/RUNTIME_DSP.md#pure-variable-arithmetic-right-shift).


Run `cpp_runtime_fixed_fifo.cpp` or installed CMake target `cpp-runtime-fixed-fifo` for an explicit cold prefill and independent transactional queue copy. Expected output: `original 511 candidate 512`.

## Explicit stack snapshot (C++17)

`cpp_runtime_stack.cpp` supplies an explicit synthetic full16-slot/SP/SC/current-SR
snapshot. A raw SSH push preserves the old next-slot SSL; a call-style pair push
writes the supplied current SR. Expected output is `202 abcdef` (hexadecimal).

```sh
c++ -std=c++17 -Isrc/dsp_lab/include examples/cpp_runtime_stack.cpp -o /tmp/dsp-lab-stack-example
/tmp/dsp-lab-stack-example
```

The [stack contract](../docs/RUNTIME_DSP.md#explicit-dsp56300-stack-snapshots)
requires actual snapshots in real consumers and states the checked boundaries.

## Actual-status raw56 rounding (C++17)

`cpp_runtime_accumulator_rounding.cpp` supplies synthetic full SR snapshots at
an exact half-way point. It prints `0 1000000`, illustrating nearest-even and
nearest ties toward positive infinity, without narrowing the raw56 result.

```sh
c++ -std=c++17 -Isrc/dsp_lab/include examples/cpp_runtime_accumulator_rounding.cpp -o /tmp/dsp-lab-rounding-example
/tmp/dsp-lab-rounding-example
```

See [the full arithmetic and failure contract](../docs/RUNTIME_DSP.md#raw56-accumulator-rounding-with-actual-status).


The checked middle24 rotate-through-C/complement and raw24 bit-change APIs
are documented in [the runtime contract](../docs/RUNTIME_DSP.md#middle-word-rotate-and-complement-raw24-bit-change).
See `examples/cpp_runtime_seed_bit_ops.cpp` and the CMake
`dsp-lab-runtime-seed-bit-ops-example` target; native contracts run via
`python -m unittest discover -s tests -p test_runtime_seed_bit_ops.py -v`.
These operations use explicit current status and do not infer parallel bus effects.

### Ordinary unscaled accumulator NEG and ABS

`cpp_runtime_accumulator_unary.cpp` supplies raw negative two and actual status
with C set; NEG and ABS both print `2 311`. Build with C++17 and the packaged
include directory using the compiler/SDK settings above, or build the CMake
`dsp-lab-runtime-accumulator-unary-example` target. Run the independent optimized
and sanitizer contracts with:

```sh
python -m unittest discover -s tests -p test_runtime_accumulator_unary.py -v
```

See [the exact mode, flag, ownership and failure contract](../docs/RUNTIME_DSP.md#pure-ordinary-unscaled-accumulator56-neg-and-abs).
This pure API does not supply a parallel store, memory address or caller context.

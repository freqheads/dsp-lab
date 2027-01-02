# C++17 analysis API

## Off-realtime planar Float32 capture

`<dsp_lab/capture_pcm.hpp>` provides
`bool dsp_lab::capture::writePlanarFloat32(FILE*, const float* left, const float* right, size_t frames) noexcept`.
Call it **after** a measured audio callback, while the output buffers remain
valid. It writes raw little-endian IEEE754 Float32 interleaved stereo, with no
header, gain, clamp, fitting or sanitization; signed zero and nonfinite payload
bits are retained. Only little-endian 32-bit IEEE754 hosts are admitted. Zero
frames succeeds without accessing pointers; otherwise null pointers and an
unsupported representation return false. Each source plane must contain at
least `frames` elements. The caller owns opening, flushing and closing FILE*.

The helper uses a bounded 2 KiB stack chunk. Stdio can allocate, block or lock,
so this is capture infrastructure, never an audio processing primitive. False
can follow a partial write; keep the failed artifact and report the error.
The caller supplies explicit sample rate, geometry and source provenance in
its own capture receipt. See `tests/cpp/capture_pcm_test.cpp` for a runnable
temporary-file example and partition/bit-preservation/error checks.

DSP Lab includes a small, portable, header-only C++ component and an optional
DSP56300 decoder driver and reusable audio runtime. Plugin signal-chain design,
specialized sound kernels and device-specific verification remain in their own
projects; reusable mechanisms compose the shared runtime. A Python installation needs no C++ compiler.

For bounded, past-only crossing and waveform-repeat evidence, include the
opt-in [period-hints API](api/period-hints.md). It reports period support and
ambiguity without selecting a fundamental, shaping input or producing audio.

For an optional order-24 Burg predictor fit using caller-owned fixed scratch,
include the [Burg LPC API](api/burg-lpc.md). It returns the existing `LpcModel`
and adds no default runtime dependency or change to the autocorrelation fit.

The [optional Vital SIMD adapter](VITAL_RUNTIME.md) has a separate explicit
opt-in target and an external, hash-verified GPL dependency. It is not enabled
by `DSPLab::runtime` or included in the default aggregate runtime header.

For the explicitly enabled, compiled AArch64 block-kernel target, see
[CMSIS-DSP backends](CMSIS_DSP.md). The ordinary analysis/runtime targets remain
portable and header-only.

For exact checked integer-rate event ceilings and signed fractional frame
locations, use `<dsp_lab/runtime_clock.hpp>` and `DSPLab::runtime`.
The [frame-mapper contract](RUNTIME_DSP.md#checked-integer-rate-frame-coordinates)
specifies all supported rate/frame bounds and failure behavior; the
[standalone example](../examples/README.md#checked-integer-rate-frame-mapping-c17)
requires no Python at runtime.

For optional GNU Linux ARM64 render-thread affinity, see the
[dedicated CPU placement contract](RUNTIME_DSP.md#dedicated-cpu-placement-for-render-workers).
The header provides native-thread affinity snapshots, CPU topology discovery
and scoped placement outside audio callbacks.

## Use headers from a Python installation

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_words.cpp -o words
./words
```

Expected output: `-524288`. Run from the DSP Lab source checkout to use the
example file. The include directory comes from the installed package, so the
same command works with wheels or an editable installation. No native extension
or Python embedding is involved.

For CMake consumers:

```cmake
find_package(DSPLab CONFIG REQUIRED)
add_executable(my_analysis main.cpp)
target_link_libraries(my_analysis PRIVATE DSPLab::analysis)
```

Configure with:

```sh
cmake -S . -B build -DDSPLab_DIR="$(dsp-lab cpp --cmake-dir)"
cmake --build build
```

`dsp_lab.cpp.get_include()` and `dsp_lab.cpp.cmake_dir()` provide the same paths
for build tools written in Python.

## Use C++ without Python

From the DSP Lab repository:

```sh
cmake -S . -B build/cpp -DDSP_LAB_BUILD_EXAMPLES=ON
cmake --build build/cpp
./build/cpp/dsp-lab-words-example
cmake --install build/cpp --prefix /absolute/path/to/dsp-lab-install
```

Consumers can then use `find_package(DSPLab CONFIG REQUIRED)` with that prefix
in `CMAKE_PREFIX_PATH`. Alternatively, use `add_subdirectory(path/to/dsp-lab)`
and link `DSPLab::analysis` directly. The target requires C++17 and exposes the
headers; it introduces no Python dependency or runtime library.

## Header reference

Include `<dsp_lab/words.hpp>`. Names live in namespace `dsp_lab`.

```cpp
enum class ByteOrder { little, big };
struct WordFormat {
    unsigned storage_bytes;
    unsigned payload_bits;
    ByteOrder byteorder;
    unsigned bit_offset = 0;
};

void validate(WordFormat format);
std::uint64_t payload_mask(unsigned bits);
std::int64_t sign_extend(std::uint64_t value, unsigned bits);
std::uint64_t read_unsigned_word(const std::uint8_t* data, std::size_t size,
                                 std::size_t index, WordFormat format);
std::int64_t read_signed_word(const std::uint8_t* data, std::size_t size,
                              std::size_t index, WordFormat format);
```

Widths are 1–64 meaningful bits in 1–8 storage bytes. `bit_offset` identifies
low padding before the meaningful payload; all other padding bits must be zero.
`size` is bytes and `index` is a stored-word index, not a CPU address. A chip
adapter owns address conversion. Signed conversion uses the payload sign bit;
it avoids signed-overflow shifts and out-of-range unsigned-to-signed casts,
including at 64 bits.

Invalid formats/padding throw `std::invalid_argument`; incomplete storage or
out-of-range indices throw `std::out_of_range`. Valid reads allocate no memory.
The functions operate on caller-owned bytes and leave them unchanged.

```cpp
const std::uint8_t bytes[] = {0x00, 0x08, 0x00, 0x00};
const dsp_lab::WordFormat format{4, 20, dsp_lab::ByteOrder::big};
auto sample = dsp_lab::read_signed_word(bytes, sizeof(bytes), 0, format);
```

The [compilable example](../examples/cpp_words.cpp) and generic C++ API test
exercise this API independently of any device firmware.

## Optional DSP56300 driver

`dsp_lab.firmware.backends.driver_source()` returns the packaged C++ wrapper
source. The wrapper accepts a file of hexadecimal instruction words and a base
address. `Dsp56300Backend` invokes it once and validates its listing against the
input through the common backend interface.

Build the wrapper against an upstream `dsp56kEmu` target from the
[DSP56300 project](https://github.com/dsp56300/dsp56300), using that project's
build/dependency instructions and license. The driver interface was carried from
the adapter using upstream revision
`f0c3a00c85615a59af8d0b32f1927616b22f9dbd`; third-party decoder source is not bundled.
An embedding CMake project that already provides that target can use:

```cmake
set(DSP_LAB_BUILD_DSP56300_DRIVER ON CACHE BOOL "" FORCE)
add_subdirectory(path/to/dsp-lab)
# Builds dsp-lab-dsp56300, linked to the supplied dsp56kEmu target.
```

Or compile the path returned by `driver_source()` in your existing decoder
build and link it to `dsp56kEmu`. Virion's historical `research/disassemble.cpp`
is a forwarding include; add `driver_source().parent` to its include paths.

No firmware image, TI2 address, memory map, parameter count, or device boot
sequence lives in this driver. Tests use synthetic listing data to verify the
adapter protocol; a real upstream decoder build requires separate integration
validation. The complete processor emulator is optional.

Other processor backends may use C++, Python, Rust, or an existing executable.
The [batch backend contract](FIRMWARE.md) keeps their language/runtime separate
from shared format parsing, memory and trace analysis.

## Runtime audio DSP

Link `DSPLab::runtime` and include `<dsp_lab/runtime.hpp>` for audio processing.
See the [complete runtime API reference](RUNTIME_DSP.md). Both source/CMake and
wheel installations ship identical headers; no Python runtime or decoder library
is linked into a plugin. `DSP_LAB_BUILD_TESTS=ON` builds the portable C++ contract
suite; run it with `ctest --test-dir build/cpp --output-on-failure`.

For a setup-prepared FFT whose active power-of-two prefix can change while
processing, explicitly include `<dsp_lab/runtime_prepared_fft.hpp>` and link
`DSPLab::runtime`. See [the prepared prefix plan](api/prepared-fft.md) for its
pointer/available-count contract, fixed-capacity ownership and runnable example.

`<dsp_lab/runtime_integer.hpp>` supplies independent-lane widening dot products
and `roundShiftEvenClampI64x2<RightShift, OutputBits>` for bounded signed64
ties-to-even rounding and signed-width saturation. The latter has explicit
positive headroom and compile-time width requirements; see its
[complete contract](RUNTIME_DSP.md#paired-integer-rounding-and-clamp-api) before
composing it with an accumulator. CMake builds its standalone example and
portable/native oracle tests with the same options above.

## Scalar UI preview geometry


Include `<dsp_lab/ui_scalar_widgets.hpp>` and link `DSPLab::analysis` for
`scalarMeterCapGeometry` and `scalarColourBarGeometry`. They return unclipped
scalar widget rectangles with explicit normalization and pixel policies.
See the [complete contract](UI_SCALAR_WIDGETS.md). Host parameter transport,
layout rounding and hardware acceptance remain separate checks.

The older `scalarPlotterGeometry` in `<dsp_lab/ui_plotter.hpp>` remains available
for generic mathematical line/fill calculations. Its MPC scalar-widget
interpretation is [deprecated](UI_PLOTTER.md): native Plotter consumes vector data.

`<dsp_lab/ui_spectrum.hpp>` supplies `dsp_lab::ui::smoothSpectrumNeighbors` for
allocation-free spatial averaging into a distinct output buffer. It takes an
explicit kernel and boundary policy; it does not assume FFT bins, a sample rate,
display bandwidth, power/dB units, or a temporal response. See the
[spectrum display contract](UI_SPECTRUM.md). Both UI headers use the existing
`DSPLab::analysis` include target and are independent of the audio runtime.

## Performance building blocks

[Paired double arithmetic, exact zero-input certificates and serial process timing](RUNTIME_PERFORMANCE.md) document their policies, ownership, examples and limits. These are opt-in APIs; existing kernels and consumer behavior are unchanged.

See [diagnostic runtime profiling](RUNTIME_PROFILE.md) for callback/worker CPU,
bounded JSON reports and read-only exported-ZIP collection. Diagnostic clocks
include overhead and require separate target-device qualification.

## Fixed-point first-order filters

`<dsp_lab/runtime_fixed_filters.hpp>` supplies an explicit signed24 sample-word,
Q22-coefficient recurrence with nearest-even rounding and saturated feedback
history. Link `DSPLab::runtime`; no binary dependency is added. Read the
[arithmetic/state contract](RUNTIME_DSP.md#fixed-first-order-signed24q22-recurrence)
for input bounds, additive feedback sign and adapter responsibilities.

The fixed-point runtime also provides the five-product second-order section
`fixedSecondOrder24Q22`, with separate input/output histories and explicit reset.
See [its signed24/Q22 contract](RUNTIME_DSP.md#fixed-second-order-signed24q22-recurrence)
and the runnable `examples/cpp_runtime_fixed_filters.cpp`. It ships in the same
header and requires no extra dependency or build option.

Checked accumulator arithmetic and explicit status transport are available in
`dsp_lab/runtime_accumulator_flags.hpp` and the `runtime.hpp` umbrella. The
[arithmetic/status contract](RUNTIME_DSP.md#explicit-accumulator56-arithmetic-and-status)
includes raw widths, supported modes, sticky flags, bounded MAC rejection and
architecture-only qualification. Supply actual status at each declared boundary;
the helpers do not recover status from a consumer's register-only carrier.

The same header exposes [separate transfer growth terms](RUNTIME_DSP.md#accumulator-transfer-growth-terms-from-an-actual-pair)
from a complete actual pair. Read the scaling-table contradiction and independent
vendor-model qualification before using those terms in an instruction policy.
`dsp-lab-runtime-transfer-growth-example` builds a synthetic example with CMake.

The same header provides the [pure variable left-shift result and N/V conditions](RUNTIME_DSP.md#pure-variable-left-shift-and-conditions).
Pass the raw unsigned24 control word directly; the helper implements its low6
count semantics for all64 counts without requiring or fabricating a full SR.

When actual incoming status is available, the
[variable left-shift status API](RUNTIME_DSP.md#variable-left-shift-with-actual-status)
also returns complete updated SR for counts0..63, including full-width carry
for encodings56..63. It preserves the earlier bounded API and requires explicit
raw56, SR24 and count24 inputs; it does not infer caller state.


For bounded single-owner transport, include `<dsp_lab/runtime_fixed_fifo.hpp>` and link `DSPLab::runtime`. The [FIFO contract](RUNTIME_DSP.md#fixed-capacity-single-owner-fifo) documents ownership, exact empty/full behavior and explicit startup contents.

Use `<dsp_lab/runtime_stack.hpp>` for checked transformations of actual full16
packed SSH/SSL snapshots, independent numerical SP/SC and actual current SR.
[Its runtime contract](RUNTIME_DSP.md#explicit-dsp56300-stack-snapshots) distinguishes
raw SSH, call-pair and RTI behavior, documents bounded transitions and provides
an architecture-only original-instruction replay. No return-stack depth or mode
projection supplies missing status or inactive slot contents.

`<dsp_lab/runtime_accumulator_rounding.hpp>` provides checked raw56 quantization
with actual SR/scaling/RM, full returned status and unchanged-input failures.
It is included by the ordinary runtime umbrella and `DSPLab::runtime`; no
compiled dependency is introduced. See [the rounding contract](RUNTIME_DSP.md#raw56-accumulator-rounding-with-actual-status).

`<dsp_lab/runtime_accumulator_unary.hpp>` provides pure fullraw56 NEG/ABS with
incoming carry preservation in an explicit ordinary/scaling-none status profile.
See [the runtime contract](RUNTIME_DSP.md#pure-ordinary-unscaled-accumulator56-neg-and-abs)
and `examples/cpp_runtime_accumulator_unary.cpp`; scaled and parallel-bus
compositions require separate consumer qualification.

`<dsp_lab/runtime_accumulator_logic.hpp>` adds ALU-only unsigned24 AND and
one-bit logical left/right shifts of the middle word of a raw56 accumulator.
It preserves extension and fraction words and uses middle-word condition
codes, rather than classifying the whole accumulator. Actual current status
is explicit; parallel moves, bus transfers and timing remain caller-owned.
See [the logical-operation contract](RUNTIME_DSP.md#logical-operations-on-accumulator-middle-words)
and `examples/cpp_runtime_accumulator_logic.cpp`.


The checked middle24 rotate-through-C/complement and raw24 bit-change APIs
are documented in [the runtime contract](RUNTIME_DSP.md#middle-word-rotate-and-complement-raw24-bit-change).
See `examples/cpp_runtime_seed_bit_ops.cpp` and the CMake
`dsp-lab-runtime-seed-bit-ops-example` target; native contracts run via
`python -m unittest discover -s tests -p test_runtime_seed_bit_ops.py -v`.
These operations use explicit current status and do not infer parallel bus effects.

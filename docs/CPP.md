# C++17 analysis API

DSP Lab includes a small, portable, header-only C++ component and an optional
DSP56300 decoder driver and reusable audio runtime. Plugin signal-chain design,
specialized sound kernels and device-specific verification remain in their own
projects; reusable mechanisms compose the shared runtime. A Python installation needs no C++ compiler.

The [optional Vital SIMD adapter](VITAL_RUNTIME.md) has a separate explicit
opt-in target and an external, hash-verified GPL dependency. It is not enabled
by `DSPLab::runtime` or included in the default aggregate runtime header.

For the explicitly enabled, compiled AArch64 block-kernel target, see
[CMSIS-DSP backends](CMSIS_DSP.md). The ordinary analysis/runtime targets remain
portable and header-only.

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
constexpr std::int64_t floor_shift_right(std::int64_t value, unsigned shift) noexcept;
template<unsigned Shift>
constexpr std::int64_t floor_shift_right(std::int64_t value) noexcept;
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

### Integer floor shift

`floor_shift_right` returns the mathematical integer `floor(value / 2^shift)`
for every `std::int64_t` input and every unsigned shift count. Both overloads
are C++17 `constexpr`, `noexcept` and stateless: they allocate no memory, mutate
no storage and add no sample delay. Shift zero returns `value` unchanged;
shift 63 or greater returns -1 for a negative input and zero otherwise. This
includes 64 and `std::numeric_limits<unsigned>::max()`; no exception or masked
hardware-count behavior is implicit. Counts are exponents, not bit masks.

```cpp
static_assert(dsp_lab::floor_shift_right<1>(-3) == -2, "floor, not truncation");
auto result = dsp_lab::floor_shift_right(std::int64_t{-3}, 1); // -2
auto beyond = dsp_lab::floor_shift_right(std::int64_t{-3}, 64); // -1
```

The implementation shifts only nonnegative unsigned magnitudes. For a negative
`value`, `-(value+1)` is representable even at `INT64_MIN`; after its unsigned
shift, `-1-result` stays in range. It uses no negative signed shift,
out-of-range unsigned-to-signed cast, signed overflow, or representation copy.
An optimizer may lower the expression to an arithmetic right-shift instruction;
the public contract does not promise a particular instruction count or speedup.
This is not general signed division or saturation to a caller-selected width.

`tests/cpp/words_test.cpp` compares dynamic and template forms with an independent
division/remainder oracle over edges, power-of-two residues, an exhaustive small
range and deterministic full-width random inputs. It includes a truncation
negative control and is built by `DSP_LAB_BUILD_TESTS=ON` and the Python C++ API
suite. Both source/CMake and wheel installations expose the same header.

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

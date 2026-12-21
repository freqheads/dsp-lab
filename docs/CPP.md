# C++17 analysis API

DSP Lab includes a small, portable, header-only C++ component and an optional
DSP56300 decoder driver. Plugin DSP engines and device-specific verification
remain in their own projects. A Python installation needs no C++ compiler.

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

## Optional bounded DSP56300 capture

`<dsp_lab/dsp56300_capture.hpp>` provides `Dsp56300Capture` when the embedding
application supplies compatible upstream `dsp56kEmu` headers and libraries.
This optional header is not included by the ordinary word API. The consumer
chooses verified NOP sites, register lists, memory spans, capacity and any local
JIT precision request in `Dsp56300CaptureSpec`. Construction preallocates the
records. `install()` replaces those NOPs with DEBUG instructions and invalidates
the affected JIT entries; this is an instrumented variant, not untouched
firmware or an automatic golden-audio guarantee. Never install or restore from
an active generated-code return stack. The embedding backend must establish a
safe setup boundary. `request_precision=false` preserves the current JIT policy.

Use `arm()` to enable recording, `record(i)` to inspect retained records and
`writeJsonl(stream)` outside the callback to export them. Hits continue counting
when unarmed or full, but those callbacks retain no records. Every record stores
the callback's observed PC; a debugger callback is not automatically an exact
before/after instruction observation. Optional execution counters have the
upstream emulator's units, not inferred audio-frame units.

An embedding application can attach read-only external context values:

```cpp
struct ProducerContext { std::uint64_t committed_frames; };
std::uint64_t read_frames(const void* pointer) noexcept {
    return static_cast<const ProducerContext*>(pointer)->committed_frames;
}

dsp_lab::Dsp56300CaptureSpec spec;
spec.pc = verified_nop;
spec.capacity = 128;
spec.context_samplers = {{&producer_context, read_frames}};
```

Each `Dsp56300ContextSampler` holds a nonowning `const void* context` and a
`std::uint64_t (*sample)(const void*) noexcept` function. A null context is valid
for a stateless sampler; a null function is rejected during construction.
The caller must make the sampler nonblocking and allocation-free and must not
change DSP execution. If another thread writes the sampled state, the caller
must provide appropriate synchronization; the example assumes the same thread.
No name, unit, epoch, wrap policy or physical-clock meaning is inferred.

Samplers run in specification order exactly once per retained record, after
reading observed PC and optional execution counters and before register/memory
reads. They do not run when unarmed or full. This ordering describes the
debugger callback, not the instruction retirement phase. Multiple values are
sequential samples, not an atomic snapshot. Records preallocate `context_values`;
callbacks allocate no storage. JSON adds a `context_values` integer array only
when samplers are configured. Empty sampler lists preserve the previous JSON
bytes. Values including `UINT64_MAX` export as exact decimal integers; consumers
must avoid parsing them through a floating-point number type.

Sampler functions, contexts, capture and DSP lifetimes must be coordinated.
Keep the functions and all referenced state alive until callbacks have fully
stopped. Stop the DSP, call `restoreStopped()` to verify and restore owned sites
and detach the debugger, then destroy the capture and its contexts before
unloading callback code. Alternatively, a backend may destroy and detach its DSP
first only when its lifecycle guarantees no further callbacks. Destroying an
attached capture while its DSP can execute is invalid. Failed setup, non-NOP or
duplicate sites, null samplers and changed restore sites are reported rather
than silently replacing another observer or program.

An actual producer-commit counter may establish a useful cadence coordinate,
but sampling it alone does not associate a source buffer with a particular
output frame. The consuming experiment must verify counter implementation,
thread/clock semantics, callback placement, instrumented-versus-untouched audio
and current device state. Synthetic header tests establish API behavior only.

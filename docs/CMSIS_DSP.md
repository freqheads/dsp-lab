# Optional ARM block kernels

DSP Lab can build two optional CMSIS-DSP kernels for **AArch64 NEON**: a
double-precision transposed biquad cascade and elementwise float multiplication.
Portable implementations remain the defaults. Enabling the build option only
makes the backend available; it does not replace any existing plugin algorithm.

CMSIS-DSP upstream revision is pinned to
[`6c27d38bd524ad829e20b2f95d6e792bea6b9b52`](https://github.com/ARM-software/CMSIS-DSP/tree/6c27d38bd524ad829e20b2f95d6e792bea6b9b52).
Configuration checks every source/header used by these kernels against its
reviewed file hash. There is no configure-time download. CMSIS-DSP is an
external Apache-2.0 dependency; its license is installed alongside DSP Lab's MIT
license when the backend is built.

## Build and install

Use a C/C++17 Clang or GCC toolchain targeting AArch64. Supply an external
CMSIS-DSP source checkout at the revision above:

```sh
cmake -S . -B build/cmsis -DCMAKE_BUILD_TYPE=Release \
  -DDSP_LAB_BUILD_CMSIS_NEON=ON \
  -DDSP_LAB_CMSIS_DSP_DIR=/absolute/path/to/CMSIS-DSP \
  -DDSP_LAB_BUILD_TESTS=ON -DDSP_LAB_BUILD_EXAMPLES=ON
cmake --build build/cmsis --parallel
ctest --test-dir build/cmsis --output-on-failure
cmake --install build/cmsis --prefix /absolute/path/to/dsp-lab-arm
```

For cross-compilation, pass a toolchain file targeting the device's architecture,
ABI and libc. Tests must then run on that target; cross-compilation alone is not
a runtime or CPU qualification. ARM32 and x86 keep the portable backend.

The optional library applies strict floating-point flags only to its own source:
`-fno-fast-math`, `-ffp-contract=off`, and IEEE denormals where the compiler
supports that option. It does not change the consumer's flags or floating-point
control register. Explicit CMSIS FMA instructions remain fused.

Consumers link the installed target:

```cmake
find_package(DSPLab CONFIG REQUIRED)
target_link_libraries(MyPlugin PRIVATE DSPLab::cmsis_runtime)
```

Supply the installation prefix in `CMAKE_PREFIX_PATH`. The compiled static
library and its availability definition propagate through this target. Vendor
headers remain private; a deployed plugin needs neither Python, CMSIS source,
nor a separately installed shared library. The ordinary wheel remains portable
and does not contain this architecture-specific binary. Build the optional
library from the source archive or Git checkout.

## Biquad cascade

Header: `<dsp_lab/runtime_blocks.hpp>`; namespace `dsp_lab::runtime`.

```cpp
enum class BlockBackend { portable, cmsisNeon };
enum class TransposedArithmetic { separate, fused };

template<std::size_t Stages,
         BlockBackend Backend = BlockBackend::portable,
         TransposedArithmetic Arithmetic = TransposedArithmetic::separate>
class BiquadCascadeF64;
```

The cascade owns `5*Stages` double coefficients and `2*Stages` double DF2T
states. `Stages` is 1–255. Construction creates unity sections and cleared
state, without heap allocation. Public methods:

| Method | Contract |
| --- | --- |
| `bool setCoefficients(size_t stage, const std::array<double,5>&)` | Accepts `{b0,b1,b2,a1,a2}`, `a0=1`, feedback **subtracted**. Caller designs stable finite coefficients. Out-of-range stage returns false without change. Does not reset history. |
| `bool process(const double* input, double* output, size_t frames)` | Immediate processing; coefficients fixed during the call. Buffers span `frames`, disjoint or exactly in-place. Partial overlap is unsupported. Zero frames accepts null pointers. Nonzero null pointers or count above `UINT32_MAX` returns false before touching state or buffers. |
| `void reset()` | Clears all states to positive zero, retaining coefficients. |
| `const State& state() const` | Read-only `std::array<double,2*Stages>` of DF2T z1,z2 per section. Caller serializes access. |
| `void restoreState(const State&)` | Restores those states; does not change coefficients. No conversion from a different recurrence/state schema is implied. |
| `static constexpr int latencySamples()` | Zero; no lookahead or block accumulation. |

The portable/separate policy uses the established `biquadTransposed<double>`
arithmetic with its default zero threshold of zero. Fused policies use positive
feedback coefficients internally and the following explicit operation order:

```text
direct = b0 * x
y = direct + z1
z1 = fma(-a1, y, fma(b1, x, z2))
z2 = fma(-a2, y, fma(b2, x, +0))
```

CMSIS NEON requires explicit `TransposedArithmetic::fused`; requesting separate
arithmetic is a compile-time error. A portable/fused implementation provides an
independent scalar reference. Compile portable comparison paths without
reassociation or implicit contraction, consistent with other DSP Lab kernels.

Callbacks of 1–3 samples use the same fused scalar recurrence inside the
compiled adapter. They never reach the upstream block kernel and never wait for
a larger block. Calls of at least four samples use CMSIS. This preserves the
state-update law across callback boundaries. Nonfinite containment, stability,
denormal policy, coefficient smoothing/cadence and stereo linking belong to the
caller; the kernel performs no hidden clamps or normalization. Processing uses
no allocations, locks, exceptions or I/O.

```cpp
#include <dsp_lab/runtime_blocks.hpp>
namespace rt = dsp_lab::runtime;
rt::BiquadCascadeF64<3, rt::BlockBackend::cmsisNeon,
                    rt::TransposedArithmetic::fused> filter;
// Call outside concurrent processing; all sections otherwise default to unity.
filter.setCoefficients(0, {.25, .5, .25, -.3, .2});
double input[4]{1.,0.,0.,0.}, output[4]{};
filter.process(input, output, 1);      // immediate tiny-call fallback
filter.process(input+1, output+1, 3);
```

See the runnable [example](../examples/cpp_runtime_blocks.cpp). It builds for
both the portable and enabled CMSIS target. A DF2T cascade is not a replacement
for grouped direct-form-I filters or coefficients changing every sample.

## Float multiplication

```cpp
template<BlockBackend Backend = BlockBackend::portable>
bool multiplyF32(const float* first, const float* second, float* output,
                 std::size_t frames) noexcept;
```

Computes one float multiplication per element without reduction, clipping,
approximation, hidden state, allocation or latency. Each input may alias output
exactly; partial overlap is forbidden. Empty/null/oversized-count rules match
the cascade. CMSIS is used at four samples or more, with an immediate scalar
fallback below that size. Callers own nonfinite and floating-point environment
policy. A compiler-vectorized fused surrounding loop can be faster than a
separate call; benchmark the complete consumer before introducing extra passes
or scratch storage.

## Qualification and Focus applicability

The backend's exactness contract is against the explicitly fused scalar policy,
not against the nonfused default or a different recurrence. Check output and
state across short/irregular blocks, coefficient changes at identical sample
positions, reset/restore, tails, signed zeros, and in-place operation. The
portable path and dependency-free install must keep working without CMSIS.

Focus currently applies grouped direct-form-I analysis/shelf processing and
custom shelf coefficient design. These kernels do not replace that hot path
while preserving its arithmetic and state. No Focus sound-engine backend switch
is enabled by this change. Its visual FFT is a separate future candidate, with
different packing, scratch-buffer and lifetime requirements; Spectrum Off and
Freeze must continue doing no FFT work. Other plugins retain their existing
dependency pins until separately integrated and verified.

The earlier isolated CMSIS prototype showed about 30% less elapsed time for a
three-section filter workload on an Apple ARM Mac, with small nonfused-vs-fused
rounding differences. That result is not a measurement of this reusable wrapper,
Focus, an MPC CPU saving, or audibility. Actual backend/consumer measurements
must be reported separately. Hardware runtime/CPU and listening qualification
remain necessary before device deployment.

### Local measurements through this API

The implemented API was also measured on an Apple ARM Mac with O3, strict
floating-point flags, one warmup and five serial alternating pairs. The filter
workload uses three fixed identical sections, 128-frame blocks and 200,000
blocks. Multiplication is in-place with changing data for 2,000,000 blocks;
it is not a constant product that can be hoisted out of the loop.

| Reference policy/workload | Reference median | CMSIS median | CMSIS elapsed time relative to reference |
| --- | ---: | ---: | ---: |
| Separate-arithmetic filter | 0.257790 s | 0.178693 s | 30.7% less |
| Explicit fused portable filter | 0.151193 s | 0.186924 s | 23.6% more |
| Portable multiplication | 0.024191 s | 0.025894 s | 7.0% more |

These are process wall times including startup on a shared workstation; outside
workloads were uncontrolled. One fused-reference run reached 0.271049 s and is
retained in the raw measurements. The short multiplication runs are particularly
sensitive to startup/scheduling. Checksums match, while full output/state
correctness is established separately by contract tests, not those checksums.
Fixed coefficients may favor compiler specialization, so these workloads are
not representative of every filter design or consumer.

The results do **not** justify blanket CMSIS adoption. In this screen the
portable fused filter was faster than CMSIS, and multiplication did not benefit.
Retain the backend as an explicit target-evaluation choice. Portable separate
arithmetic remains the default because changing arithmetic needs an explicit
consumer policy and sound qualification, even when it times faster.

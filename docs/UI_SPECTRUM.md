# Spatial spectrum-display smoothing

`<dsp_lab/ui_spectrum.hpp>` supplies a C++17 weighted-neighbor operation for
display arrays. It has no audio, FFT, JUCE, image, host or plugin dependency.
The consumer selects its kernel, spatial/bin layout, sample-rate limits, units,
display floor, rendering and update cadence. The helper retains no state and
allocates no memory.

This is **spatial** smoothing: each output combines adjacent values from the
same snapshot. It does not blend with previous frames or add a temporal attack,
release or delay. `runtime_smoothing.hpp` provides separate scalar temporal
interpolation mechanisms when those are needed. This helper does not alter any
audio stream and does not qualify a proprietary host's rendering or RAM use.

## Signature and buffers

```cpp
namespace dsp_lab::ui {
enum class SpectrumBoundary : unsigned int { Clamp, Renormalize };

[[nodiscard]] inline bool smoothSpectrumNeighbors(
    const double* source, std::size_t count, const double* weights,
    std::size_t radius, double* destination, SpectrumBoundary boundary) noexcept;
}
```

- `source` addresses `count` readable finite doubles. Signed values are accepted.
- `weights` addresses `2*radius+1` readable finite, nonnegative doubles. Their
  sum must be finite and strictly positive. Tap zero corresponds to offset
  `-radius`; the last tap corresponds to `+radius`. Symmetry is not required.
- `destination` addresses `count` writable doubles. Its byte range must overlap
  neither `source` nor `weights`, including partial overlaps. Read-only source
  and kernel ranges may overlap each other. Buffers are caller-owned and must
  remain valid without concurrent mutation throughout the call.
- `count==0` returns true without touching any pointers; all other arguments
  are ignored for that empty operation. Otherwise all pointers must be nonnull,
  lengths/spans must not overflow and `boundary` must be a declared enumerator.

The caller must supply the advertised accessible buffers; a C++ pointer cannot
describe capacity, dangling storage or lifetime. The helper detects null,
arithmetic-overflow and byte-range aliasing cases; it does not make invalid
memory accessible.

Invalid arguments, nonfinite source/weights, negative/all-zero/overflowing
weights, aliased output, or an unsupported truncated edge return **false before
any destination write**. The destination remains unchanged on false. A valid
call returns true, writes every output and leaves source/kernel unchanged.
There are no exceptions or persistent objects to reset.

## Kernel and boundaries

For position `i`, each supported tap contributes `weights[k] * source[j]`, with
`j=i+k-radius`. The result is normalized by the sum of supported weights:

| Boundary | Treatment outside `0..count-1` |
| --- | --- |
| `Clamp` | Repeat the nearest endpoint; all kernel taps remain supported. |
| `Renormalize` | Omit unavailable taps and renormalize the remaining weights. Every output must retain at least one strictly positive weight, or the complete call fails without writing. |

The result is a convex weighted average: each value lies between the minimum
and maximum samples with nonzero weights in that neighborhood. Constant
neighborhoods are reproduced exactly, including at edges. A radius-zero
positive kernel is an exact copy into a distinct destination. These are local
averages; boundary repetition does not promise conservation of the sum of all
display values across the entire array.

Accumulation scales samples by the neighborhood's largest absolute value and
normalizes weights before products. This avoids overflowing products for huge
finite inputs. The final result is clamped to the participating neighborhood's
range to contain rounding at extreme values. No particular arithmetic identity
with an unscaled dot product, exact reassociation or proprietary implementation
is claimed. Ordinary finite floating-point semantics are required; fast-math
can remove the specified validation behavior.

The operation is O(`count*(2*radius+1)`) with O(1) local scratch besides the
caller-provided destination. `Renormalize` validates every edge's support before
the output pass. No image surfaces, temporal histories or retained caches are
created.

## Consumer display recipe

For a magnitude/energy spectrum, a consumer may convert each bin's dB value to
linear power, apply its chosen spatial kernel, then convert the result back to
dB. Averaging dB directly has a different meaning and can suppress isolated
peaks substantially. The helper imposes neither conversion nor kernel: log-bin
spacing, power normalization, bandwidth, floors, Nyquist masking, clipping,
input/output consistency, Off/Freeze behavior and current/previous-frame policy
belong to the plugin. Do not smooth unrelated control/DSP curves implicitly.

## Example and verification

The [runnable example](../examples/cpp_ui_spectrum.cpp) applies explicit weights
`[1,4,6,4,1]` (radius two) to `[0,0,1,0,0]`, using endpoint clamping:

```sh
c++ -std=c++17 -Isrc/dsp_lab/include examples/cpp_ui_spectrum.cpp -o /tmp/dsp-lab-ui-spectrum
/tmp/dsp-lab-ui-spectrum
```

Expected output:

```text
0.0625 0.25 0.375 0.25 0.0625
```

Installed Python packages expose the same headers through
`dsp_lab.cpp.get_include()` / `dsp-lab cpp --include-dir`; CMake users may link
`DSPLab::analysis`. The existing flat `include/dsp_lab/*.hpp` resource glob and
CMake directory install include this header without a fallback source copy.

```sh
PYTHONPATH=src python -m unittest discover -s tests -p 'test_ui_spectrum.py' -v
cmake -S . -B build/cpp -DDSP_LAB_BUILD_TESTS=ON -DDSP_LAB_BUILD_EXAMPLES=ON
cmake --build build/cpp --parallel
ctest --test-dir build/cpp --output-on-failure
```

Synthetic tests cover hand-calculated symmetric/asymmetric kernels, both edge
policies, exact constants, empty/radius-zero/single-point cases, finite extremes,
invalid inputs, length/alias guards, unchanged output on rejection and dynamic
allocations. No commercial audio, native-host screenshots, device benchmarks or
sound-fidelity claims are part of these tests.

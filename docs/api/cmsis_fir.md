# Optional double-precision FIR backends

`runtime_fir.hpp` supplies `FirF64` and `PolyphaseFirF64<Kernel>`. `runtime_cmsis_fir.hpp` adds an explicit `CmsisFirF64` adapter. CMSIS is optional: ordinary runtime headers have no CMSIS dependency and no backend is selected automatically.

Both FIR classes accept coefficients in newest-input-first order: `y[n] = sum b[k] * x[n-k]`. `configure(coefficients, maximumInputBlock, stride=1)` allocates/reset state. A stride M emits **phase zero** (`y[0], y[M], ...`) while consuming the entire input block. `reserve(newMaximum)` may grow capacity while preserving filter history. `reset()` clears history without reallocating. These operations belong outside real-time processing. FIR coefficients must contain 1..65535 taps, the maximum block must be positive and fit uint32/storage limits, and stride must be 1..255 and divide the configured block capacity. Invalid dimensions throw during configuration.

`process(input, output, inputCount) noexcept -> bool` performs no allocation. InputCount must not exceed capacity and must be divisible by stride. Invalid dimensions or missing pointers return false before changing buffers. A configured zero-length call permits null pointers. Output capacity is at least inputCount/stride; buffers may be identical (or overlap, since input is copied to owned state before output). Nonfinite samples/coefficients are not sanitized by these low-level kernels. The caller owns finite-input policy. `storageBytes()` reports vector capacity bytes only, excluding object/allocator overhead.

`FirF64` uses four independent output accumulators with newest-first tap order. Under strict floating-point flags, each output retains the simple sequential reference's arithmetic order. It does not silently enable fused operations or associative math. `CmsisFirF64` reverses coefficients for CMSIS's chronological state convention and dispatches stride 1 to arm_fir_f64 and stride M to arm_fir_decimate_f64. CMSIS uses different accumulation order and is **not generally bitwise equivalent**, even when a particular Float-output cohort matches. At CMSIS revision 6c27d38bd524ad829e20b2f95d6e792bea6b9b52, the ordinary f64 FIR has an AArch64 NEON path; the f64 decimator uses scalar/unrolled C. State is owned; CMSIS adapters cannot be copied. Moved-from objects must be configured before reuse.

`PolyphaseFirF64<Kernel>::configure(coefficients, factor, maximumBaseBlock)` constructs one FIR per interpolation phase. The coefficients must contain at least factor taps; factor is 1..255 and capacities must fit size limits. Phase p receives `b[p], b[p+factor], ...`. Output samples interleave phase 0..factor-1. Coefficient gain scaling is explicit and belongs to the caller. `process` requires disjoint input/output, writes inputCount*factor outputs and returns false for invalid/overlapping buffers. Configure/reserve/reset/storageBytes follow the FIR conventions. No latency is added beyond the supplied FIR's response and explicit phase policy. Allocate output/state at setup and retain the configured kernels between calls.

## Build selected CMSIS kernels

Use an explicit external checkout, with its licence retained; no sources are fetched or vendored by the helper:

```python
from dsp_lab.cmsis import compile_f64
build = compile_f64('/source/CMSIS-DSP', '/fresh/build/objects',
    compiler=('clang',), neon=True,
    expected_revision='6c27d38bd524ad829e20b2f95d6e792bea6b9b52')
```

`compile_f64` builds the f64 FIR/decimator and their initializers, using a caller-owned compiler argv and flags. Its default flags are O2, ffp-contract=off and no fast math. It uses HOST-style CMSIS headers, explicit ARM_MATH_NEON and loop-unroll definitions, and records source/header/licence and object hashes. Source/SDK checkout files are not modified. The output directory must be new; failed builds retain diagnostics/build.json and propagate the error. `compiler` and `flags` must be argument sequences, never shell strings. Include the returned header paths/defines in every corresponding C++ compilation and link the returned objects. Cross-compilation requires explicit target flags/compiler; target execution and hardware qualification belong to the consumer. ARM_MATH_NEON must be consistent between C and C++.

CMSIS-DSP is Apache-2.0 licensed. Link only required kernels and include upstream licence/notices with distributed binaries. Enabling an optional CMSIS backend does not grant permission to change an existing product's precision, coefficient design, compiler settings, interpolation/decimation phase or fidelity acceptance policy. Re-run the complete consumer, with state/automation/rate/block changes, not just isolated kernel tests.

## Timing helper

`dsp_lab/benchmark.hpp` provides the non-real-time `dsp_lab::benchmark::measure(operation, warmup, iterations, repeats)`. It returns min/median/max nanoseconds **per operation averaged over each repeat**, plus iteration/repeat counts. It allocates timing storage outside the measured loops and uses compiler fences after operations. The operation should mutate externally observed buffers/state; consume its output too. Timing includes call/fence overhead. It is not a real-time callback scheduler or a worst-case-latency proof. Collect individual callback samples separately when tails matter; keep other CPU-heavy work out of the measurement window.

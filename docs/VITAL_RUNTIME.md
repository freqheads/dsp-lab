# Optional Vital SIMD adapter

DSP Lab supplies a small original adapter to an externally supplied Vital SIMD
header. The default `DSPLab::runtime` target and `<dsp_lab/runtime.hpp>` do not
include or enable it. DSP Lab does not download, vendor or distribute Vital
source in its wheel, source archive or native installation.

The reviewed upstream is `mtytel/vital` commit
`636ca0ef517a4db087a6a08a6a8a5e704e21f836`. Supply the unchanged
`src/synthesis/framework/poly_values.h` with SHA-256
`e31805d35e0c8fe5ba5277f7e6a8ce38dbea1d5c0876f15bf55eca9cb4d4671a`.
The packaged `cmake/vital-source-lock.json` records the pin, origin and license.
The optional CMake target verifies this exact header before configuration
succeeds; it never fetches a missing dependency.

## Build an explicit opt-in

```sh
cmake -S . -B build/vital \
  -DDSP_LAB_ENABLE_VITAL=ON \
  -DDSP_LAB_VITAL_INCLUDE_DIR=/absolute/vital/src/synthesis/framework \
  -DDSP_LAB_BUILD_EXAMPLES=ON -DDSP_LAB_BUILD_TESTS=ON
cmake --build build/vital
ctest --test-dir build/vital --output-on-failure
./build/vital/dsp-lab-vital-example
```

The example prints `0 3 0 -4`. With an installed native or Python CMake package,
set the same opt-in variables before `find_package(DSPLab CONFIG REQUIRED)`
and link `DSPLab::vital_runtime`. This separate target supplies the shared
runtime, external system include path and `DSP_LAB_ENABLE_VITAL=1`.

Python-driven compiler builds can reuse the same pin policy without CMake:

```python
from pathlib import Path
from dsp_lab.cpp import include_flags, vital_include_flags

flags = include_flags() + vital_include_flags(
    Path('/absolute/vital/src/synthesis/framework'))
# Pass flags as argv tokens to the consumer's existing compiler/build helper.
```

`vital_include_flags(framework_dir: Path) -> list[str]` resolves the explicit
directory, checks its header against the installed lock, and returns opt-in,
exact-header-path and system-include compiler tokens. Missing or unqualified
headers raise `ValueError`. It reads files but downloads, copies and modifies
nothing. The exact-header macro binds the include to the checked file even if
another include directory contains a header with the same name. For an
unavoidable shell recipe, use `shlex.join(flags)` instead of hand quoting paths.

Direct compiler users without either setup helper must verify the lock digest
themselves, then add `-DDSP_LAB_ENABLE_VITAL=1` and
`-isystem /absolute/vital/src/synthesis/framework` alongside DSP Lab's include
directory. No sibling-checkout fallback is used.

## API and arithmetic contract

```cpp
#include <dsp_lab/runtime_vital.hpp>
namespace rt = dsp_lab::runtime;

std::array<float, 4> rt::vitalInterpolate4(
    const std::array<float, 4>& from,
    const std::array<float, 4>& to,
    const std::array<float, 4>& fraction) noexcept;
```

Each lane independently computes `from + (to - from) * fraction` with named
subtraction, multiplication and addition operations using the actual upstream
`vital::poly_float` type. Inputs may have ordinary float alignment; SIMD
alignment is unnecessary. Inputs remain unchanged and the returned array owns
its values. No allocation, I/O, locks, signal history or algorithmic latency is
introduced. There is no reset operation or mutable state; independent calls are
thread-safe. Fractions are linear weights, normally in `[0,1]`; the function
does not clamp extrapolation. All inputs and intermediate values should be
finite for ordinary interpolation. Nonfinite values and overflow propagate
according to the active floating-point environment; there is no sanitization.

This API requires IEEE binary32 `float` and four SIMD lanes. It is **not a
double-precision replacement**. A consumer converting doubles to float changes
its numeric contract and must evaluate that explicit approximation. The adapter
does not alter parameter updates, scheduling, resource selection or sample rate.

For a bitwise scalar oracle, compile the test and consumer with the same flags,
`-ffp-contract=off`, and no fast-math/reassociation. The scalar oracle must use
the same subtraction/product/sum order in float. These flags are intentionally
not forced on the whole consumer by `DSPLab::vital_runtime`. Denormal/flush modes
remain caller-owned. Exact endpoints require finite intermediate arithmetic;
for example an overflowing `to-from` is not repaired when the weight is zero.

Upstream selects NEON on Arm and SSE2 on x86. There is no scalar fallback and
the pinned AVX2 branch is unsupported. On AArch32 the adapter temporarily defines
`NEON_ARM32` while including Vital, selecting its supported reciprocal-division
implementation instead of an AArch64-only intrinsic. Interpolation itself uses
no division. Native Arm validation does not establish MPC performance, x86
performance, universal cross-compiler equality or fidelity to another engine.

## Licenses and distribution

DSP Lab's original adapter and optional build configuration are MIT licensed.
The external Vital header is copyright 2013–2019 Matt Tytel and licensed
**GPL-3.0-or-later**. MIT licensing of this adapter does not relicense Vital.

Keeping the dependency optional or external does not remove its obligations
from binaries that incorporate it. Before distributing such a combined program,
provide the applicable GPL notices and license, retain the upstream copyright,
identify any changes, and provide complete corresponding source and build
information under GPL-compatible terms. Include the exact upstream header and
needed combined-program source in the distribution's corresponding-source
delivery. A declaration that unrelated default DSP Lab code is MIT is not a
substitute for the combined program's GPL compliance.

The default DSP Lab package contains no Vital source, fonts, artwork, presets,
branding, firmware or audio. Its normal MIT-only consumers have no new native
dependency. This prototype supplies implementation plumbing and functional
checks; it makes no TI2 sound-match or speed claim.

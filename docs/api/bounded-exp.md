# Experimental bounded normal-input exponential

`<dsp_lab/runtime_bounded_exp.hpp>` exposes opt-in attempts in
`dsp_lab::runtime::experimental`. The published implementation is a bounded
approximation, never an automatic replacement for `std::exp`. Native IEEE
binary64 `double` (eight bytes, radix two, 53 significand bits, maximum exponent
1024, `CHAR_BIT=8`, `FLT_EVAL_METHOD=0`) is a caller precondition before API entry;
do not call it on exotic-width or excess-precision double platforms.

```cpp
double output;
if (!dsp_lab::runtime::experimental::tryNormalDomainExp<9>(x, output))
    output = std::exp(x); // original caller expression; no clamping or fitting
```

See [the runnable example](../../examples/cpp_bounded_exp.cpp). From a checkout:

```sh
c++ -std=c++17 -O2 -fno-fast-math -Isrc/dsp_lab/include examples/cpp_bounded_exp.cpp -o /tmp/dsp-lab-normal-exp
/tmp/dsp-lab-normal-exp
python -m unittest discover -s tests -p test_runtime_bounded_exp.py -v
```

## Checked normal-input attempt

`bool normalExpEnvironment() noexcept` checks the current thread environment.
`template<int Degree=9> bool tryNormalDomainExp(double x, double& output) noexcept`
supports degree 9 or 11 and floor range reduction. Supported inputs are finite
normal binary64 or signed zero in inclusive [-64,64], in the caller's units for
the dimensionless exponent. Subnormals, nonfinite encodings, out-of-range values,
unsupported environments and reduction slivers reject. Input bits are checked
before floating arithmetic, including signaling NaNs. False preserves output
bits; it does not itself invoke a fallback. A successful result is positive and
normal, and both signed zeros return exactly one. No state, allocation, I/O,
history, synchronization, owner lifetime or added audio queue is involved.

The checked API requires nearest rounding and masked traps. On reviewed GNU/
Clang AArch64 it permits FZ off or on, rejects FZ16, DN, enabled IOE/DZE/OFE/UFE/
IXE/IDE traps and AFP FIZ/AH, and reads FPCR on each attempt. On reviewed GNU/
Clang x86_64 it also rejects SSE FTZ/DAZ and requires nearest rounding/masked
traps in both MXCSR and x87. Unknown platforms and fast-math/finite-only builds
reject. Compiler reassociation or excess precision is outside the contract.
The FZ allowance is specific to this normal-input API: accepted kernel operands
and results stay normal or zero, including the small negative n=-1 reduction
region. It does not authorize flushing arbitrary input audio or other DSP state.

Degree 9 and 11 have maintained sampled Decimal error gates of respectively
1.6e-8 and 6e-11 relative error for the composed attempt/original fallback, with
pointwise absolute error bounded by the same limit times the Decimal truth.
Tests cover ordered samples, neighboring reduction boundaries, quiet normals,
signed zero, invalid transactions and ARM FZ0/1 record identity. These are finite
sampled checks, not a global correctly-rounded or strict-monotonicity theorem.

## Retained original APIs

The exact qualified header retains `tryExp<Degree=11, Reduction=floor>` and
`PreparedBoundedExp<Degree=11, Reduction=floor>` plus `ExpReduction`. The original
checked API requires a no-flushing environment and may handle subnormal input;
it has a separate contract from the additive normal-input API. The prepared
owner starts invalid; `prepare()` validates the actual processing thread's
no-flushing environment, `prepared()` queries validity, `reset()` invalidates it,
and `tryExp(x, output)` attempts without per-call environment inspection. The
caller must preserve that same environment for its entire use; cross-thread
preparation does not establish another thread's FP state. False preserves
output. Nearest-reduction degree7/9 variants remain retained rejected attempts
with known downward boundary jumps and are not recommended or admitted.

No API promises `errno`, FP status flags, enabled-trap behavior or exception
timing parity with libm. Do not use it when those observable effects are required.
A consumer must retain its original fallback and independently qualify complete
outputs, controls, stereo, tails, response, target FP environment and actual
fixed-buffer callbacks. This optional shared delivery makes no speed, whole-
consumer sound equality, physical latency or default-promotion claim.

The [retained normal-operand FZ proof revision002](../validation/bounded-exp-normal-fz-proof.md) records the corrected tiny-negative n=-1 branch. Its historical prospective wording is preserved; complete target/SDK and consumer admission remain separate.

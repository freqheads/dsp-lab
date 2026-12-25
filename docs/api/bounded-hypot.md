# Bounded normal-domain hypotenuse (C++17, explicit opt-in)

Include `<dsp_lab/runtime_bounded_hypot.hpp>` explicitly. It is absent from the
aggregate runtime header and replaces no existing magnitude operation.

```cpp
namespace dsp_lab::runtime::experimental {
struct HypotRnePolicy {};
struct BoundedHypotResult { double value; bool fastUsed; };
BoundedHypotResult boundedNormalHypot(double x, double y, HypotRnePolicy) noexcept;
}
```

Arguments and result have the caller's linear units. The function approximates
`sqrt(x*x+y*y)` within its declared domain and calls the literal
`std::hypot(x,y)` elsewhere. `fastUsed` identifies the selected path; it does
not certify consumer quality. Fast values need not equal `std::hypot` bits.
The tag is an explicit caller promise of IEEE binary64 round-to-nearest,
masked traps, correctly rounded multiply/FMA/square root and stable compiler
and denormal policy. It performs no runtime environment query or setter.

## Domain and arithmetic

For the fast path require `max(abs(x),abs(y))` in inclusive `[2^-48,2^48]`.
Every nonzero component must additionally have magnitude at least `2^-511`.
Both signs of zero are permitted as individual components. A bound on the
maximum alone would not prevent a tiny minor component's square from
underflowing; the additional guard is essential.

Representation checks run before floating arithmetic and reject nonfinite,
zero/zero, quiet, huge or otherwise out-of-domain arguments to the original
`std::hypot` call. No clamp, normalization, gain or replacement input occurs.
The result and nonfinite handling of that fallback are the selected platform's
ordinary library result. An unsupported binary format or excess intermediate
precision also selects the library fallback. Fast-math and finite-only builds
are rejected when this header is explicitly included.

Eligible arithmetic is exactly:

```cpp
const double squaredY = y*y;
const double sum = std::fma(x,x,squaredY);
const double value = std::sqrt(sum);
```

All nonzero inputs and square products are normal. The rounded sum is in
`[2^-96,2^97]`, and its square root is normal. Thus ARM FZ may be0 or1 without
flushing any accepted operand/result. Preserve the declared environment for
the complete call; the tag does not validate another processing thread.
Do not enable unsafe reassociation. `errno`, status/exception flags and trap
timing need not match library hypot; no universal FP side-effect parity is
promised. The ordinary fallback still invokes the original library expression.

## Error bound

Let `u=2^-53`, `S=x²+y²` in exact arithmetic and `H=sqrt(S)`. Every rounded
operation here has a normal result. If `p=RN(y²)` and `q=RN(x²+p)` using one
FMA, each rounding has relative error at most `u`. Consequently

`(1-u)² <= q/S <= (1+u)²`.

Taking the exact square root gives a ratio in `[1-u,1+u]`. Rounding that square
root once gives

`(1-u)² <= value/H <= (1+u)²`,

so relative error is at most **`2u+u²`** (approximately `2.221e-16`). This
assumes the stated correctly rounded operations, not an arbitrary math
implementation. Normal binary64 spacing and the half-ULP bound for correctly
rounding `H` give a conservative three-representable-step bound against that
correctly rounded result, including binade boundaries. Tests compare against
that three-ULP limit; sampled one-ULP maxima are finite evidence, not a tighter
universal guarantee. There is no asserted ULP bound against an arbitrary
platform library's own non-correctly-rounded hypot implementation.

## Ownership and example

This stateless function retains no pointer, history, allocation, mutable cache
or channel state. It has no preparation/reset, synchronization, I/O, audio
output or queue. Independent calls may execute concurrently under their own
valid FP environments. Consumers retain threshold, significance, envelope and
acceptance policy. Any consumer API requiring an exact library magnitude must
be explicitly revised before passing an approximate value to it.

[`cpp_bounded_hypot.cpp`](../../examples/cpp_bounded_hypot.cpp) is a runnable
example. Establish the stated environment first:

```sh
c++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off -I"$(dsp-lab cpp --include-dir)" examples/cpp_bounded_hypot.cpp -o /tmp/dsp-lab-bounded-hypot
/tmp/dsp-lab-bounded-hypot
```

It prints `5 1` and separately exercises quiet-input fallback. Link
`DSPLab::runtime` in CMake; no additional library or Python runtime is needed.

## Validation limits

The C++ test covers adversarial boundaries, signs, zeros, quiet/huge values,
unequal components, normal/subnormal squared-result boundaries, quiet/signaling
NaNs and infinities, exact fallback values, allocation freedom and environment
restoration. Native ARM64 scopes exercise RNE with FZ0/FZ1; other targets test
their available environment without an ARM claim. Python independently rounds
the exact dyadic input squared sum by comparing squared representable
midpoints, including ties. Default and disabled contraction are separate runs.
Native ARM assembly screens establish hardware FMA/square-root emission for the
eligible branch; instruction presence supplies no throughput guarantee.

These finite tests do not qualify arbitrary consumers, quiet harmonics,
threshold crossings, stereo behavior, callback deadlines or listening. Require
complete-consumer output and unchanged acceptance gates before any promotion.

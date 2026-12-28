# Bounded three-point minimum value

Include `<dsp_lab/runtime_parabolic_minimum.hpp>` explicitly. The additive
`dsp_lab::runtime::experimental` helper fits a quadratic to three finite,
nonnegative scores at uniformly spaced coordinates `-1, 0, +1`. It evaluates
that quadratic at its minimum over caller-supplied half-sample bounds. No
existing tracker, resolver, confidence law or consumer default calls it.

```cpp
ParabolicMinimumResult refineParabolicMinimum3Point(
    double left, double center, double right,
    double minimumOffset, double maximumOffset) noexcept;
```

Score units are unchanged. Offset units are one original sample interval.
Both bounds must be finite, ordered and within `[-0.5, 0.5]`; a singleton range
or a range excluding zero is allowed. The input-score domain is finite and
nonnegative. A center-only raw fallback remains distinguishable from a fitted
minimum.

| Result field | Contract |
| --- | --- |
| `value` | Refined finite nonnegative value, or the original `center` on refusal. No zero floor is invented. |
| `offset` | Bounded fitted offset after success; zero on refusal. A refused zero offset can lie outside forced bounds and is **not** a qualified minimum. |
| `status` | One of the statuses below. |
| `usable` | Whether the returned value is finite and nonnegative. This can be true for an unrefined raw fallback. |
| `refined()` | True only for `status == refined`; check separately from `usable`. |

| Status | Meaning |
| --- | --- |
| `refined` | Convex fit and bounded full-polynomial evaluation succeeded. |
| `rawInvalidCenter` | Center is negative or nonfinite; raw center returned with `usable=false`. |
| `rawInvalidNeighbors` | A neighbor is negative or nonfinite. |
| `rawInvalidBounds` | Bounds are nonfinite, reversed or outside the supported interval. |
| `rawUnsupportedCurvature` | Curvature is zero or negative. No linear/concave minimum is claimed. |
| `rawNonfiniteArithmetic` | Curvature, unconstrained offset or evaluated value is nonfinite. |
| `rawNegativeValue` | Computed fit has a negative sign, including negative zero that could be an underflowed negative fit; raw center returned. An observed signed-zero center is still allowed. |
| `rawSubnormalInput` | A nonzero subnormal center, neighbor or bound is conservatively left unrefined under every FP mode. |
| `rawUnsupportedMagnitude` | A score exceeds `DBL_MAX/4`; raw fallback occurs before arithmetic, guarding overflow under directed rounding as well as nearest rounding. |

For `a=left`, `b=center`, `c=right`, the helper forms positive curvature
`d=a-2*b+c`, bounds the unconstrained offset `0.5*(a-c)/d`, and evaluates

```text
q(offset) = b + 0.5*(c-a)*offset + 0.5*d*offset*offset.
```

The shorter vertex expression `b-0.25*(a-c)*offset` is valid only at the
unconstrained stationary point. For `(x-1)^2+1/16` clipped to offset `0.5`,
the correct value is `5/16`; that shortcut incorrectly produces `9/16`.

Offset bounds do not ensure a nonnegative fit. The nonnegative triplet
`(1, .01, .02)` has a negative quadratic vertex. The helper returns observed
`.01` with refusal status, rather than turning the fit into a perfect zero.
A forced range can produce a value above the center; that is a valid
constrained evaluation and is not clamped back to the center.

Object-representation guards require IEEE 754 binary64 `double`. They validate
center, neighbors and bounds before any floating-point comparisons. Negative
or nonfinite center rejection has priority, followed by invalid neighbors,
invalid bounds, nonzero subnormal refusal and unsupported magnitude. Both signed zeros are allowed as
observations/bounds. A raw fallback preserves the original center bits,
including a positive subnormal or signed zero. GCC/Clang on the tested native
architectures use an empty integer-register barrier at the bitcast boundary;
the portable fallback uses a volatile integer word. This prevents inline
float-origin rewrites from weakening representation checks under the qualified
native FTZ/DAZ scopes. The portable fallback remains separately subject to
compiler/platform qualification.

Successful fits support score magnitudes through `DBL_MAX/4`, inclusive.
Larger finite, nonnegative observations remain usable as raw scores, but are
not fitted. The conservative representation threshold bounds direct curvature
arithmetic without reading or changing exception flags: an overflow under
directed rounding can saturate to finite `DBL_MAX`, escaping a nonfinite-only
guard. Independent tests cover the exact threshold and its next representable
neighbor under all four standard rounding modes.

Computed negative zero is refused conservatively. For example, the all-normal
triplet `(10*DBL_MIN, DBL_MIN, 1.125*DBL_MIN)` has a negative subnormal fitted
value. With FTZ enabled, its last addition can produce negative zero. Inspecting
the result sign bit retains the observed center instead of accepting an
optimistic zero. This guard does not promise exact-real polynomial evaluation
or bit identity across floating-point policies.

The helper is stateless, allocates no memory, performs no I/O and throws no
exceptions. It owns no arrays, references, history or callback state, requires
no reset, and adds no audio queue or history requirement. It does not change
caller floating-point controls. Ordinary arithmetic can change exception
flags; trapping arithmetic is outside the contract. Rounding and contraction
follow the caller's compiler/runtime policy, without cross-policy bit identity.
Fast-math and finite-only compilation are rejected because they can invalidate
refusal checks.

The helper supplies no pitch, probability, confidence, silence or selection
policy. A consumer can retain integer confidence such as `1-b` while separately
evaluating a ranking score. The consumer must declare its global score domain,
gap policy, raw fallback and endpoints prospectively. If it subsequently
clamps a period to separate frequency limits, the fitted score need not
describe the returned point. It can explicitly use the raw score when
final-period geometry changes. A consumer with an admissible negative raw
score can explicitly retain its old raw policy after `usable=false`; this
helper does not authorize dropping that candidate or changing confidence.

See the [complete example](../../examples/cpp_parabolic_minimum.cpp), using
`1/64+(x-1/4)^2/8`, whose minimum is exactly `1/64` at `1/4`. Build with C++17
and the include directory from `python -m dsp_lab cpp --include-dir`.

The [native contracts](../../tests/cpp/runtime_parabolic_minimum_test.cpp) test
independent known polynomials, forced bounds, negative overshoot, invalid
inputs, overflow, signed-zero fallback, caller controls and allocation hooks
with a positive control. Closed-form stationary harmonic difference curves
illustrate integer-lag ranking bias and a limit of unchanged integer confidence.
Those calculations do not generate audio, run a tracker, reproduce a historical
consumer failure, prove voice pitch correctness, or establish CPU/latency
benefits. They do not resolve weak/missing fundamentals, noise or finite-window
bias.

The separate native denormal tests exercise positive/negative subnormal
centers, neighbors and bounds, raw-bit fallback, reversed/forced ranges, and
the all-normal negative-fit underflow witness. ARM64 tests FZ off/on; native
x86 tests available FTZ/DAZ combinations, each crossed with all four standard
rounding modes. Each mode has an arithmetic positive
control and restores caller controls. These are native-host observations,
not tests on a plugin device or every compiler/architecture.

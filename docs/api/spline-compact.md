# Optional compact RNE factors for uniform natural splines

`<dsp_lab/runtime_spline.hpp>` adds an explicit caller-owned factor owner and an
optional preparation method. Ordinary `prepare`, `evaluate`, defaults and spline
instance layout retain their dev21 definitions. This adds no audio history,
output queue, sample latency or automatic policy selection.

```cpp
using Factors = dsp_lab::runtime::UniformNaturalCubicSplineCompactRneFactors<16, double>;
const Factors factors(Factors::RoundToNearestLifetime{}); // outside processing
const double values[] = {0., 1., 0., 2., 1.};
dsp_lab::runtime::UniformNaturalCubicSpline<16> spline;
if (factors.ready())
    spline.prepareWithCompactRneFactors(factors, values, 5, 10., .5);
```

The [complete runnable example](../../examples/cpp_spline_compact.cpp) checks
value and derivatives against ordinary preparation. From a source checkout:

```sh
c++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off -Isrc/dsp_lab/include examples/cpp_spline_compact.cpp -o /tmp/dsp-lab-spline-compact
/tmp/dsp-lab-spline-compact
python -m unittest discover -s tests -p test_runtime_spline_compact.py -v
```

## Ownership and bounds

`UniformNaturalCubicSplineCompactRneFactors<PrefixCapacity=16, Float=double>`
requires IEEE binary32 or binary64 and `PrefixCapacity >= 2`. Its explicit
`RoundToNearestLifetime` constructor performs a bounded native recurrence and
queries `fegetround` once. `ready()` is false unless rounding is nearest and a
complete stationary factor triple was verified within the prefix. An undersized
prefix is a supported failed preparation. `prefixCapacity()` reports the bound;
`tailIndex()` reports the positive stationary index when ready. Sixteen triples
suffice for the qualified native binary32/64 recipes; no irrational-limit or
epsilon approximation determines the tail.

`factor(index, denominator, sixOverDenominator, reciprocal)` accepts every
positive `size_t` index when ready, including its maximum value, and otherwise
returns false with all outputs unchanged. Index zero is unsupported. The prefix
bounds owner storage and setup work, rather than the number of spline knots.
The immutable owner owns fixed arrays, allocates nothing, retains no input
pointer, and can be shared across serialized calls on distinct splines.

`prepareWithCompactRneFactors(owner, values, count, origin=0, spacing=1)` has the
ordinary spline's value/coordinate units and bounds: valid finite span,
`2 <= count <= Capacity`, finite origin, finite positive spacing and strictly
increasing representable coordinates. Every attempt first invalidates the
spline, including an unready owner or invalid input. Failure leaves size zero;
failed evaluation preserves its output. The value-dependent division and all
value/derivative arithmetic remain literal. Each successful spline copies its
values and factors and retains no owner pointer, so later evaluation does not
require the owner's lifetime. Prepare an inactive spline and publish only on
success when preserving a currently audible model matters. Serialize mutable
operations on each spline; no synchronization is supplied.

## Floating-point contract

The caller promises native binary32/64 precision, FE_TONEAREST throughout owner
use and every optional preparation, and matching compiler contraction/denormal
semantics. The owner does not query the rendering thread's rounding per call.
Preparing on one thread does not enforce another thread's environment. Excess
precision or changing rounding violates the explicit lifetime contract. No
fast-math or trap/exception-status equivalence is promised.

The original recurrence is rounded separately as `d=4-r`, `s=6/d`, `r=1/d`.
A tail is published only after successive complete triples match bitwise and
the reciprocal equals its previous input; identical input bits then establish
the same next factors inductively. Construction can raise FE_INEXACT. Optional
preparation moves/removes those factor divisions and can raise different flags
or raise them at a different time. Enabled traps and strict exception-timing
observation require ordinary preparation. Do not infer a callback speedup,
quality admission, target portability or default promotion from this mechanism.

Independent Fraction/integer ties-to-even tests verify factor bits and the
stationary tails; native tests compare against a frozen dev21 implementation,
including ordinary method text/layout, private active arrays, values and
first/second derivatives, grow/shrink/reset, invalidation, failed output,
unsupported setup rounding, owner destruction and allocation. Both contraction
settings run; ARM additionally checks FZ off/on in the standalone native test.
These bounded synthetic checks do not establish a consumer's complete quality,
response, listening, physical delay or fixed-buffer callback deadline.

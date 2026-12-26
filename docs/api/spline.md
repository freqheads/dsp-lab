# Uniform natural cubic splines (C++17)

Include `<dsp_lab/runtime_spline.hpp>` explicitly and link `DSPLab::runtime`.
This optional header introduces no dependency and changes no previous runtime
header. The caller supplies uniformly spaced scalar knots and owns every
frequency, envelope, table-update, extrapolation and consumer-quality policy.

```cpp
template<std::size_t Capacity, typename Float = double>
class dsp_lab::runtime::UniformNaturalCubicSpline {
    bool prepare(const Float* values, std::size_t count,
                 Float origin = 0, Float spacing = 1) noexcept;
    bool evaluate(Float x, Float& output, unsigned derivativeOrder = 0) const noexcept;
    void reset() noexcept;
    bool valid() const noexcept;
    std::size_t size() const noexcept;
    Float origin() const noexcept;
    Float spacing() const noexcept;
    Float end() const noexcept;
};
```

`Capacity` is at least two and `Float` is a floating-point type. The instance
owns three fixed `Capacity`-element arrays plus scalar metadata; its size does
not grow during setup or queries. Allocate large instances outside an audio
callback. Nothing retains a pointer to the caller's input span. Construction,
setup, query and reset allocate no C++ storage, perform no I/O and take no lock.
One caller serializes all access to a mutable instance.

`prepare` copies `count` finite values and solves the uniform-grid natural
cubic system in `O(count)` time using Thomas elimination. Require
`2 <= count <= Capacity`, a readable `count`-element span, finite `origin`,
finite positive `spacing`, and a finite domain span. The physical knots
`origin + i*spacing` must be strictly increasing and representable; an offset
so large that adjacent coordinates collapse is rejected. Endpoint second
derivatives are zero. Two knots produce a straight line.

**Every setup attempt invalidates the previous spline first.** Success
publishes all copied knots and coefficients together. Any invalid input or
nonfinite intermediate returns false, leaves `size()==0`, and makes queries
unavailable. The implementation never exposes a partial model. When an
application must retain a currently audible model after a rejected setup, it
must prepare an inactive instance and publish it after success. This is an
explicit caller policy rather than an additional hidden coefficient bank.

`evaluate` accepts only finite coordinates inside the inclusive prepared
domain. Order zero returns a scalar value; orders one and two return derivatives
in value-units/coordinate-unit and value-units/coordinate-unit². Other orders,
out-of-domain coordinates, invalid models, or nonfinite arithmetic return false
and preserve `output`. There is no extrapolation. The caller can implement
constant tails or another boundary policy before calling. Exactly representable
knot coordinates return their copied values directly for order zero.

Evaluation locates one interval in `O(1)` time. The interpolant is piecewise
cubic, with continuous first and second derivatives in exact arithmetic. It
matches SciPy's `CubicSpline(..., bc_type='natural')`, rather than SciPy's default
not-a-knot boundary. A natural spline can overshoot the knot range; it is not a
shape-preserving interpolator, limiter, normalization or positivity constraint.
Consumers must validate their own transformed quantities and update transitions.

The stored second derivatives use normalized, unit-spaced knot coordinates.
This avoids forming `spacing*spacing` during preparation. Physical derivatives
apply spacing only during queries. Ordinary `Float` arithmetic follows the
consumer's compiler, contraction and denormal policies; no fast-math or cleanup
mode is forced. Finite data whose intermediate arithmetic overflows can be
rejected even when an ideal mathematical answer exists. Tiny values can
underflow. This API makes no universal precision or overshoot bound.

`reset` invalidates metadata in `O(1)` without clearing the three arrays. Invalid
metadata reports `size=0`, `origin=end=0`, `spacing=1`; the next successful
preparation replaces the active span. There is no signal history, analysis
lookahead or audio queue. Runtime interpolation alone establishes no consumer
latency, acoustic fidelity, stability or CPU-deadline result.

The [runnable example](../../examples/cpp_spline.cpp) checks setup, value/slope
queries, rejected extrapolation and invalidation:

```sh
c++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off \
  -I "$(python -c 'from dsp_lab.cpp import get_include; print(get_include())')" \
  examples/cpp_spline.cpp -o /tmp/dsp-lab-spline-example
/tmp/dsp-lab-spline-example
python -m unittest discover -s tests -p test_runtime_spline.py -v
```

The root CMake example target is `dsp-lab-spline-example`; the installed consumer
example is `cpp-spline`. Tests compare both contraction settings with an
independent 80-digit dense solve and SciPy's natural spline, exercise knot and
C1/C2 endpoint/interior contracts, malformed inputs, overflow, detached ownership,
reset and an allocation hook with a positive control. These mathematical and
packaging checks do not qualify any particular sound or plugin.

## Optional compact exact factors

Use the [compact RNE factor contract](spline-compact.md) for the explicit immutable owner and optional preparation path. Ordinary preparation remains the default.

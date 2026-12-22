# Scalar UI Plotter geometry

**Deprecated for MPC previews.** Native MPC `Plotter` consumes a vector-buffer
interface; an ordinary scalar plugin parameter does not supply that interface.
The earlier interpretation of this helper as MPC scalar-widget geometry is
superseded. Passing these mathematical tests never qualified native MPC
rendering. Use [scalar widget geometry](UI_SCALAR_WIDGETS.md) for the qualified
Meter-cap and ColourBar reference contracts. The existing helper remains
available for generic line/fill calculations and API compatibility.

`<dsp_lab/ui_plotter.hpp>` is a stateless C++17 helper for offline preview and
reference geometry. It maps one scalar to a current-value line plus a fill
rectangle. It has no JUCE, browser, image, audio or proprietary-host dependency.
Consumers own parameter binding, colours, stroke width, clipping, update timing,
interaction and any host-specific assertions. Nothing here captures, installs
or modifies an MPC host or plugin.

This generic geometry does **not** model native MPC `Plotter` parameter binding,
pixel equality, connected-curve interpolation, history rendering or gradients.
It is not an audio/DSP component.

## API

```cpp
namespace dsp_lab::ui {
enum class PlotterDirection : unsigned int { Up, Down, Left, Right };
struct PlotterPoint { double x = 0.; double y = 0.; };
struct PlotterRect {
    double x = 0.; double y = 0.;
    double width = 0.; double height = 0.;
};
struct PlotterGeometry {
    bool valid = false;
    PlotterPoint lineStart{};
    PlotterPoint lineEnd{};
    PlotterRect fillRect{};
};

[[nodiscard]] inline PlotterGeometry scalarPlotterGeometry(
    double normalizedValue, double dataMin, double dataMax, double fillZero,
    double width, double height, PlotterDirection direction) noexcept;
}
```

All inputs are explicit; there are no defaults or shared mutable objects.

| Input/output | Units and meaning |
| --- | --- |
| `normalizedValue` | Scalar value, ordinarily a normalized parameter in 0..1; finite outliers are accepted and clamped to the data interval. |
| `dataMin`, `dataMax` | Endpoints in the same units as the scalar; must be finite with a finite strictly positive difference. They need not be 0 and 1. |
| `fillZero` | Baseline in the **same pre-mapping data units** as the scalar; it is independently clamped to the same data interval. |
| `width`, `height` | Strictly positive finite local pixel dimensions; fractional pixels are supported. |
| `direction` | One of the four declared enumerators. |
| `lineStart`, `lineEnd` | Current-value line endpoints in local pixel coordinates. |
| `fillRect` | Local pixel rectangle `{x,y,width,height}` between current value and the mapped baseline. Empty fill is valid when the values coincide. |
| `valid` | True only for valid finite input/range/direction; check before drawing. |

Coordinates have their origin at the top-left, positive x rightward and positive
y downward. Let `t` be the current value mapped to the data interval and clamped
to 0..1. The line spans the other complete dimension:

| Direction | Current-value position | Line endpoints |
| --- | --- | --- |
| `Up` | `y=(1-t)*height` | `(0,y)` to `(width,y)` |
| `Down` | `y=t*height` | `(0,y)` to `(width,y)` |
| `Left` | `x=(1-t)*width` | `(x,0)` to `(x,height)` |
| `Right` | `x=t*width` | `(x,0)` to `(x,height)` |

The baseline uses the same mapping and direction. The fill rectangle lies
between those positions and spans the other complete dimension. Geometry is
continuous double precision without integer rounding. Endpoints and rectangle
edges lie in inclusive `[0,width]` and `[0,height]`; the right/bottom borders
are valid coordinates. A stroked line can extend beyond its centre geometry,
so the consumer owns clipping and line-thickness treatment.

Nonfinite values in **any** scalar/dimension input, nonpositive dimensions,
equal/reversed data bounds, an overflowing span or an unknown direction return
`PlotterGeometry{}`: `valid=false` and all coordinates zero. No exception is
thrown. Finite scalar/baseline outliers clamp before subtraction, avoiding
overflow for very large out-of-range values.

The call is O(1), has no state/reset/history, allocates no memory and modifies
no caller storage. The returned trivially copyable value belongs to the caller.
No bitmap/cache or graphics context is created. Ordinary finite floating-point
semantics are required; do not use fast-math to remove the documented invalid
input checks.

## Runnable example

The [standalone example](../examples/cpp_ui_plotter.cpp) maps a value of 0.25 into
an upward 12x100-pixel plot with baseline 0:

```sh
c++ -std=c++17 -Isrc/dsp_lab/include examples/cpp_ui_plotter.cpp -o /tmp/dsp-lab-ui-plotter
/tmp/dsp-lab-ui-plotter
```

Expected output:

```text
line 0 75 12 75
fill 0 75 12 25
```

From an installed Python package, use the include directory returned by
`dsp-lab cpp --include-dir` or `dsp_lab.cpp.get_include()`. CMake consumers may
link `DSPLab::analysis`; both source installs and wheels ship the same flat
`include/dsp_lab/*.hpp` header glob. Compiled consumers need no Python runtime.

## Verification

```sh
PYTHONPATH=src python -m unittest discover -s tests -p 'test_ui_plotter.py' -v
cmake -S . -B build/cpp -DDSP_LAB_BUILD_TESTS=ON -DDSP_LAB_BUILD_EXAMPLES=ON
cmake --build build/cpp --parallel
ctest --test-dir build/cpp --output-on-failure
```

The synthetic native contracts cover hand-calculated directional geometry,
nondefault data intervals, baseline mapping, endpoint clamping, nonfinite and
invalid inputs, degenerate fills, mirrored/bounded geometry and allocations.
The Python runner also compiles and executes the documented example. These
checks qualify this shared helper, not an MPC binary's rasterization, widget
parsing, device RAM, touch interaction or a plugin's audio/parameter behavior.

# Scalar meter and ColourBar reference geometry

`<dsp_lab/ui_scalar_widgets.hpp>` supplies original, allocation-free C++17
geometry for current-value meter caps and unipolar bottom-up ColourBars.
It has no graphics, image, cache, audio or host dependency. It expresses the
observed scalar-widget contract as explicit arithmetic; consumers own the
bindings, drawing and clipping. It does not establish device rendering, RAM,
touch or audio acceptance. No host implementation or vendor source is included.

The API replaces the earlier MPC-scalar interpretation of
[`scalarPlotterGeometry`](UI_PLOTTER.md): native MPC Plotter requires vector
data. A scalar meter cap is instead an independently painted rectangle, and
ColourBar is a scalar slider painter. Neither needs generated images.

## API and ownership

```cpp
namespace dsp_lab::ui {
enum class ScalarDirection : unsigned int { Up, Down, Left, Right };
struct ScalarRect { double x = 0., y = 0., width = 0., height = 0.; };
struct ScalarGeometry { bool valid = false; ScalarRect rect{}; };

[[nodiscard]] inline ScalarGeometry scalarMeterCapGeometry(
    double value, double minimum, double maximum, double width, double height,
    ScalarDirection direction, double capSize, bool invert = false) noexcept;

[[nodiscard]] inline ScalarGeometry scalarColourBarGeometry(
    double normalizedValue, double width, double height,
    ScalarDirection direction = ScalarDirection::Up,
    double inset = 2., double minimumFill = 2.) noexcept;
}
```

Coordinates are local pixels, with top-left origin and positive y downward.
Dimensions and policies are doubles to avoid integer conversion overflow in
the shared arithmetic. For host pixel correspondence pass the host's resolved
integer dimensions and integer cap thickness. Layout scaling and integer-bound
rounding belong to the consumer; fractional authored bounds can differ by a
pixel after host resolution. Results are caller-owned, trivially copyable values.
Calls are O(1), `noexcept`, have no state/history/reset or timing, allocate no
memory, and create no image or graphics context. No input storage is modified.

## Current-value meter cap

`value`, `minimum` and `maximum` share units. The finite increasing range must
have a finite positive span. Values outside it clamp before subtraction.
The mapped position `n` lies in 0..1; `invert` changes it to `1-n`.
`width`, `height` and `capSize` must be finite and strictly positive.

Let `s=floor(capSize/2)`. The rectangle spans the other full dimension:

| Direction | Returned rectangle `{x,y,width,height}` |
| --- | --- |
| Up | `{0, trunc((1-n)*height)-s, width, capSize}` |
| Down | `{0, trunc(n*height)-s, width, capSize}` |
| Left | `{trunc((1-n)*width)-s, 0, capSize, height}` |
| Right | `{trunc(n*width)-s, 0, capSize, height}` |

The helper deliberately returns an **unclipped** rectangle. A cap at the top,
bottom or beyond a very short widget overhangs its local bounds. Clip in the
consumer. The `peakHold` naming in an MPC skin does not imply hold in this
geometry: direct parameter binding follows current values; a hold modifier is
a separate caller policy. An image-free MPC Meter v3 can bind its cap while
leaving all three image names empty. This helper does not host that widget.

## Unipolar bottom-up ColourBar

Only `ScalarDirection::Up` is currently qualified and supported for this API;
other directions return invalid. `normalizedValue` is already normalized and
finite outliers clamp to 0..1. The dimensions must be finite and positive;
`inset` and `minimumFill` must be finite and nonnegative.

```text
innerWidth  = max(width  - 2*inset, 0)
innerHeight = max(height - 2*inset, 0)
length      = max(trunc(innerHeight*n), minimumFill)
rect        = {inset, inset + innerHeight - length, innerWidth, length}
```

The default 2-pixel minimum remains visible at zero. It also remains when the
inner height collapses to zero; a narrow widget has zero inner width. These
valid degenerate rectangles retain the native minimum-fill behavior. They are
unclipped, so the consumer must clip overhangs. To preview a fill reaching the
edge of a desired region, compose a child with explicit overscan and clip it in
the parent; this helper does not hide that layout policy.

Any nonfinite argument, nonpositive outer dimension, invalid meter range,
unsupported direction, negative ColourBar policy, or overflowing intermediate
returns `ScalarGeometry{}`: `valid=false`, all rectangle fields zero. Invalid
cap thickness also returns invalid. Ordinary finite floating-point semantics
are required; do not use fast-math to remove validation checks.

## Build and verify

```sh
c++ -std=c++17 -Isrc/dsp_lab/include examples/cpp_ui_scalar_widgets.cpp -o /tmp/dsp-lab-scalar-widgets
/tmp/dsp-lab-scalar-widgets
PYTHONPATH=src python -m unittest discover -s tests -p 'test_ui_scalar_widgets.py' -v
cmake -S . -B build/cpp -DDSP_LAB_BUILD_TESTS=ON -DDSP_LAB_BUILD_EXAMPLES=ON
cmake --build build/cpp --parallel
ctest --test-dir build/cpp --output-on-failure
```

The example prints `cap 0 74 5 3` and `bar 2 77 5 25`. Tests check floor,
midpoint/full values, truncation, four cap directions, inversion, explicit
ranges and policies, degenerate inner areas, caller-owned clipping, nonfinite
inputs and zero allocations with a positive-control allocation counter.

Both source installs and wheels ship the header through the existing
`include/dsp_lab/*.hpp` resource glob. Use `dsp_lab.cpp.get_include()` or link
`DSPLab::analysis`. A compiled consumer needs no Python runtime.

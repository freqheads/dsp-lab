// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>

namespace dsp_lab::ui {

enum class ScalarDirection : unsigned int { Up, Down, Left, Right };

struct ScalarRect {
    double x = 0.;
    double y = 0.;
    double width = 0.;
    double height = 0.;
};

struct ScalarGeometry {
    bool valid = false;
    ScalarRect rect{};
};

namespace scalar_widget_detail {
inline double unitPosition(double value, double minimum, double maximum,
                           double span) noexcept {
    if (value <= minimum)
        return 0.;
    if (value >= maximum)
        return 1.;
    return (value - minimum) / span;
}
} // namespace scalar_widget_detail

// Current-value rectangle for an image-free scalar meter cap. Dimensions and
// capSize are pixels; pass the host's resolved integer dimensions for its pixel
// quantization. Finite outliers clamp to minimum/maximum before normalization.
// The returned rectangle is NOT clipped; its center may lie on a widget edge.
// Invalid inputs return an all-zero invalid aggregate. No state/allocation/GUI.
[[nodiscard]] inline ScalarGeometry scalarMeterCapGeometry(
    double value, double minimum, double maximum, double width, double height,
    ScalarDirection direction, double capSize, bool invert = false) noexcept {
    if (!std::isfinite(value) || !std::isfinite(minimum) ||
        !std::isfinite(maximum) || !std::isfinite(width) ||
        !std::isfinite(height) || !std::isfinite(capSize) ||
        width <= 0. || height <= 0. || capSize <= 0.)
        return {};
    const double span = maximum - minimum;
    if (!(span > 0.) || !std::isfinite(span))
        return {};
    double position = scalar_widget_detail::unitPosition(value, minimum, maximum, span);
    if (invert)
        position = 1. - position;
    const double halfCap = std::floor(capSize / 2.);
    ScalarGeometry result;
    switch (direction) {
    case ScalarDirection::Up:
        result.rect = {0., std::trunc((1. - position) * height) - halfCap, width, capSize};
        break;
    case ScalarDirection::Down:
        result.rect = {0., std::trunc(position * height) - halfCap, width, capSize};
        break;
    case ScalarDirection::Left:
        result.rect = {std::trunc((1. - position) * width) - halfCap, 0., capSize, height};
        break;
    case ScalarDirection::Right:
        result.rect = {std::trunc(position * width) - halfCap, 0., capSize, height};
        break;
    default:
        return {};
    }
    result.valid = true;
    return result;
}

// Unipolar bottom-up native ColourBar fill. normalizedValue is already 0..1;
// finite outliers clamp. Only Up is qualified by this API; other directions
// return invalid. Explicit inset/minimumFill are pixel policies. At zero the
// minimum fill remains, including when the inner height is zero. Callers must
// clip the returned rectangle, and own host integer-bound quantization.
[[nodiscard]] inline ScalarGeometry scalarColourBarGeometry(
    double normalizedValue, double width, double height,
    ScalarDirection direction = ScalarDirection::Up,
    double inset = 2., double minimumFill = 2.) noexcept {
    if (!std::isfinite(normalizedValue) || !std::isfinite(width) ||
        !std::isfinite(height) || !std::isfinite(inset) ||
        !std::isfinite(minimumFill) || width <= 0. || height <= 0. ||
        inset < 0. || minimumFill < 0. || direction != ScalarDirection::Up)
        return {};
    const double twiceInset = 2. * inset;
    if (!std::isfinite(twiceInset))
        return {};
    const double innerWidth = std::max(width - twiceInset, 0.);
    const double innerHeight = std::max(height - twiceInset, 0.);
    const double position = std::min(std::max(normalizedValue, 0.), 1.);
    const double length = std::max(std::trunc(innerHeight * position), minimumFill);
    const double y = inset + innerHeight - length;
    if (!std::isfinite(y))
        return {};
    return {true, {inset, y, innerWidth, length}};
}

} // namespace dsp_lab::ui

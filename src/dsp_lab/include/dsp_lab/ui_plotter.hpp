// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>

namespace dsp_lab::ui {

enum class PlotterDirection : unsigned int { Up, Down, Left, Right };

struct PlotterPoint {
    double x = 0.;
    double y = 0.;
};

struct PlotterRect {
    double x = 0.;
    double y = 0.;
    double width = 0.;
    double height = 0.;
};

struct PlotterGeometry {
    bool valid = false;
    PlotterPoint lineStart{};
    PlotterPoint lineEnd{};
    PlotterRect fillRect{};
};

// DEPRECATED FOR MPC PREVIEWS: native MPC Plotter requires vector-buffer data;
// scalar parameter binding is unsupported. Retained as generic mathematical
// reference geometry for compatibility. Use ui_scalar_widgets.hpp for the
// qualified scalar Meter cap / ColourBar contracts. This is not a host model.
// Stateless scalar-plot preview/reference geometry, not a host rasterizer.
// Values and fillZero share the caller's dataMin/dataMax units (usually 0..1).
// Coordinates are local pixels: origin top-left, x right, y down. Positive
// finite width/height and an increasing finite span are required. Out-of-range
// finite values clamp to the range; any invalid input returns an all-zero,
// invalid result. No state, allocation, rounding, stroke width or clipping.
[[nodiscard]] inline PlotterGeometry scalarPlotterGeometry(
    double normalizedValue, double dataMin, double dataMax, double fillZero,
    double width, double height, PlotterDirection direction) noexcept {
    if (!std::isfinite(normalizedValue) || !std::isfinite(dataMin) ||
        !std::isfinite(dataMax) || !std::isfinite(fillZero) ||
        !std::isfinite(width) || !std::isfinite(height) || width <= 0. || height <= 0.)
        return {};
    const double span = dataMax - dataMin;
    if (!(span > 0.) || !std::isfinite(span))
        return {};
    const auto position = [dataMin, dataMax, span](double value) noexcept {
        // Clamp before subtracting, including huge finite values outside range.
        if (value <= dataMin)
            return 0.;
        if (value >= dataMax)
            return 1.;
        return (value - dataMin) / span;
    };
    const double value = position(normalizedValue);
    const double zero = position(fillZero);
    PlotterGeometry result;
    switch (direction) {
    case PlotterDirection::Up:
    case PlotterDirection::Down: {
        const bool up = direction == PlotterDirection::Up;
        const double y = (up ? 1. - value : value) * height;
        const double baseline = (up ? 1. - zero : zero) * height;
        result.lineStart = {0., y};
        result.lineEnd = {width, y};
        result.fillRect = {0., y < baseline ? y : baseline, width, std::abs(y - baseline)};
        break;
    }
    case PlotterDirection::Left:
    case PlotterDirection::Right: {
        const bool left = direction == PlotterDirection::Left;
        const double x = (left ? 1. - value : value) * width;
        const double baseline = (left ? 1. - zero : zero) * width;
        result.lineStart = {x, 0.};
        result.lineEnd = {x, height};
        result.fillRect = {x < baseline ? x : baseline, 0., std::abs(x - baseline), height};
        break;
    }
    default:
        return {};
    }
    result.valid = true;
    return result;
}

} // namespace dsp_lab::ui

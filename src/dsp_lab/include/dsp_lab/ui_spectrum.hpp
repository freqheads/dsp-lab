// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace dsp_lab::ui {

enum class SpectrumBoundary : unsigned int { Clamp, Renormalize };

namespace spectrum_detail {
inline bool overlaps(const void* first, std::size_t firstBytes,
                     const void* second, std::size_t secondBytes) noexcept {
    const auto a = reinterpret_cast<std::uintptr_t>(first);
    const auto b = reinterpret_cast<std::uintptr_t>(second);
    // Invalid wrapping spans are rejected as overlapping, before dereference.
    const auto maximum = std::numeric_limits<std::uintptr_t>::max();
    if (firstBytes > maximum - a || secondBytes > maximum - b)
        return true;
    return a < b + secondBytes && b < a + firstBytes;
}
inline bool index(std::size_t point, std::size_t tap, std::size_t radius,
                  std::size_t count, SpectrumBoundary boundary,
                  std::size_t& result) noexcept {
    if (tap < radius) {
        const auto distance = radius - tap;
        if (distance > point) {
            if (boundary == SpectrumBoundary::Renormalize)
                return false;
            result = 0;
        } else
            result = point - distance;
    } else {
        const auto distance = tap - radius;
        if (distance >= count - point) {
            if (boundary == SpectrumBoundary::Renormalize)
                return false;
            result = count - 1;
        } else
            result = point + distance;
    }
    return true;
}
} // namespace spectrum_detail

// Spatial weighted-neighbor averaging, not temporal filtering or an audio DSP.
// Caller supplies count source/output doubles and 2*radius+1 kernel doubles.
// Input and kernel may share read-only storage. Output must overlap neither.
// Weights must be finite/nonnegative with finite positive sum; values finite.
// Invalid input returns false without writing output; count==0 is a true no-op.
// O(count*kernel size), fixed scratch, no allocation or retained state. See
// docs/UI_SPECTRUM.md for edge, numerical, buffer and preview-only contracts.
[[nodiscard]] inline bool smoothSpectrumNeighbors(
    const double* source, std::size_t count, const double* weights,
    std::size_t radius, double* destination, SpectrumBoundary boundary) noexcept {
    if (!count)
        return true;
    const auto maximum = std::numeric_limits<std::size_t>::max();
    if (!source || !weights || !destination || count > maximum / sizeof(double) ||
        radius > (maximum - 1) / 2 ||
        (boundary != SpectrumBoundary::Clamp && boundary != SpectrumBoundary::Renormalize))
        return false;
    const std::size_t taps = 2 * radius + 1;
    if (taps > maximum / sizeof(double) ||
        spectrum_detail::overlaps(source, count * sizeof(double), destination, count * sizeof(double)) ||
        spectrum_detail::overlaps(weights, taps * sizeof(double), destination, count * sizeof(double)))
        return false;
    double total = 0.;
    for (std::size_t k = 0; k < taps; ++k) {
        if (!std::isfinite(weights[k]) || weights[k] < 0.)
            return false;
        total += weights[k];
    }
    if (!(total > 0.) || !std::isfinite(total))
        return false;
    for (std::size_t i = 0; i < count; ++i)
        if (!std::isfinite(source[i]))
            return false;
    // Establish nonzero support for every truncated edge before any output write.
    if (boundary == SpectrumBoundary::Renormalize)
        for (std::size_t i = 0; i < count; ++i) {
            double support = 0.;
            for (std::size_t k = 0; k < taps; ++k) {
                std::size_t j;
                if (spectrum_detail::index(i, k, radius, count, boundary, j))
                    support += weights[k];
            }
            if (!(support > 0.))
                return false;
        }
    for (std::size_t i = 0; i < count; ++i) {
        double minimum = 0., maximumValue = 0., scale = 0., support = 0.;
        bool first = true;
        for (std::size_t k = 0; k < taps; ++k) {
            std::size_t j;
            if (weights[k] == 0. || !spectrum_detail::index(i, k, radius, count, boundary, j))
                continue;
            const double value = source[j];
            if (first) {
                minimum = maximumValue = value;
                first = false;
            } else {
                if (value < minimum)
                    minimum = value;
                if (value > maximumValue)
                    maximumValue = value;
            }
            const double magnitude = std::abs(value);
            if (magnitude > scale)
                scale = magnitude;
            support += weights[k];
        }
        if (minimum == maximumValue) {
            destination[i] = minimum;
            continue;
        }
        // Normalize both values and weights before products. This keeps finite
        // extreme inputs bounded and preserves an exact constant neighborhood.
        double sum = 0.;
        for (std::size_t k = 0; k < taps; ++k) {
            std::size_t j;
            if (weights[k] != 0. && spectrum_detail::index(i, k, radius, count, boundary, j))
                sum += (weights[k] / support) * (source[j] / scale);
        }
        if (sum < -1.)
            sum = -1.;
        if (sum > 1.)
            sum = 1.;
        double result = scale * sum;
        if (result < minimum)
            result = minimum;
        if (result > maximumValue)
            result = maximumValue;
        destination[i] = result;
    }
    return true;
}

} // namespace dsp_lab::ui

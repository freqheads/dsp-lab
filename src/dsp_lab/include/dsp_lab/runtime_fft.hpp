// SPDX-License-Identifier: MIT
#pragma once
#include <complex>
#include <cstddef>
#include <utility>
namespace dsp_lab::runtime {
// Precondition: size is a power of two >=2; values has size entries, roots
// has size/2 forward twiddles. Caller owns tables, windowing and permutation.
// No allocation, normalization, or changes to entries beyond size.
template <class Values, class Roots>
inline void fftButterflies(Values &values, std::size_t size, const Roots &roots,
                           bool inverse = false) noexcept {
    for (std::size_t length = 2; length <= size; length *= 2) {
        const auto half = length / 2, stride = size / length;
        for (std::size_t offset = 0; offset < size; offset += length)
            for (std::size_t i = 0; i < half; ++i) {
                const auto w = inverse ? std::conj(roots[i * stride]) : roots[i * stride];
                const auto a = values[offset + i];
                const auto b = values[offset + i + half] * w;
                values[offset + i] = a + b;
                values[offset + i + half] = a - b;
            }
    }
}
// Apply a valid caller-owned bit-reversal permutation in place.
template <class Values, class Indices>
inline void fftBitReverse(Values &values, std::size_t size, const Indices &reverse) noexcept {
    for (std::size_t i = 0; i < size; ++i)
        if (i < static_cast<std::size_t>(reverse[i]))
            std::swap(values[i], values[reverse[i]]);
}
} // namespace dsp_lab::runtime

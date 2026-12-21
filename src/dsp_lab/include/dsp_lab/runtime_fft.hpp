// SPDX-License-Identifier: MIT
#pragma once
#include <complex>
#include <cstddef>
#include <utility>
namespace dsp_lab::runtime {
// Precondition: size is a power of two >=2; values has size entries, roots
// has size/2 forward twiddles. Caller owns tables, windowing and permutation.
// The active size must fit the signed loop index (including its final doubling).
// Signed indexing preserves the original consumer kernels and compiler lowering.
// No allocation, normalization, or changes to entries beyond size.
// Keep the original consumer's numerical optimization context. GCC can lower
// complex multiplication differently when this loop becomes an outlined call.
template <class Values, class Roots>
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
inline void fftButterflies(Values &values, std::size_t size, const Roots &roots,
                           bool inverse = false) noexcept {
    const int count = static_cast<int>(size);
    for (int length = 2; length <= count; length *= 2) {
        const int half = length / 2, stride = count / length;
        for (int offset = 0; offset < count; offset += length)
            for (int i = 0; i < half; ++i) {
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
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
inline void fftBitReverse(Values &values, std::size_t size, const Indices &reverse) noexcept {
    for (int i = 0; i < static_cast<int>(size); ++i)
        if (i < static_cast<int>(reverse[i]))
            std::swap(values[i], values[reverse[i]]);
}
} // namespace dsp_lab::runtime

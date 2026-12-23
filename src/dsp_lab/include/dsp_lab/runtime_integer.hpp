// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

namespace dsp_lab::runtime {

// native selects two independent AArch64 NEON lanes when available, otherwise
// the portable implementation. Neither backend adds rounding or saturation.
enum class IntegerDotBackend { portable, native };

// Return sum(coefficients[term] * values[term][lane]), term=0..4, lane=0..1.
// Every product is a signed32 x signed32 -> signed64 widening multiplication.
// PRECONDITION: every ordered partial sum fits int64_t. A sufficient condition
// is sum(abs(product)) <= INT64_MAX for each lane; signed24 coefficients and
// inputs always satisfy it (the absolute sum is at most 5 * 2^46 < 2^49).
// Bounds are unchecked. There is no shifting, per-product rounding, saturation,
// horizontal reduction, allocation, state mutation, or added sample latency.
template <IntegerDotBackend Backend = IntegerDotBackend::native>
inline std::array<std::int64_t, 2> dot5I32x2(
    const std::array<std::int32_t, 5>& coefficients,
    const std::array<std::array<std::int32_t, 2>, 5>& values) noexcept {
#if defined(__aarch64__) && defined(__ARM_NEON)
    if constexpr (Backend == IntegerDotBackend::native) {
        auto sum = vmull_n_s32(vld1_s32(values[0].data()), coefficients[0]);
        sum = vmlal_n_s32(sum, vld1_s32(values[1].data()), coefficients[1]);
        sum = vmlal_n_s32(sum, vld1_s32(values[2].data()), coefficients[2]);
        sum = vmlal_n_s32(sum, vld1_s32(values[3].data()), coefficients[3]);
        sum = vmlal_n_s32(sum, vld1_s32(values[4].data()), coefficients[4]);
        std::array<std::int64_t, 2> result{};
        vst1q_s64(result.data(), sum);
        return result;
    }
#endif
    std::array<std::int64_t, 2> result{};
    for (std::size_t term = 0; term < coefficients.size(); ++term) {
        result[0] += std::int64_t(coefficients[term]) * values[term][0];
        result[1] += std::int64_t(coefficients[term]) * values[term][1];
    }
    return result;
}

} // namespace dsp_lab::runtime

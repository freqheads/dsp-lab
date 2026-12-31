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

// native selects AArch64 NEON when available, otherwise the portable path.
enum class IntegerTransferBackend { portable, native };

namespace detail {
// Portable floor division by a power of two, including INT64_MIN. Unsigned
// conversion is modulo 2^64; complementing a negative word fits signed64.
template<unsigned Shift>
inline std::int64_t floorShiftI64(std::int64_t value) noexcept {
    const auto bits = static_cast<std::uint64_t>(value);
    return value < 0 ? -1 - static_cast<std::int64_t>((~bits) >> Shift)
                     : static_cast<std::int64_t>(bits >> Shift);
}
template<unsigned OutputBits>
inline std::int32_t clampSignedI64(std::int64_t value) noexcept {
    constexpr auto low = -(std::int64_t{1} << (OutputBits - 1));
    constexpr auto high = (std::int64_t{1} << (OutputBits - 1)) - 1;
    return static_cast<std::int32_t>(value < low ? low : (value > high ? high : value));
}
} // namespace detail

// Portable floor(input / 2^RightShift), then signed OutputBits saturation.
// All signed64 inputs are valid; input is unchanged. No rounding to nearest,
// allocation, mutable state, exceptions, latency or native saturation flags.
template<unsigned RightShift, unsigned OutputBits>
inline std::array<std::int32_t, 2> floorShiftClampI64x2(
    const std::array<std::int64_t, 2>& input) noexcept {
    static_assert(RightShift >= 1 && RightShift <= 32, "RightShift must be in [1, 32]");
    static_assert(OutputBits >= 1 && OutputBits <= 32, "OutputBits must be in [1, 32]");
    return {detail::clampSignedI64<OutputBits>(detail::floorShiftI64<RightShift>(input[0])),
            detail::clampSignedI64<OutputBits>(detail::floorShiftI64<RightShift>(input[1]))};
}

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
    // Express each lane as its own ordered scalar reduction, with no paired
    // reduction that could combine the independent lane accumulators.
    for (std::size_t lane = 0; lane < result.size(); ++lane) {
        std::int64_t sum = 0;
        for (std::size_t term = 0; term < coefficients.size(); ++term)
            sum += std::int64_t(coefficients[term]) * values[term][lane];
        result[lane] = sum;
    }
    return result;
}

// Divide each independent lane by 2^RightShift, round to nearest with ties to
// even, then clamp to signed OutputBits. No per-term rounding is implied.
// PRECONDITION: input[lane] <= INT64_MAX - 2^(RightShift-1); INT64_MIN is valid.
// This positive headroom permits the native prebias without signed overflow.
// Bounds are unchecked. Inputs remain unchanged; no owned state, allocation,
// exceptions, or sample latency. Native saturation may set AArch64 FPSR.QC.
template <unsigned RightShift, unsigned OutputBits,
          IntegerTransferBackend Backend = IntegerTransferBackend::native>
inline std::array<std::int32_t, 2> roundShiftEvenClampI64x2(
    const std::array<std::int64_t, 2>& input) noexcept {
    static_assert(RightShift >= 1 && RightShift <= 32,
                  "RightShift must be in [1, 32]");
    static_assert(OutputBits >= 1 && OutputBits <= 32,
                  "OutputBits must be in [1, 32]");
    if constexpr (RightShift >= 1 && RightShift <= 32 &&
                  OutputBits >= 1 && OutputBits <= 32) {
        constexpr auto half = std::uint64_t{1} << (RightShift - 1);
        constexpr auto mask = (std::uint64_t{1} << RightShift) - 1;
#if defined(__aarch64__) && defined(__ARM_NEON)
        if constexpr (Backend == IntegerTransferBackend::native) {
            constexpr auto low = -(std::int64_t{1} << (OutputBits - 1));
            constexpr auto high = (std::int64_t{1} << (OutputBits - 1)) - 1;
            const auto values = vld1q_s64(input.data());
            const auto odd = vandq_s64(vshrq_n_s64(values, RightShift), vdupq_n_s64(1));
            const auto bias = vaddq_s64(vdupq_n_s64(static_cast<std::int64_t>(half - 1)), odd);
            // Saturating narrowing is essential even when OutputBits < 32:
            // valid int64 inputs can shift to values far outside signed32.
            const auto narrowed = vqshrn_n_s64(vaddq_s64(values, bias), RightShift);
            const auto clamped = vmax_s32(vdup_n_s32(static_cast<std::int32_t>(low)),
                vmin_s32(vdup_n_s32(static_cast<std::int32_t>(high)), narrowed));
            std::array<std::int32_t, 2> result{};
            vst1_s32(result.data(), clamped);
            return result;
        }
#endif
        std::array<std::int32_t, 2> result{};
        for (std::size_t lane = 0; lane < result.size(); ++lane) {
            const auto bits = static_cast<std::uint64_t>(input[lane]);
            auto rounded = detail::floorShiftI64<RightShift>(input[lane]);
            const auto remainder = bits & mask;
            if (remainder > half ||
                (remainder == half && (static_cast<std::uint64_t>(rounded) & 1)))
                ++rounded;
            result[lane] = detail::clampSignedI64<OutputBits>(rounded);
        }
        return result;
    }
}

} // namespace dsp_lab::runtime

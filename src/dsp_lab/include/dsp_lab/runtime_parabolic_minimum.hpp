// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__)
#error parabolic_minimum_requires_no_fast_math_or_finite_only
#endif

namespace dsp_lab::runtime::experimental {

enum class ParabolicMinimumStatus {
    refined,
    rawInvalidCenter,
    rawInvalidNeighbors,
    rawInvalidBounds,
    rawUnsupportedCurvature,
    rawNonfiniteArithmetic,
    rawNegativeValue,
    rawSubnormalInput,
    rawUnsupportedMagnitude
};

struct ParabolicMinimumResult {
    double value = 0.;
    double offset = 0.;
    ParabolicMinimumStatus status = ParabolicMinimumStatus::rawInvalidCenter;
    bool usable = false;
    bool refined() const noexcept { return status == ParabolicMinimumStatus::refined; }
};

namespace parabolic_minimum_detail {
// Same representation-classification pattern as the existing shared bounded
// arithmetic/cache helpers. Classify BEFORE arithmetic: FTZ/DAZ comparisons
// can otherwise treat a negative subnormal or reversed tiny bounds as zero.
static_assert(CHAR_BIT == 8 && sizeof(double) == sizeof(std::uint64_t) &&
    std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::radix == 2 &&
    std::numeric_limits<double>::digits == 53 && std::numeric_limits<double>::min_exponent == -1021 &&
    std::numeric_limits<double>::max_exponent == 1024,
    "Parabolic minimum requires IEEE754 binary64 double");
inline std::uint64_t bits(double x) noexcept {
    std::uint64_t result; std::memcpy(&result, &x, sizeof(result));
    // Break float-origin propagation without changing any value or FP mode.
    // Otherwise inline classification can become assumed-IEEE FP comparisons
    // that cease to classify object representations under caller FTZ/DAZ.
#if (defined(__GNUC__) || defined(__clang__)) && (defined(__aarch64__) || defined(__arm__) || defined(__x86_64__) || defined(__i386__))
    __asm__ __volatile__("" : "+r"(result));
    return result;
#else
    volatile std::uint64_t observed = result;
    return observed;
#endif
}
constexpr std::uint64_t Sign = UINT64_C(0x8000000000000000);
constexpr std::uint64_t Magnitude = UINT64_C(0x7fffffffffffffff);
constexpr std::uint64_t Exponent = UINT64_C(0x7ff0000000000000);
inline bool finite(std::uint64_t x) noexcept { return (x & Exponent) != Exponent; }
inline bool negativeNonzero(std::uint64_t x) noexcept { return (x & Sign) && (x & Magnitude); }
inline bool subnormal(std::uint64_t x) noexcept { return (x & Magnitude) && !(x & Exponent); }
inline std::uint64_t ordered(std::uint64_t x) noexcept {
    if (!(x & Magnitude)) return Sign; // Both signed zeros compare equal.
    return x & Sign ? ~x : x | Sign;
}
}

// Fit the unique quadratic through values at coordinates -1,0,+1, then
// evaluate its minimum over the explicit [minimumOffset,maximumOffset] subset
// of [-.5,.5]. The ordinate domain is finite and nonnegative; these values are
// scores, not confidence/probability estimates. No curve/search policy exists.
//
// On every refusal return the ORIGINAL center and offset0. A finite nonnegative
// center remains usable as a raw fallback; an invalid center is unusable. The
// fallback offset is NOT a qualified minimum and may lie outside forced bounds.
// Full polynomial evaluation is necessary after offset clipping. Nonzero
// subnormal inputs/bounds conservatively use raw center under EVERY FP mode.
// Scores above DBL_MAX/4 also use raw center before arithmetic; this guards
// curvature overflow even when directed rounding would saturate it to finite.
// Negative fit values are refused, never clamped optimistically to0.
//
// Stateless/noexcept, no allocation, I/O or floating-point control changes.
// Arithmetic follows the caller's contraction/rounding policy; exception flags
// can change from ordinary arithmetic. Fast/finite-only math is unsupported.
inline ParabolicMinimumResult refineParabolicMinimum3Point(
        double left, double center, double right,
        double minimumOffset, double maximumOffset) noexcept {
    ParabolicMinimumResult result;
    result.value = center;
    using namespace parabolic_minimum_detail;
    const auto a = bits(left), b = bits(center), c = bits(right);
    const auto low = bits(minimumOffset), high = bits(maximumOffset);
    if (!finite(b) || negativeNonzero(b)) return result;
    result.usable = true;
    if (!finite(a) || !finite(c) || negativeNonzero(a) || negativeNonzero(c)) {
        result.status = ParabolicMinimumStatus::rawInvalidNeighbors;
        return result;
    }
    if (!finite(low) || !finite(high) || (low & Magnitude) > UINT64_C(0x3fe0000000000000) ||
            (high & Magnitude) > UINT64_C(0x3fe0000000000000) || ordered(low) > ordered(high)) {
        result.status = ParabolicMinimumStatus::rawInvalidBounds;
        return result;
    }
    if (subnormal(a) || subnormal(b) || subnormal(c) || subnormal(low) || subnormal(high)) {
        result.status = ParabolicMinimumStatus::rawSubnormalInput;
        return result;
    }
    constexpr auto MaximumFitMagnitude = UINT64_C(0x7fcfffffffffffff); // DBL_MAX/4, inclusive.
    if ((a & Magnitude) > MaximumFitMagnitude || (b & Magnitude) > MaximumFitMagnitude ||
            (c & Magnitude) > MaximumFitMagnitude) {
        result.status = ParabolicMinimumStatus::rawUnsupportedMagnitude;
        return result;
    }
    const double curvature = left - 2. * center + right;
    const auto curvatureBits = bits(curvature);
    if (!finite(curvatureBits)) {
        result.status = ParabolicMinimumStatus::rawNonfiniteArithmetic;
        return result;
    }
    if (negativeNonzero(curvatureBits) || !(curvatureBits & Magnitude)) {
        result.status = ParabolicMinimumStatus::rawUnsupportedCurvature;
        return result;
    }
    const double freeOffset = .5 * (left - right) / curvature;
    if (!finite(bits(freeOffset))) {
        result.status = ParabolicMinimumStatus::rawNonfiniteArithmetic;
        return result;
    }
    const double offset = std::clamp(freeOffset, minimumOffset, maximumOffset);
    const double linear = .5 * (right - left) * offset;
    const double quadratic = .5 * curvature * offset * offset;
    const double value = center + linear + quadratic;
    const auto valueBits = bits(value);
    if (!finite(valueBits)) {
        result.status = ParabolicMinimumStatus::rawNonfiniteArithmetic;
        return result;
    }
    // A negative computed zero can be an underflowed negative fit under FTZ.
    // Refuse its sign as well; an observed signed-zero CENTER remains allowed.
    if (valueBits & Sign) {
        result.status = ParabolicMinimumStatus::rawNegativeValue;
        return result;
    }
    result.value = value;
    result.offset = offset;
    result.status = ParabolicMinimumStatus::refined;
    return result;
}

} // namespace dsp_lab::runtime::experimental

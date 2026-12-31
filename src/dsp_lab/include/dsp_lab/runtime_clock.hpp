// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <limits>
#include <numeric>

namespace dsp_lab::runtime {

struct FrameLocation {
    std::int64_t frame = 0;
    double fraction = 0.;
};

// Absolute integer-rate coordinates. The caller owns the frame counter, offset,
// event ordering, interpolation, buffering and any sample-rate conversion.
// No accumulated clock, allocation, locks, I/O, exceptions or added latency.
class IntegerRateFrameMapper {
public:
    // Zero rates invalidate the mapper, including a previously valid mapping.
    // Every positive uint32_t rate, including UINT32_MAX, is supported.
    bool configure(std::uint32_t sourceRate, std::uint32_t targetRate) noexcept {
        sourceRate_ = sourceRate;
        targetRate_ = targetRate;
        if (sourceRate == 0 || targetRate == 0) {
            numerator_ = denominator_ = 0;
            maxWhole_ = 0;
            return false;
        }
        const auto divisor = std::gcd(sourceRate, targetRate);
        numerator_ = targetRate / divisor;
        denominator_ = sourceRate / divisor;
        maxWhole_ = std::numeric_limits<std::uint64_t>::max() / numerator_;
        return true;
    }

    bool valid() const noexcept { return denominator_ != 0; }
    std::uint32_t sourceRate() const noexcept { return sourceRate_; }
    std::uint32_t targetRate() const noexcept { return targetRate_; }

    // Exact ceil(sourceFrame * targetRate / sourceRate), in target frames.
    // False for an invalid mapper or a result above UINT64_MAX. On failure the
    // caller's result is unchanged, including when the last +1 would overflow.
    bool ceil(std::uint64_t sourceFrame, std::uint64_t& result) const noexcept {
        std::uint64_t whole = 0;
        std::uint32_t remainder = 0;
        if (!divide(sourceFrame, whole, remainder)) return false;
        if (remainder != 0) {
            if (whole == std::numeric_limits<std::uint64_t>::max()) return false;
            ++whole;
        }
        result = whole;
        return true;
    }

    // Locate (sourceFrame - sourceFrameOffset) * targetRate / sourceRate.
    // Both arguments are nonnegative SOURCE-frame counts. Subtraction occurs
    // by unsigned magnitude, so preroll is valid even at full uint64_t bounds.
    // Success returns the exact mathematical floor in INT64_MIN..INT64_MAX
    // and double(remainder)/double(reduced source rate) in [0,1). The fraction
    // is separately rounded, never derived by subtracting large floats.
    // False for invalid rates or an out-of-range floor; result is unchanged.
    bool locate(std::uint64_t sourceFrame, std::uint64_t sourceFrameOffset,
                FrameLocation& result) const noexcept {
        const bool negative = sourceFrame < sourceFrameOffset;
        const auto distance = negative ? sourceFrameOffset - sourceFrame
                                       : sourceFrame - sourceFrameOffset;
        std::uint64_t whole = 0;
        std::uint32_t remainder = 0;
        if (!divide(distance, whole, remainder)) return false;
        constexpr auto positiveMax = std::uint64_t(std::numeric_limits<std::int64_t>::max());
        FrameLocation next;
        if (!negative) {
            if (whole > positiveMax) return false;
            next.frame = static_cast<std::int64_t>(whole);
        } else {
            constexpr auto negativeMax = positiveMax + std::uint64_t{1};
            if (whole > negativeMax || (whole == negativeMax && remainder != 0)) return false;
            if (remainder != 0) {
                ++whole;
                remainder = denominator_ - remainder;
            }
            next.frame = whole == negativeMax ? std::numeric_limits<std::int64_t>::min()
                                             : -static_cast<std::int64_t>(whole);
        }
        next.fraction = double(remainder) / double(denominator_);
        result = next;
        return true;
    }

private:
    // Decompose before multiplication. The small product is at most
    // (UINT32_MAX-1)*UINT32_MAX and therefore fits uint64_t without a wide
    // integer extension, long double or floating-point ceiling/floor.
    bool divide(std::uint64_t frame, std::uint64_t& whole,
                std::uint32_t& remainder) const noexcept {
        if (!valid()) return false;
        const auto quotient = frame / denominator_;
        if (quotient > maxWhole_) return false;
        const auto smallProduct = (frame % denominator_) * std::uint64_t(numerator_);
        const auto largeProduct = quotient * numerator_;
        const auto smallQuotient = smallProduct / denominator_;
        if (smallQuotient > std::numeric_limits<std::uint64_t>::max() - largeProduct) return false;
        whole = largeProduct + smallQuotient;
        remainder = static_cast<std::uint32_t>(smallProduct % denominator_);
        return true;
    }

    std::uint32_t sourceRate_ = 0, targetRate_ = 0;
    std::uint32_t numerator_ = 0, denominator_ = 0;
    std::uint64_t maxWhole_ = 0;
};

} // namespace dsp_lab::runtime

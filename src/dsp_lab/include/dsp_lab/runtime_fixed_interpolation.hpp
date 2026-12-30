#pragma once
#include <cstdint>

namespace dsp_lab::runtime {
// Signed24 endpoint interpolation with signed Q23 fraction. Preconditions:
// -8388608 <= first,second,fractionQ23 <= 8388607. The return is an exact
// unrounded accumulator with 24 fractional bits. The fraction may be negative
// (extrapolation); no transfer, saturation, address lookup or state is implied.
// Maximum absolute result <2^49, so all operations fit signed64.
inline constexpr std::int64_t interpolateSigned24Accumulator(
    std::int32_t first,std::int32_t second,std::int32_t fractionQ23) noexcept {
    return std::int64_t(first)*16777216+
        2*std::int64_t(fractionQ23)*(std::int64_t(second)-first);
}
} // namespace dsp_lab::runtime

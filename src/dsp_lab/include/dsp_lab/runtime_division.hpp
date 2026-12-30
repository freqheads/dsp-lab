// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>

namespace dsp_lab::runtime {
// Raw 56-bit non-restoring fractional division state. No implicit sign
// extension, normalization, final remainder correction or quotient extraction.
struct NonRestoringDivision56State {
    std::uint64_t accumulator = 0;
    bool carry = false;
    bool overflow = false;
    bool stickyOverflow = false;
};

// Advance 0..56 digit steps with a signed24 divisor. Invalid operands return
// nullopt; the supplied state is a value and remains unchanged. Zero divisors
// and out-of-range mathematical quotients retain the bit-vector recurrence.
inline std::optional<NonRestoringDivision56State> nonRestoringDivide56x24(
        NonRestoringDivision56State state, std::int32_t divisor,
        unsigned steps = 1) noexcept {
    constexpr std::uint64_t mask = (std::uint64_t{1} << 56) - 1;
    if (state.accumulator > mask || divisor < -8388608 ||
        divisor > 8388607 || steps > 56) return std::nullopt;
    // Unsigned conversion and shifting define modular arithmetic even for
    // negative divisors; no signed shift or overflow is involved.
    const auto correction = std::uint64_t(std::int64_t(divisor)) << 24;
    for (unsigned i = 0; i < steps; ++i) {
        const bool oldSign = (state.accumulator >> 55) != 0;
        const auto shifted = ((state.accumulator << 1) | unsigned(state.carry)) & mask;
        state.overflow = ((shifted >> 55) != 0) != oldSign;
        state.stickyOverflow = state.stickyOverflow || state.overflow;
        state.accumulator = (oldSign != (divisor < 0)
            ? shifted + correction : shifted - correction) & mask;
        state.carry = (state.accumulator >> 55) == 0;
    }
    return state;
}
} // namespace dsp_lab::runtime

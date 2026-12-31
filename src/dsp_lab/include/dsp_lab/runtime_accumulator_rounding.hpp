// SPDX-License-Identifier: MIT
#pragma once
#include "runtime_accumulator_flags.hpp"

namespace dsp_lab::runtime {

// Round raw unsigned56 accumulator bits in the caller's actual full24 SR.
// S0/S1 select discarded low bits: 00=24, 01=25, 10=23. RM=0 uses nearest,
// ties-even; RM=1 uses nearest, ties toward positive infinity. The quantized
// result retains raw56 width, including wrap, rather than narrowing/clamping.
// C/S/L and unrelated SR bits remain; V clears and N/Z/E/U classify the result.
// Unsupported SA/DM/SM modes, reserved S0/S1=11, or wider fields return nullopt.
// No inferred SR, allocation, shared state, mutation or signal latency.
inline std::optional<Dsp56300Accumulator56> roundDsp56300Accumulator56(
    Dsp56300Accumulator56 input) noexcept {
    if (!detail::validAccumulator56(input)) return std::nullopt;
    const unsigned discarded = (input.status & 0x800u) ? 23u
        : (input.status & 0x400u) ? 25u : 24u;
    const auto half = std::uint64_t{1} << (discarded - 1u);
    const auto lower = (half << 1u) - 1u;
    // The largest possible biased raw input is below 2^57, so this unsigned
    // addition cannot overflow its uint64 storage at either raw56 boundary.
    auto rounded = input.accumulator + half;
    if (!(input.status & 0x200000u) && !(rounded & lower))
        rounded &= ~(half << 1u);
    rounded &= ~lower & detail::accumulator56Mask;
    return testDsp56300Accumulator56({rounded, input.status});
}

} // namespace dsp_lab::runtime

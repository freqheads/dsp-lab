// SPDX-License-Identifier: MIT
#pragma once
#include "runtime_accumulator_flags.hpp"

namespace dsp_lab::runtime {
// Pure ALU AND of an unsigned24 source with accumulator bits47..24.
// The extension/fraction words remain unchanged. Only N/Z/V change: N tests
// bit47, Z tests bits47..24 alone, and V clears. In particular, this is not
// full56 classification. Parallel/bus transfers and their sticky-S effects
// are separate caller-owned operations, not part of this ALU result.
inline std::optional<Dsp56300Accumulator56> andDsp56300Accumulator56(
    Dsp56300Accumulator56 actual, std::uint32_t source24) noexcept {
    if (!detail::validAccumulator56(actual) || source24 > 0xffffffu)
        return std::nullopt;
    const auto middle = (actual.accumulator >> 24) & source24;
    return Dsp56300Accumulator56{
        (actual.accumulator & 0xff000000ffffffULL) | (middle << 24),
        (actual.status & ~0x0eu) | (middle & 0x800000u ? 8u : 0u) |
            (middle == 0 ? 4u : 0u)};
}

// One-bit logical shifts of bits47..24 only. C receives the discarded middle
// word bit, N/Z describe the new middle word, and V clears. No arithmetic
// sign extension, saturation, count decoding or parallel transfer is implied.
inline std::optional<Dsp56300Accumulator56> logicalShiftLeftOneDsp56300Accumulator24(
    Dsp56300Accumulator56 actual) noexcept {
    if (!detail::validAccumulator56(actual)) return std::nullopt;
    const auto before = (actual.accumulator >> 24) & 0xffffffu;
    const auto middle = (before << 1) & 0xffffffu;
    return Dsp56300Accumulator56{
        (actual.accumulator & 0xff000000ffffffULL) | (middle << 24),
        (actual.status & ~0x0fu) | (before & 0x800000u ? 1u : 0u) |
            (middle & 0x800000u ? 8u : 0u) | (middle == 0 ? 4u : 0u)};
}

inline std::optional<Dsp56300Accumulator56> logicalShiftRightOneDsp56300Accumulator24(
    Dsp56300Accumulator56 actual) noexcept {
    if (!detail::validAccumulator56(actual)) return std::nullopt;
    const auto before = (actual.accumulator >> 24) & 0xffffffu;
    const auto middle = before >> 1;
    return Dsp56300Accumulator56{
        (actual.accumulator & 0xff000000ffffffULL) | (middle << 24),
        (actual.status & ~0x0fu) | (before & 1u ? 1u : 0u) |
            (middle & 0x800000u ? 8u : 0u) | (middle == 0 ? 4u : 0u)};
}
// Rotate bits47..24 left through actual incoming C. C receives old bit47;
// N/Z describe the new middle word and V clears. Extension/fraction and
// S/L/E/U/remaining full-status bits are preserved. No bus transfer implied.
inline std::optional<Dsp56300Accumulator56> rotateLeftOneDsp56300Accumulator24(
    Dsp56300Accumulator56 actual) noexcept {
    if (!detail::validAccumulator56(actual)) return std::nullopt;
    const auto before = (actual.accumulator >> 24) & 0xffffffu;
    const auto middle = ((before << 1) | (actual.status & 1u)) & 0xffffffu;
    return Dsp56300Accumulator56{
        (actual.accumulator & 0xff000000ffffffULL) | (middle << 24),
        (actual.status & ~0x0fu) | (before & 0x800000u ? 1u : 0u) |
            (middle & 0x800000u ? 8u : 0u) | (middle == 0 ? 4u : 0u)};
}
// Invert only bits47..24. N/Z classify that word and V clears; C and every
// other full-status bit remain unchanged. This is not raw56 complement.
inline std::optional<Dsp56300Accumulator56> notDsp56300Accumulator24(
    Dsp56300Accumulator56 actual) noexcept {
    if (!detail::validAccumulator56(actual)) return std::nullopt;
    const auto middle = ((actual.accumulator >> 24) & 0xffffffu) ^ 0xffffffu;
    return Dsp56300Accumulator56{
        (actual.accumulator & 0xff000000ffffffULL) | (middle << 24),
        (actual.status & ~0x0eu) | (middle & 0x800000u ? 8u : 0u) |
            (middle == 0 ? 4u : 0u)};
}

}

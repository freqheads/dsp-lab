// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>

namespace dsp_lab::runtime {
// Raw accumulator bits and actual status word at a declared arithmetic boundary.
// No implicit reset/status inference or instruction/event execution is provided.
struct Dsp56300Accumulator56 {
    std::uint64_t accumulator;
    std::uint32_t status;
};
// Pure classification requires the actual scaling mode, independently of all
// unrelated status bits. It does not manufacture a complete incoming/outgoing SR.
enum class Dsp56300Scaling { none, down, up };
struct Dsp56300AccumulatorClassification56 {
    bool negative, zero, unnormalized, extension;
};
// Individual growth terms only. This is not a sticky-S result and does not
// select which accumulator(s) participate in an authored bus transfer.
struct Dsp56300TransferGrowth56 {
    bool aGrowth, bGrowth;
};
// Only conditions produced by the shift itself; no complete SR is inferred.
struct Dsp56300ShiftConditions56 {
    std::uint64_t accumulator;
    bool negative, overflow;
};
namespace detail {
inline constexpr std::uint64_t accumulator56Mask = 0xffffffffffffffULL;
inline constexpr std::uint64_t accumulator56Sign = 0x80000000000000ULL;
inline bool validAccumulator56(Dsp56300Accumulator56 value) noexcept {
    return value.accumulator <= accumulator56Mask && value.status <= 0xffffffu &&
        !(value.status & 0x124000u) && (value.status & 0xc00u) != 0xc00u;
}
inline std::int64_t signedAccumulator56(std::uint64_t value) noexcept {
    return value & accumulator56Sign
        ? -1 - std::int64_t(accumulator56Mask ^ value) : std::int64_t(value);
}
inline std::uint32_t classifyAccumulator56(std::uint32_t status, std::uint64_t bits) noexcept {
    const int offset = int((status >> 10) & 1u) - int((status >> 11) & 1u);
    const unsigned integerLow = unsigned(47 + offset);
    const auto integerMask = accumulator56Mask & ~((std::uint64_t{1} << integerLow) - 1);
    const auto integer = bits & integerMask;
    const bool extension = integer != 0 && integer != integerMask;
    const bool unnormalized = ((bits >> unsigned(47 + offset)) & 1u) ==
                              ((bits >> unsigned(46 + offset)) & 1u);
    return (status & ~0x3cu) | (bits == 0 ? 4u : 0u) |
        (bits & accumulator56Sign ? 8u : 0u) | (unnormalized ? 16u : 0u) |
        (extension ? 32u : 0u);
}
inline Dsp56300Accumulator56 accumulator56Flags(std::uint32_t status, std::uint64_t bits,
    bool carry, bool overflow, bool writeCarry) noexcept {
    const auto classified = classifyAccumulator56(status, bits);
    return {bits, (classified & ~(writeCarry ? 3u : 2u)) |
        (writeCarry && carry ? 1u : 0u) | (overflow ? 0x42u : 0u)};
}
}

inline std::optional<Dsp56300AccumulatorClassification56> classifyDsp56300Accumulator56(
    std::uint64_t accumulator, Dsp56300Scaling scaling) noexcept {
    if (accumulator > detail::accumulator56Mask) return {};
    std::uint32_t mode;
    switch (scaling) {
        case Dsp56300Scaling::none: mode = 0; break;
        case Dsp56300Scaling::down: mode = 0x400; break;
        case Dsp56300Scaling::up: mode = 0x800; break;
        default: return {};
    }
    const auto classified = detail::classifyAccumulator56(mode, accumulator);
    return Dsp56300AccumulatorClassification56{
        (classified & 8u) != 0, (classified & 4u) != 0,
        (classified & 16u) != 0, (classified & 32u) != 0};
}

// Actual full-SR snapshots of BOTH accumulators at the same pre-transfer
// boundary are required. Unknown peers are nullopt, never an inferred zero.
// The complete SR words must agree. Source values/status are never rewritten.
// Vendor-qualified transfer-growth positions: none=46/45, down=47/46, up=45/44.
// The manual scaling table agrees; its separate S-bit table contradicts it.
// The caller owns the genuine read participants, phase and sticky-S policy.
inline std::optional<Dsp56300TransferGrowth56> classifyDsp56300TransferGrowth56(
    std::optional<Dsp56300Accumulator56> actualA,
    std::optional<Dsp56300Accumulator56> actualB) noexcept {
    if (!actualA || !actualB || actualA->status != actualB->status ||
        !detail::validAccumulator56(*actualA) || !detail::validAccumulator56(*actualB))
        return std::nullopt;
    const unsigned high = (actualA->status & 0x400u) ? 47u
        : (actualA->status & 0x800u) ? 45u : 46u;
    const auto growth = [high](std::uint64_t bits) noexcept {
        return ((bits >> high) & 1u) != ((bits >> (high - 1u)) & 1u);
    };
    return Dsp56300TransferGrowth56{
        growth(actualA->accumulator), growth(actualB->accumulator)};
}

// Ordinary56 variable ASL: only bits5..0 of the raw unsigned24 control word
// select the left count (0..63). Upper bits do not encode a signed direction.
// N is the result sign; V records any bit55 transition during the whole shift.
// Incoming CCR is neither needed nor returned. Caller owns actual-mode admission.
inline std::optional<Dsp56300ShiftConditions56> shiftLeftDsp56300AccumulatorVariable56(
    std::uint64_t accumulator, std::uint32_t countWord) noexcept {
    if (accumulator > detail::accumulator56Mask || countWord > 0xffffffu) return {};
    const unsigned count = countWord & 63u;
    if (count >= 56) return Dsp56300ShiftConditions56{0, false, accumulator != 0};
    const auto bits = (accumulator << count) & detail::accumulator56Mask;
    const auto topMask = detail::accumulator56Mask & ~((std::uint64_t{1} << (55 - count)) - 1);
    const auto top = accumulator & topMask;
    return Dsp56300ShiftConditions56{
        bits, (bits & detail::accumulator56Sign) != 0, top != 0 && top != topMask};
}

// Ordinary56 variable ASR, accumulator only. The raw unsigned24 control word
// selects a right count through its low6 bits; upper bits never reverse it.
// No incoming/returned CCR is needed. Actual arithmetic admission stays local.
inline std::optional<std::uint64_t> shiftRightDsp56300AccumulatorVariable56(
    std::uint64_t accumulator, std::uint32_t countWord) noexcept {
    if (accumulator > detail::accumulator56Mask || countWord > 0xffffffu) return {};
    const unsigned count = countWord & 63u;
    const bool negative = (accumulator & detail::accumulator56Sign) != 0;
    if (count >= 56) return negative ? detail::accumulator56Mask : std::uint64_t{0};
    const auto fill = negative ? detail::accumulator56Mask ^
        (detail::accumulator56Mask >> count) : std::uint64_t{0};
    return (accumulator >> count) | fill;
}

// Supported arithmetic modes: ordinary56, either documented scaling mode for
// E/U classification, explicit incoming C/V/L/S and remaining status bits.
// Sixteen-bit arithmetic, double multiply, arithmetic saturation and reserved
// scaling mode reject. Invalid inputs return nullopt without mutating anything.
inline std::optional<Dsp56300Accumulator56> addDsp56300Accumulator56(
    Dsp56300Accumulator56 input, std::uint64_t operand) noexcept {
    if (!detail::validAccumulator56(input) || operand > detail::accumulator56Mask) return {};
    const auto bits = (input.accumulator + operand) & detail::accumulator56Mask;
    const bool carry = input.accumulator + operand > detail::accumulator56Mask;
    const bool overflow = ((bits ^ input.accumulator) & (bits ^ operand) & detail::accumulator56Sign) != 0;
    return detail::accumulator56Flags(input.status, bits, carry, overflow, true);
}
inline std::optional<Dsp56300Accumulator56> subtractDsp56300Accumulator56(
    Dsp56300Accumulator56 input, std::uint64_t operand) noexcept {
    if (!detail::validAccumulator56(input) || operand > detail::accumulator56Mask) return {};
    const auto bits = (input.accumulator - operand) & detail::accumulator56Mask;
    const bool borrow = operand > input.accumulator;
    const bool overflow = ((input.accumulator ^ operand) & (input.accumulator ^ bits) & detail::accumulator56Sign) != 0;
    return detail::accumulator56Flags(input.status, bits, borrow, overflow, true);
}
inline std::optional<Dsp56300Accumulator56> testDsp56300Accumulator56(
    Dsp56300Accumulator56 input) noexcept {
    if (!detail::validAccumulator56(input)) return {};
    return detail::accumulator56Flags(input.status, input.accumulator, false, false, false);
}
// Left count is in [0,55]. Every shifted-out sign transition contributes V/L;
// C is the last outgoing bit. Right shifts floor signed56 and clear V.
inline std::optional<Dsp56300Accumulator56> shiftLeftDsp56300Accumulator56(
    Dsp56300Accumulator56 input, unsigned count) noexcept {
    if (!detail::validAccumulator56(input) || count > 55) return {};
    const auto bits = (input.accumulator << count) & detail::accumulator56Mask;
    const bool carry = count && ((input.accumulator >> (56 - count)) & 1u);
    const auto topMask = detail::accumulator56Mask & ~((std::uint64_t{1} << (55 - count)) - 1);
    const auto top = input.accumulator & topMask;
    const bool overflow = top != 0 && top != topMask;
    return detail::accumulator56Flags(input.status, bits, carry, overflow, true);
}
// Variable-count ASL with actual full status. The unsigned24 operand selects
// count through its low6 bits. Wide encodings56..63 produce zero; C retains
// original bit0 from the full56 shift, and nonzero input sets V/sticky L.
// This is separate from the existing bounded-count arithmetic API above.
inline std::optional<Dsp56300Accumulator56> shiftLeftDsp56300AccumulatorVariableWithStatus56(
    Dsp56300Accumulator56 input, std::uint32_t countWord) noexcept {
    if (!detail::validAccumulator56(input) || countWord > 0xffffffu) return {};
    const unsigned count = countWord & 63u;
    if (count < 56) return shiftLeftDsp56300Accumulator56(input, count);
    const auto shifted = shiftLeftDsp56300AccumulatorVariable56(input.accumulator, countWord);
    if (!shifted) return {};
    return detail::accumulator56Flags(input.status, shifted->accumulator,
        (input.accumulator & 1u) != 0, shifted->overflow, true);
}
inline std::optional<Dsp56300Accumulator56> shiftRightDsp56300Accumulator56(
    Dsp56300Accumulator56 input, unsigned count) noexcept {
    if (!detail::validAccumulator56(input) || count > 55) return {};
    const auto signedValue = detail::signedAccumulator56(input.accumulator);
    const auto quotient = signedValue < 0
        ? -1 - std::int64_t((~std::uint64_t(signedValue)) >> count)
        : std::int64_t(std::uint64_t(signedValue) >> count);
    const auto bits = std::uint64_t(quotient) & detail::accumulator56Mask;
    const bool carry = count && ((input.accumulator >> (count - 1)) & 1u);
    return detail::accumulator56Flags(input.status, bits, carry, false, true);
}
// Signed24 fractional product: 2*first*second, optionally negated and/or added
// to the supplied accumulator. C/S/L remain unchanged and V clears. The
// exact full mathematical sum must fit signed56; an overflowing sum rejects.
// This bounded contract does not choose an unqualified wide-MAC V policy.
inline std::optional<Dsp56300Accumulator56> multiplyDsp56300Fractional24(
    Dsp56300Accumulator56 input, std::int32_t first, std::int32_t second,
    bool accumulate, bool negate = false) noexcept {
    if (!detail::validAccumulator56(input) || first < -8388608 || first > 8388607 ||
        second < -8388608 || second > 8388607) return {};
    std::int64_t result = 2 * std::int64_t(first) * second;
    if (negate) result = -result;
    if (accumulate) result += detail::signedAccumulator56(input.accumulator);
    const bool overflow = result < -(std::int64_t{1} << 55) || result >= (std::int64_t{1} << 55);
    if (overflow) return {};
    return detail::accumulator56Flags(input.status,
        std::uint64_t(result) & detail::accumulator56Mask, false, false, false);
}
} // namespace dsp_lab::runtime

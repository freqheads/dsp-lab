// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>

namespace dsp_lab::runtime {

enum class AddressDirection { add, subtract };


namespace detail {
inline std::uint32_t advanceSingleCorrectionAddress24(
    std::uint32_t address, std::int32_t displacement, std::uint32_t mask,
    std::uint32_t upperOffset, std::uint32_t span, AddressDirection direction) noexcept {
    const auto offset = static_cast<std::uint32_t>(displacement);
    const auto region = address & ~mask;
    const auto end = region + upperOffset;
    const auto correction = offset & mask ? span : 0u;
    const auto signedRegister = [](std::uint32_t bits) noexcept -> std::int64_t {
        return bits <= 0x7fffffffu ? std::int64_t(bits)
                                 : std::int64_t(bits) - 0x100000000LL;
    };
    auto next = direction == AddressDirection::add ? address + offset : address - offset;
    if (signedRegister(next) < std::int64_t(region)) next += correction;
    if (signedRegister(next) > std::int64_t(end)) next -= correction;
    return next & 0xffffffu;
}
} // namespace detail

// Explicit normal circular-address policy. This is not a memory allocation,
// a multiple-wrap policy, or an assertion that the result stays in one ring.
struct CircularAddress24 {
    std::uint32_t length = 0;
    std::uint32_t regionMask = 0;
    bool valid() const noexcept {
        return length >= 2 && length <= 0x1000000u && regionMask >= 1 &&
               regionMask <= 0xffffffu && !(regionMask & (regionMask + 1u)) &&
               length <= regionMask + 1u;
    }
};

// Address units are caller-defined words. Add/subtract a signed24 displacement
// using unsigned32 register arithmetic, apply sequential signed32 lower/upper
// corrections, then retain24 address bits. An aligned displacement (N & mask=0)
// disables the corrections. Large offsets can reach neighboring memory: never
// replace that result with mathematical modulo or a clamped ring index.
// Invalid input returns nullopt. No memory access, state, allocation or latency.
inline std::optional<std::uint32_t> advanceCircularAddress24(
    std::uint32_t address, std::int32_t displacement, CircularAddress24 policy,
    AddressDirection direction) noexcept {
    if (!policy.valid() || address > 0xffffffu || displacement < -0x800000 ||
        displacement > 0x7fffff ||
        (direction != AddressDirection::add && direction != AddressDirection::subtract))
        return std::nullopt;
    return detail::advanceSingleCorrectionAddress24(address, displacement,
        policy.regionMask, policy.length - 1u, policy.length, direction);
}

// Reverse-carry addition/subtraction in a 24-bit address register. Carry or
// borrow propagates from bit23 toward bit0. The signed24 displacement is used
// as its stored24 bit pattern; there is no ring length, alignment or clamp.
// Invalid input returns nullopt; the operation is stateless and allocation-free.
inline std::optional<std::uint32_t> advanceBitReversedAddress24(
    std::uint32_t address, std::int32_t displacement,
    AddressDirection direction) noexcept {
    if (address > 0xffffffu || displacement < -0x800000 || displacement > 0x7fffff ||
        (direction != AddressDirection::add && direction != AddressDirection::subtract))
        return std::nullopt;
    const auto reverse = [](std::uint32_t value) noexcept {
        std::uint32_t result = 0;
        for (unsigned bit = 0; bit < 24; ++bit) {
            result = (result << 1) | (value & 1u);
            value >>= 1;
        }
        return result;
    };
    const auto a = reverse(address);
    const auto n = reverse(static_cast<std::uint32_t>(displacement) & 0xffffffu);
    return reverse(direction == AddressDirection::add ? a + n : a - n);
}


// Processor-compatible register decoding is separate from the explicit generic
// circular policy above. Mode selection uses the low16 modifier bits while
// normal single-correction arithmetic retains the complete24-bit modifier.
enum class Dsp56300AddressMode { linear, bitReversed, singleCorrection, multipleMask };
struct Dsp56300AddressModifier24 {
    Dsp56300AddressMode mode = Dsp56300AddressMode::linear;
    std::uint32_t regionMask = 0xffffffu;
    std::uint32_t correction = 0;
};
inline std::optional<Dsp56300AddressModifier24> decodeDsp56300Modulo24(
    std::uint32_t modifier) noexcept {
    if (modifier > 0xffffffu) return std::nullopt;
    const auto low = modifier & 0xffffu;
    if (low == 0xffffu) return Dsp56300AddressModifier24{};
    if (!low) return Dsp56300AddressModifier24{Dsp56300AddressMode::bitReversed, 0, 0};
    if (low > 0x7fffu) {
        const auto mask = low & 0x3fffu;
        // A zero decoded mask takes the reverse-carry execution path.
        return Dsp56300AddressModifier24{mask ? Dsp56300AddressMode::multipleMask :
            Dsp56300AddressMode::bitReversed, mask, 0};
    }
    // Finite16-position propagation is intentional, including upper-byte M
    // patterns. Do not replace it with next-power-of-two allocation arithmetic.
    std::uint32_t mask = 0;
    for (unsigned shift = 0; shift < 16; ++shift) mask |= modifier >> shift;
    return Dsp56300AddressModifier24{Dsp56300AddressMode::singleCorrection,
                                    mask, modifier + 1u};
}
// Full stored R/N/M register composition. N is supplied as signed24, R/M as
// unsigned24. This describes emulator-compatible arithmetic even for reserved
// or noncontiguous masks; it does not validate a chip-supported buffer setup.
// Invalid widths/direction return nullopt. No memory, flags, allocation or I/O.
inline std::optional<std::uint32_t> advanceDsp56300Address24(
    std::uint32_t address, std::int32_t displacement, std::uint32_t modifier,
    AddressDirection direction) noexcept {
    const auto decoded = decodeDsp56300Modulo24(modifier);
    if (!decoded || address > 0xffffffu || displacement < -0x800000 ||
        displacement > 0x7fffff ||
        (direction != AddressDirection::add && direction != AddressDirection::subtract))
        return std::nullopt;
    if (decoded->mode == Dsp56300AddressMode::bitReversed)
        return advanceBitReversedAddress24(address, displacement, direction);
    const auto offset = static_cast<std::uint32_t>(displacement);
    const auto add = direction == AddressDirection::add;
    if (decoded->mode == Dsp56300AddressMode::linear)
        return (add ? address + offset : address - offset) & 0xffffffu;
    const auto mask = decoded->regionMask;
    if (decoded->mode == Dsp56300AddressMode::multipleMask) {
        const auto field = address & mask;
        const auto advanced = add ? field + offset : field - offset;
        return (address & ~mask) | (advanced & mask);
    }
    return detail::advanceSingleCorrectionAddress24(address, displacement,
        mask, modifier, decoded->correction, direction);
}

} // namespace dsp_lab::runtime

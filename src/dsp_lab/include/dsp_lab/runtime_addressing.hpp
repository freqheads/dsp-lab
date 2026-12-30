// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>

namespace dsp_lab::runtime {

enum class AddressDirection { add, subtract };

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
    const auto offset = static_cast<std::uint32_t>(displacement);
    const auto region = address & ~policy.regionMask;
    const auto end = region + policy.length - 1u;
    const auto correction = offset & policy.regionMask ? policy.length : 0u;
    const auto signedRegister = [](std::uint32_t bits) noexcept -> std::int64_t {
        return bits <= 0x7fffffffu ? std::int64_t(bits)
                                 : std::int64_t(bits) - 0x100000000LL;
    };
    auto next = direction == AddressDirection::add ? address + offset : address - offset;
    if (signedRegister(next) < std::int64_t(region)) next += correction;
    if (signedRegister(next) > std::int64_t(end)) next -= correction;
    return next & 0xffffffu;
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

} // namespace dsp_lab::runtime

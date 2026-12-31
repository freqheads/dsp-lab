// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace dsp_lab::runtime {

// Complete, caller-supplied architectural state. A zero-initialized aggregate
// does not establish an actual processor snapshot. Each slot is raw unsigned48
// with SSH in bits47..24 and SSL in bits23..0; status is actual current SR.
struct Dsp56300Stack16 {
    std::array<std::uint64_t, 16> slots;
    std::uint32_t pointer;
    std::uint32_t count;
    std::uint32_t status;
};

struct Dsp56300StackRead24 {
    Dsp56300Stack16 state;
    std::uint32_t value;
};

inline bool validDsp56300Stack16(const Dsp56300Stack16& input) noexcept {
    if (input.pointer > 31u || input.count > 31u || input.status > 0xffffffu) return false;
    for (const auto slot : input.slots) if (slot > 0xffffffffffffULL) return false;
    return true;
}

inline std::optional<std::uint32_t> peekDsp56300Ssh24(const Dsp56300Stack16& input) noexcept {
    if (!validDsp56300Stack16(input)) return std::nullopt;
    return static_cast<std::uint32_t>(input.slots[input.pointer & 15u] >> 24u);
}

inline std::optional<std::uint32_t> peekDsp56300Ssl24(const Dsp56300Stack16& input) noexcept {
    if (!validDsp56300Stack16(input)) return std::nullopt;
    return static_cast<std::uint32_t>(input.slots[input.pointer & 15u] & 0xffffffu);
}

// Architectural SSH read/pop. The admitted domain excludes slot-index wrap and
// count underflow; neither fault policy nor overflow behavior is invented here.
inline std::optional<Dsp56300StackRead24> popDsp56300Ssh24(const Dsp56300Stack16& input) noexcept {
    if (!validDsp56300Stack16(input) || !(input.pointer & 15u) || !input.count) return std::nullopt;
    auto next = input;
    --next.pointer;
    --next.count;
    return Dsp56300StackRead24{next, static_cast<std::uint32_t>(input.slots[input.pointer & 15u] >> 24u)};
}

// Architectural MOVEC-to-SSH push. Its target slot's existing SSL is preserved.
inline std::optional<Dsp56300Stack16> pushDsp56300Ssh24(const Dsp56300Stack16& input,
                                                       std::uint32_t value) noexcept {
    if (!validDsp56300Stack16(input) || value > 0xffffffu || (input.pointer & 15u) == 15u || input.count == 31u)
        return std::nullopt;
    auto next = input;
    ++next.pointer;
    ++next.count;
    auto& slot = next.slots[next.pointer & 15u];
    slot = (std::uint64_t(value) << 24u) | (slot & 0xffffffu);
    return next;
}

// SSL write is in place, without a stack movement or current-SR change.
inline std::optional<Dsp56300Stack16> writeDsp56300Ssl24(const Dsp56300Stack16& input,
                                                        std::uint32_t value) noexcept {
    if (!validDsp56300Stack16(input) || value > 0xffffffu) return std::nullopt;
    auto next = input;
    auto& slot = next.slots[next.pointer & 15u];
    slot = (slot & 0xffffff000000ULL) | value;
    return next;
}

// Call/interrupt-style pair push, with an explicit return PC and actual current
// SR. This differs from a raw SSH write, which preserves the old target SSL.
inline std::optional<Dsp56300Stack16> pushDsp56300PcSr24(const Dsp56300Stack16& input,
                                                        std::uint32_t returnAddress) noexcept {
    auto next = pushDsp56300Ssh24(input, returnAddress);
    if (!next) return std::nullopt;
    next->slots[next->pointer & 15u] = (std::uint64_t(returnAddress) << 24u) | input.status;
    return next;
}

inline std::optional<Dsp56300StackRead24> popDsp56300Pc24(const Dsp56300Stack16& input) noexcept {
    return popDsp56300Ssh24(input);
}

// RTI-style pair pop: return the PC and restore current SR from the actual SSL.
inline std::optional<Dsp56300StackRead24> popDsp56300PcSr24(const Dsp56300Stack16& input) noexcept {
    auto result = popDsp56300Ssh24(input);
    if (!result) return std::nullopt;
    result->state.status = static_cast<std::uint32_t>(input.slots[input.pointer & 15u] & 0xffffffu);
    return result;
}

} // namespace dsp_lab::runtime

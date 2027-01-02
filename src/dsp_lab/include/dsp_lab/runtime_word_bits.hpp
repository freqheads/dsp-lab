// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>

namespace dsp_lab::runtime {
// An ordinary raw24 data operand and its actual full24 status snapshot.
// This is not an SR-register destination, accumulator or memory transaction.
struct Dsp56300Word24 {
    std::uint32_t word;
    std::uint32_t status;
};
// Data-register BSET: C receives the previous selected bit; every other SR bit
// stays unchanged. Only that word bit is set. No ALU/bus classification,
// instruction execution, mode inference, allocation or hidden state is added.
inline std::optional<Dsp56300Word24> setDsp56300Word24Bit(
    Dsp56300Word24 actual, unsigned bit) noexcept {
    if (actual.word > 0xffffffu || actual.status > 0xffffffu || bit >= 24)
        return std::nullopt;
    const auto mask = std::uint32_t{1} << bit;
    return Dsp56300Word24{actual.word | mask,
        (actual.status & ~1u) | ((actual.word & mask) ? 1u : 0u)};
}
// Data-register BCHG: toggle exactly the selected raw24 bit. C receives its
// previous value; all remaining full-status bits stay unchanged. The caller
// owns actual register-field extraction/publication and instruction timing.
inline std::optional<Dsp56300Word24> changeDsp56300Word24Bit(
    Dsp56300Word24 actual, unsigned bit) noexcept {
    if (actual.word > 0xffffffu || actual.status > 0xffffffu || bit >= 24)
        return std::nullopt;
    const auto mask = std::uint32_t{1} << bit;
    return Dsp56300Word24{actual.word ^ mask,
        (actual.status & ~1u) | ((actual.word & mask) ? 1u : 0u)};
}

}

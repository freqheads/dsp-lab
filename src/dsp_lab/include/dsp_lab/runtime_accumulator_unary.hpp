// SPDX-License-Identifier: MIT
#pragma once
#include "runtime_accumulator_flags.hpp"

namespace dsp_lab::runtime {
// Existing ordinary arithmetic admission plus explicit scaling-none only.
// Every unrelated full-SR field, including LF, is opaque and preserved; no
// execution, caller DO/stack state or parallel bus participation is inferred.
inline std::optional<Dsp56300Accumulator56> negateDsp56300Accumulator56(
    Dsp56300Accumulator56 input) noexcept {
    if (!detail::validAccumulator56(input) || (input.status & 0xc00u)) return {};
    auto result = subtractDsp56300Accumulator56({0, input.status}, input.accumulator);
    if (result) result->status = (result->status & ~1u) | (input.status & 1u);
    return result;
}
inline std::optional<Dsp56300Accumulator56> absoluteDsp56300Accumulator56(
    Dsp56300Accumulator56 input) noexcept {
    if (!detail::validAccumulator56(input) || (input.status & 0xc00u)) return {};
    return (input.accumulator & detail::accumulator56Sign)
        ? negateDsp56300Accumulator56(input) : testDsp56300Accumulator56(input);
}
}

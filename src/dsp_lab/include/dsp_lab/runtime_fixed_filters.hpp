// SPDX-License-Identifier: MIT
#pragma once
#include "runtime_integer.hpp"
#include <cstdint>

namespace dsp_lab::runtime {

// Signed24 integer coefficients interpreted with 22 fractional bits. Feedback
// is ADDED; callers converting a denominator coefficient own its sign change.
struct FixedFirstOrder24Q22Coefficients {
    std::int32_t b0 = 0, b1 = 0, feedback = 0;
};

// One independent channel's history, in signed24 integer sample words.
// Value initialization and reset both represent a zero input/output history.
struct FixedFirstOrder24Q22State {
    std::int32_t previousInput = 0, previousOutput = 0;
    void reset() noexcept { previousInput = previousOutput = 0; }
};

// PRECONDITION: input, every coefficient and both incoming history words are
// in [-8388608, 8388607]. Bounds are unchecked. Each widening product fits
// signed48; the ordered three-product sum has magnitude <= 3*2^46 < 2^48,
// satisfying the reused rounding helper's positive-headroom precondition.
// Divide the sum by 2^22, round nearest (ties to even), clamp to signed24,
// then commit the UNMODIFIED input and SATURATED output to caller-owned state.
// Coefficients can change every call without resetting history. The function
// does not retain coefficient references. Use separate state per channel and
// serialize access; coefficients must not change concurrently with this call.
// No allocation, exceptions, floating arithmetic, smoothing, lookahead or
// added sample latency. Rate, units/conversion, coefficient design, stability,
// control timing, signal-chain placement and block iteration belong to callers.
inline std::int32_t fixedFirstOrder24Q22(
    std::int32_t input, const FixedFirstOrder24Q22Coefficients& coefficients,
    FixedFirstOrder24Q22State& state) noexcept {
    const auto sum = std::int64_t(coefficients.b0) * input
        + std::int64_t(coefficients.b1) * state.previousInput
        + std::int64_t(coefficients.feedback) * state.previousOutput;
    // Reuse the maintained exact transfer, with a discarded zero lane. Portable
    // selection keeps this scalar primitive independent of architecture flags
    // and avoids modifying the AArch64 cumulative saturation flag FPSR.QC.
    const auto output = roundShiftEvenClampI64x2<22, 24,
        IntegerTransferBackend::portable>({sum, 0})[0];
    state.previousInput = input;
    state.previousOutput = output;
    return output;
}

} // namespace dsp_lab::runtime

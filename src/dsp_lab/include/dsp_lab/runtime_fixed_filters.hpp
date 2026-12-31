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
namespace detail {
template<bool Floor>
inline std::int32_t fixedFirstOrder24Q22Value(
    std::int32_t input, const FixedFirstOrder24Q22Coefficients& coefficients,
    FixedFirstOrder24Q22State& state) noexcept {
    const auto sum = std::int64_t(coefficients.b0) * input
        + std::int64_t(coefficients.b1) * state.previousInput
        + std::int64_t(coefficients.feedback) * state.previousOutput;
    // Reuse the maintained exact transfer, with a discarded zero lane. Portable
    // selection keeps this scalar primitive independent of architecture flags
    // and avoids modifying the AArch64 cumulative saturation flag FPSR.QC.
    const auto output = Floor ? floorShiftClampI64x2<22, 24>({sum, 0})[0]
        : roundShiftEvenClampI64x2<22, 24,
            IntegerTransferBackend::portable>({sum, 0})[0];
    state.previousInput = input;
    state.previousOutput = output;
    return output;
}

} // namespace detail

// Existing nearest-even entry point; its signature and arithmetic are retained.
inline std::int32_t fixedFirstOrder24Q22(
    std::int32_t input, const FixedFirstOrder24Q22Coefficients& coefficients,
    FixedFirstOrder24Q22State& state) noexcept {
    return detail::fixedFirstOrder24Q22Value<false>(input, coefficients, state);
}

// Same bounds, units, added-feedback signs, ownership and commit semantics as
// fixedFirstOrder24Q22 above, but floor the ENTIRE sum /2^22 before signed24
// saturation. Negative fractions round toward minus infinity, never toward zero.
// No per-product rounding or clamp. Stored output is saturated; coefficient
// changes retain state. Caller owns reset timing and coefficient stability.
inline std::int32_t fixedFirstOrder24Q22Floor(
    std::int32_t input, const FixedFirstOrder24Q22Coefficients& coefficients,
    FixedFirstOrder24Q22State& state) noexcept {
    return detail::fixedFirstOrder24Q22Value<true>(input, coefficients, state);
}

// Five signed24 coefficients with 22 fractional bits. Feedback signs are
// included: f1 and f2 are ADDED, never negated by the kernel.
struct FixedSecondOrder24Q22Coefficients {
    std::int32_t b0 = 0, b1 = 0, b2 = 0, f1 = 0, f2 = 0;
};

// Separate input/output histories in signed24 sample words, newest first.
// Caller owns one state per independent section/channel; copies fork a stream.
struct FixedSecondOrder24Q22State {
    std::int32_t input1 = 0, input2 = 0, output1 = 0, output2 = 0;
    void reset() noexcept { input1 = input2 = output1 = output2 = 0; }
};

// Explicit transfer policy for recurrences whose boundary and steady-state
// consumers use different transfers. This never changes coefficient/history
// units or adds smoothing, lookahead, block ownership or a hidden cadence.
enum class FixedFilterRounding { nearestEven, floor };

// PRECONDITION: all sample, coefficient and incoming history words are
// signed24, unchecked. FeedforwardLeftShift is in [0,12]. Compute the complete
// three-product feedforward sum, multiply it by 2^FeedforwardLeftShift, ADD
// the two unscaled feedback products, then transfer sum/2^22 using the explicit
// policy and signed24 saturation. No intermediate product rounding/clamping.
// The largest ordered partial sum is bounded by 3*2^58+2*2^46 < 2^60, so signed64
// and the nearest-even helper's positive headroom are sufficient for all shifts.
// Unmodified input and saturated output become state. Caller owns coefficient
// timing, any coefficient history, vector-edge selection and independent lanes.
// No allocation, exceptions, float, mutable globals or added sample latency.
template<unsigned FeedforwardLeftShift,
         FixedFilterRounding Rounding = FixedFilterRounding::nearestEven>
inline std::int32_t fixedSecondOrder24Q22ShiftedFeedforward(
    std::int32_t input, const FixedSecondOrder24Q22Coefficients& coefficients,
    FixedSecondOrder24Q22State& state) noexcept {
    static_assert(FeedforwardLeftShift <= 12, "FeedforwardLeftShift must be in [0,12]");
    const auto feedforward = std::int64_t(coefficients.b0) * input
        + std::int64_t(coefficients.b1) * state.input1
        + std::int64_t(coefficients.b2) * state.input2;
    const auto sum = feedforward * (std::int64_t{1} << FeedforwardLeftShift)
        + std::int64_t(coefficients.f1) * state.output1
        + std::int64_t(coefficients.f2) * state.output2;
    const auto output = Rounding == FixedFilterRounding::floor
        ? floorShiftClampI64x2<22,24>({sum,0})[0]
        : roundShiftEvenClampI64x2<22,24,IntegerTransferBackend::portable>({sum,0})[0];
    state.input2 = state.input1;state.input1 = input;
    state.output2 = state.output1;state.output1 = output;
    return output;
}

// PRECONDITION: input, all coefficients and incoming history words are in
// [-8388608, 8388607], unchecked. Each widened product has magnitude <=2^46;
// every ordered partial sum is bounded by 5*2^46 <2^49 (doubled <2^50), so
// signed64 is sufficient and no signed56 accumulator wrap can occur either.
// Round the entire sum /2^22 once, nearest ties-even, then saturate signed24.
// History saves unmodified input and SATURATED output after the calculation.
// Coefficient updates preserve history; no coefficient reference is retained.
// Caller serializes state access and keeps coefficients immutable during calls.
// No allocation, exceptions, float, smoothing, lookahead or added sample delay.
// Coefficient design/stability, rate/units, conversion, control/reset timing,
// cascade topology, external feedback and block iteration belong to callers.
inline std::int32_t fixedSecondOrder24Q22(
    std::int32_t input, const FixedSecondOrder24Q22Coefficients& coefficients,
    FixedSecondOrder24Q22State& state) noexcept {
    const auto sum = std::int64_t(coefficients.b0) * input
        + std::int64_t(coefficients.b1) * state.input1
        + std::int64_t(coefficients.b2) * state.input2
        + std::int64_t(coefficients.f1) * state.output1
        + std::int64_t(coefficients.f2) * state.output2;
    const auto output = roundShiftEvenClampI64x2<22, 24,
        IntegerTransferBackend::portable>({sum, 0})[0];
    state.input2 = state.input1;
    state.input1 = input;
    state.output2 = state.output1;
    state.output1 = output;
    return output;
}

} // namespace dsp_lab::runtime

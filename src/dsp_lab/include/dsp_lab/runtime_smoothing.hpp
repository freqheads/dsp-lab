// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <cstdint>
namespace dsp_lab::runtime {
// Coefficients are supplied by the caller, which owns units and update cadence.
// Explicit forms preserve rounding; compile without fast-math/reassociation.
enum class SmoothingForm { delta, decay, fusedDecay };
enum class Settle { none, stagnation, absoluteTolerance };
template <class T, SmoothingForm Form = SmoothingForm::delta, Settle Finish = Settle::none>
inline T smooth(T state, T target, T coefficient, T tolerance = T(0)) noexcept {
    T next;
    if constexpr (Form == SmoothingForm::delta) {
        // Preserve the original single-expression form: a consumer whose
        // compiler permits contraction may fuse this multiply/add. The decay
        // and asymmetric-envelope forms retain their separate boundaries.
        state += coefficient * (target - state);
        next = state;
    } else if constexpr (Form == SmoothingForm::decay) {
        const T delta = state - target;
        const T product = delta * coefficient;
        next = target + product;
    } else
        next = std::fma(coefficient, state - target, target);
    if constexpr (Finish == Settle::stagnation) {
        if (next == state)
            return target;
    }
    if constexpr (Finish == Settle::absoluteTolerance) {
        if (std::abs(target - next) < tolerance)
            return target;
    }
    return next;
}
template <class T> inline T elapsedDecay(T decay, std::uint64_t frames) noexcept {
    T factor = T(1), base = decay;
    while (frames) {
        if (frames & 1u)
            factor *= base;
        frames >>= 1u;
        if (frames)
            base *= base;
    }
    return factor;
}
template <class T> inline T asymmetricEnvelope(T state, T input, T attack, T release) noexcept {
    const T delta = input - state;
    const T rate = delta > T(0) ? attack : release;
    const T change = delta * rate;
    return state + change;
}
} // namespace dsp_lab::runtime

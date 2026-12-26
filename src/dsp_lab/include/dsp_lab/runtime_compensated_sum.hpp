// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <limits>
#if !defined(__clang__) && !defined(__GNUC__)
#error experimental_neumaier_requires_clang_or_gcc_local_fp_controls
#endif
#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
#error experimental_neumaier_requires_no_fast_math_or_finite_only
#endif

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("fp-contract=off")
#endif

namespace dsp_lab::runtime::experimental {
// Additive experimental binary64 Neumaier accumulator. Retains the existing
// scalar tracker accumulator expressions; ordinary tracker entry points are
// not redirected. No universal exact-sum/FP-status/default preservation claim.
// Caller retains RNE/masked traps and compiler FP semantics; no fenv changes.
class DoubleNeumaierSum {
    static_assert(std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53, "DoubleNeumaierSum requires IEEE binary64");
public:
    void clear() noexcept { high_ = low_ = 0.; }
    void add(double value) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        const double total = high_ + value;
        if (std::abs(high_) >= std::abs(value))
            low_ += (high_ - total) + value;
        else
            low_ += (value - total) + high_;
        high_ = total;
    }
    double value() const noexcept { return high_ + low_; }
private:
    double high_ = 0., low_ = 0.;
};
} // namespace dsp_lab::runtime::experimental

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

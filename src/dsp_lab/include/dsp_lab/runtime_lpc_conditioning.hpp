// SPDX-License-Identifier: MIT
#pragma once
#include "runtime_lpc.hpp"
namespace dsp_lab::runtime {

// Replace a[k] with a[k]*poleRadiusScale^k for active k=1..order. The
// coefficient convention is A(z)=1+sum(a[k]*z^-k). In exact arithmetic the
// polynomial's poles move radially by poleRadiusScale. This is NOT a proof of
// rounded-polynomial stability, an amplitude bound, or a model-update policy.
//
// Require a usable finite active model and finite 0<poleRadiusScale<=1. Error
// metadata and inactive coefficients retain their ORIGINAL values; the fit
// variance is not recomputed for the altered polynomial. Scale1 copies fields
// exactly. Failure preserves output; input/output may be the same model.
//
// Repeatedly scale each coefficient, avoiding premature underflow of a shared
// gamma^k before it meets a large coefficient. Arithmetic is ordinary double
// multiplication, k times per coefficient: O(order^2), at most300 products.
// Final small coefficients may underflow according to the caller's floating-
// point environment. No gain normalization, roots, allocation, history, I/O,
// exceptions, preparation/reset, or audio queue. Caller serializes output.
inline bool expandLpcBandwidth(const LpcModel& input, double poleRadiusScale,
                               LpcModel& output) noexcept {
    if (!lpc_detail::usable(input) || !std::isfinite(poleRadiusScale) ||
        !(poleRadiusScale > 0. && poleRadiusScale <= 1.)) return false;
    if (poleRadiusScale == 1.) { output = input; return true; }
    auto result = input;
    for (std::size_t k = 1; k <= result.order; ++k) {
        double value = result.a[k];
        for (std::size_t step = 0; step < k; ++step) value *= poleRadiusScale;
        if (!std::isfinite(value)) return false;
        result.a[k] = value;
    }
    output = result;
    return true;
}

} // namespace dsp_lab::runtime

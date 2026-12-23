// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_lpc.hpp>

namespace dsp_lab::runtime {

// Caller-owned fixed scratch: 2*Capacity long doubles, no setup allocation.
// Contents are temporary and unspecified after success or failure. Do not
// overlap samples/output with scratch or share scratch between concurrent calls.
template<std::size_t Capacity>
struct BurgLpcScratch {
    static constexpr std::size_t capacity = Capacity;
    std::array<long double, Capacity> forward{};
    std::array<long double, Capacity> backward{};
};

struct BurgLpcDiagnostics {
    double initialMeanSquare = 0.;
    // Stage-indexed: reflection[0] is unused/zero; entries above order are zero.
    std::array<double, LpcModel::maxOrder + 1> reflection{};
    double maximumAbsoluteRawReflection = 0.;
    std::size_t clippedStages = 0;
};

// Classical Burg fit of caller-prewindowed chronological linear samples.
// No mean removal, window, amplitude normalization, loading or queued latency.
// count must exceed order (1..24) and fit Capacity. O(count*order+order^2).
// At stage m, using old residuals and i=m..count-1:
//   k = -2*sum(f[i]*b[i-1]) / sum(f[i]^2+b[i-1]^2), clipped to +/-limit;
//   f_new[i] = f_old[i] + k*b_old[i-1];
//   b_new[i] = b_old[i-1] + k*f_old[i].
// Descending i preserves old b[i-1]. Polynomial step-up uses old coefficients:
//   a_new[j] = a_old[j] + k*a_old[m-j], a_new[m]=k, a[0]=1.
// predictionError = mean(x^2)*product(1-k^2), in squared sample units. This is
// the stabilized recursion estimate, not measured finite-window residual MSE.
// Windowing and clipping change the fitted model and later-stage residuals.
// All intermediates use the platform's actual long-double precision. Build
// without fast-math/reassociation; contraction can affect numerical results.
// False on invalid settings/span/energy, nonfinite arithmetic, undefined stage
// denominator, or an unrepresentable positive double error. Model/diagnostics
// are unchanged on false; scratch may change. No implicit lower-order fallback.
template<std::size_t Capacity>
inline bool analyzeBurgLpc(const double* chronologicalSamples, std::size_t count,
                           std::size_t order, double reflectionLimit,
                           BurgLpcScratch<Capacity>& scratch, LpcModel& output,
                           BurgLpcDiagnostics* diagnostics = nullptr) noexcept {
    if (!chronologicalSamples || order == 0 || order > LpcModel::maxOrder ||
        count <= order || count > Capacity ||
        !std::isfinite(reflectionLimit) || !(reflectionLimit > 0. && reflectionLimit < 1.))
        return false;
    long double energy = 0.;
    for (std::size_t i = 0; i < count; ++i) {
        if (!std::isfinite(chronologicalSamples[i])) return false;
        const long double x = chronologicalSamples[i];
        scratch.forward[i] = x;
        scratch.backward[i] = x;
        energy += x * x;
    }
    energy /= static_cast<long double>(count);
    const double initialEnergy = static_cast<double>(energy);
    if (!(energy > 0.) || !std::isfinite(energy) ||
        !(initialEnergy > 0.) || !std::isfinite(initialEnergy)) return false;
    BurgLpcDiagnostics detail;
    detail.initialMeanSquare = initialEnergy;
    std::array<long double, LpcModel::maxOrder + 1> a{};
    a[0] = 1.;
    const long double limit = reflectionLimit;
    for (std::size_t stage = 1; stage <= order; ++stage) {
        long double cross = 0., denominator = 0.;
        for (std::size_t i = stage; i < count; ++i) {
            const auto f = scratch.forward[i], b = scratch.backward[i - 1];
            cross += f * b;
            denominator += f * f + b * b;
        }
        if (!(denominator > 0.) || !std::isfinite(denominator) || !std::isfinite(cross))
            return false;
        const long double raw = -2.L * (cross / denominator);
        if (!std::isfinite(raw)) return false;
        const long double reflection = std::clamp(raw, -limit, limit);
        detail.maximumAbsoluteRawReflection = std::max(detail.maximumAbsoluteRawReflection,
                                                       static_cast<double>(std::abs(raw)));
        detail.reflection[stage] = static_cast<double>(reflection);
        if (raw != reflection) ++detail.clippedStages;
        const auto previous = a;
        for (std::size_t j = 1; j < stage; ++j) {
            a[j] = previous[j] + reflection * previous[stage - j];
            if (!std::isfinite(a[j])) return false;
        }
        a[stage] = reflection;
        energy *= 1.L - reflection * reflection;
        if (!(energy > 0.) || !std::isfinite(energy)) return false;
        // Update in reverse so the previous stage's backward[i-1] survives.
        for (std::size_t i = count; i-- > stage;) {
            const auto f = scratch.forward[i], b = scratch.backward[i - 1];
            const auto nextForward = f + reflection * b;
            const auto nextBackward = b + reflection * f;
            if (!std::isfinite(nextForward) || !std::isfinite(nextBackward)) return false;
            scratch.forward[i] = nextForward;
            scratch.backward[i] = nextBackward;
        }
    }
    LpcModel result;
    result.order = order;
    result.predictionError = static_cast<double>(energy);
    if (!(result.predictionError > 0.) || !std::isfinite(result.predictionError)) return false;
    for (std::size_t j = 1; j <= order; ++j) {
        result.a[j] = static_cast<double>(a[j]);
        if (!std::isfinite(result.a[j])) return false;
    }
    result.valid = true;
    output = result;
    if (diagnostics) *diagnostics = detail;
    return true;
}

} // namespace dsp_lab::runtime

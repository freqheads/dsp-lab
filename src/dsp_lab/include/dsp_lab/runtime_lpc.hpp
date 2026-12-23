// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace dsp_lab::runtime {

struct LpcModel {
    static constexpr std::size_t maxOrder = 24;
    std::size_t order = 0;
    std::array<double, maxOrder + 1> a{1.};
    double predictionError = 0.;
    bool valid = false;
};

namespace lpc_detail {
inline bool usable(const LpcModel& model) noexcept {
    if (!model.valid || model.order == 0 || model.order > LpcModel::maxOrder ||
        model.a[0] != 1. || !std::isfinite(model.predictionError) || model.predictionError < 0.)
        return false;
    for (std::size_t i = 1; i <= model.order; ++i)
        if (!std::isfinite(model.a[i])) return false;
    return true;
}
} // namespace lpc_detail

// Chronological caller-prewindowed samples. r[k]=sum(x[i]*x[i-k])/count;
// no mean removal, window, amplitude normalization or implicit sample delay.
// Diagonal loading multiplies r[0] by 1+relativeDiagonalLoad. Levinson reflection
// coefficients are clipped to +/-reflectionLimit. The final positive recursion
// error is reported in amplitude squared (loaded/stabilized, not measured MSE).
// Cost O(count*order+order^2), stack-only storage bounded by maxOrder. Caller
// supplies a valid count-sample span and chooses a bounded count/update cadence.
// Invalid settings, silence, overflow or nonpositive error return false; output
// is unchanged. Long-double intermediates use the platform's actual precision.
inline bool analyzeLpc(const double* chronologicalSamples, std::size_t count,
                       std::size_t order, double relativeDiagonalLoad,
                       double reflectionLimit, LpcModel& output) noexcept {
    if (!chronologicalSamples || order == 0 || order > LpcModel::maxOrder || count <= order ||
        !std::isfinite(relativeDiagonalLoad) || relativeDiagonalLoad < 0. ||
        !std::isfinite(reflectionLimit) || !(reflectionLimit > 0. && reflectionLimit < 1.))
        return false;
    for (std::size_t i = 0; i < count; ++i)
        if (!std::isfinite(chronologicalSamples[i])) return false;
    std::array<long double, LpcModel::maxOrder + 1> correlation{}, a{}, next{};
    for (std::size_t lag = 0; lag <= order; ++lag) {
        long double sum = 0.;
        for (std::size_t i = lag; i < count; ++i)
            sum += static_cast<long double>(chronologicalSamples[i]) * chronologicalSamples[i - lag];
        correlation[lag] = sum / static_cast<long double>(count);
        if (!std::isfinite(correlation[lag])) return false;
    }
    correlation[0] *= 1.L + static_cast<long double>(relativeDiagonalLoad);
    long double error = correlation[0];
    if (!(error > 0.) || !std::isfinite(error)) return false;
    a[0] = 1.;
    for (std::size_t stage = 1; stage <= order; ++stage) {
        long double numerator = correlation[stage];
        for (std::size_t j = 1; j < stage; ++j) numerator += a[j] * correlation[stage - j];
        if (!std::isfinite(numerator)) return false;
        const long double rawReflection = -numerator / error;
        if (!std::isfinite(rawReflection)) return false;
        const long double reflection = std::clamp(rawReflection,
            -static_cast<long double>(reflectionLimit), static_cast<long double>(reflectionLimit));
        next = a;
        for (std::size_t j = 1; j < stage; ++j) next[j] = a[j] + reflection * a[stage - j];
        next[stage] = reflection;
        error *= 1.L - reflection * reflection;
        if (!(error > 0.) || !std::isfinite(error)) return false;
        a = next;
    }
    LpcModel result;
    result.order = order;
    result.predictionError = static_cast<double>(error);
    if (!(result.predictionError > 0.) || !std::isfinite(result.predictionError)) return false;
    for (std::size_t j = 1; j <= order; ++j) {
        result.a[j] = static_cast<double>(a[j]);
        if (!std::isfinite(result.a[j])) return false;
    }
    result.valid = true;
    output = result;
    return true;
}

// e[n]=x[n]+sum(k=1..order,a[k]*x[n-k]). Retains the last24 accepted
// inputs even when order is smaller. No allocation, locks, IO, lookahead or
// implicit gain. Caller serializes model/state and supplies stable finite
// models (analyzeLpc or independently verified). Processing validates format
// and finiteness, not a full per-sample Schur-stability proof.
class LpcInverse {
  public:
    void reset() noexcept { history_.fill(0.); }
    // False leaves both output and all history unchanged.
    bool process(double input, const LpcModel& model, double& output) noexcept {
        if (!std::isfinite(input) || !lpc_detail::usable(model)) return false;
        double value = input;
        for (std::size_t k = 1; k <= model.order; ++k) value += model.a[k] * history_[k - 1];
        if (!std::isfinite(value)) return false;
        for (std::size_t k = history_.size() - 1; k > 0; --k) history_[k] = history_[k - 1];
        history_[0] = input;
        output = value;
        return true;
    }
  private:
    std::array<double, LpcModel::maxOrder> history_{};
};

// Solve y+sum(a[k]*D_lambda^k(y))=excitation sample-online, where
// D_lambda=(z^-1-lambda)/(1-lambda*z^-1), |lambda|<1. Lambda0 is the ordinary
// all-pole inverse of LpcInverse for the same fixed model. Warping is nonlinear
// in frequency; knob-to-lambda mapping and model/control updates are caller
// policy. No audio queue is introduced; IIR frequency-dependent phase remains.
class WarpedAllPole {
  public:
    void reset() noexcept { states_.fill(0.); }
    // All24 all-pass states remain live across model-order changes. Arbitrary
    // rapid coefficient/lambda switching has no blanket stability guarantee.
    // A denominator within64epsilon of its term-magnitude scale is rejected.
    // False leaves output and every state unchanged; caller owns any fallback.
    bool process(double excitation, const LpcModel& model, double lambda, double& output) noexcept {
        if (!std::isfinite(excitation) || !std::isfinite(lambda) || std::abs(lambda) >= 1. ||
            !lpc_detail::usable(model)) return false;
        double p = 1., q = 0., denominator = 1., numerator = excitation, scale = 1.;
        for (std::size_t k = 1; k <= model.order; ++k) {
            p *= -lambda;
            q = states_[k - 1] - lambda * q;
            const double term = model.a[k] * p;
            denominator += term;
            numerator -= model.a[k] * q;
            scale += std::abs(term);
        }
        if (!std::isfinite(denominator) || !std::isfinite(numerator) || !std::isfinite(scale) ||
            std::abs(denominator) <= 64. * std::numeric_limits<double>::epsilon() * scale)
            return false;
        const double value = numerator / denominator;
        if (!std::isfinite(value)) return false;
        auto next = states_;
        double previous = value;
        for (std::size_t k = 0; k < next.size(); ++k) {
            const double current = states_[k] - lambda * previous;
            next[k] = previous + lambda * current;
            if (!std::isfinite(current) || !std::isfinite(next[k])) return false;
            previous = current;
        }
        states_ = next;
        output = value;
        return true;
    }
  private:
    std::array<double, LpcModel::maxOrder> states_{};
};

} // namespace dsp_lab::runtime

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

inline bool fit(std::array<long double, LpcModel::maxOrder + 1> correlation,
                std::size_t order, double relativeDiagonalLoad,
                double reflectionLimit, LpcModel& output) noexcept {
    std::array<long double, LpcModel::maxOrder + 1> a{}, next{};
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
} // namespace lpc_detail

// Evaluate the current inverse model on caller-owned raw history, newest first:
// samples[0]=x[n], samples[1]=x[n-1], ... . Count must cover order+1;
// all count samples must be finite, though only the first order+1 enter the dot
// product. No state, allocation, window, normalization or implicit gain.
// False leaves output unchanged. Pass exactly order+1 for bounded O(order) work.
inline bool evaluateLpcInverse(const double* newestFirstSamples, std::size_t count,
                               const LpcModel& model, double& output) noexcept {
    if (!newestFirstSamples || !lpc_detail::usable(model) || count <= model.order)
        return false;
    for (std::size_t i = 0; i < count; ++i)
        if (!std::isfinite(newestFirstSamples[i])) return false;
    double value = newestFirstSamples[0];
    for (std::size_t k = 1; k <= model.order; ++k)
        value += model.a[k] * newestFirstSamples[k];
    if (!std::isfinite(value)) return false;
    output = value;
    return true;
}

// Generic lag-basis polynomial evaluation. Basis[0] is the current input;
// remaining entries can be unit delays or a caller-defined all-pass lag basis.
// Validation, arithmetic and failure semantics match evaluateLpcInverse.
inline bool evaluateLpcBasis(const double* basis, std::size_t count,
                             const LpcModel& model, double& output) noexcept {
    return evaluateLpcInverse(basis, count, model, output);
}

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
    std::array<long double, LpcModel::maxOrder + 1> correlation{};
    for (std::size_t lag = 0; lag <= order; ++lag) {
        long double sum = 0.;
        for (std::size_t i = lag; i < count; ++i)
            sum += static_cast<long double>(chronologicalSamples[i]) * chronologicalSamples[i - lag];
        correlation[lag] = sum / static_cast<long double>(count);
        if (!std::isfinite(correlation[lag])) return false;
    }
    return lpc_detail::fit(correlation, order, relativeDiagonalLoad, reflectionLimit, output);
}

// Caller-owned chronological row-major lag-basis samples. Active row entries
// are v0..v_order; padding above order is ignored. r[k]=mean(v0*vk).
// No implicit basis construction/window/mean removal. Count>order,
// rowStride>=order+1; invalid spans/settings/energy return false transactionally.
inline bool analyzeLpcBasis(const double* chronologicalRows, std::size_t count,
                            std::size_t rowStride, std::size_t order,
                            double relativeDiagonalLoad, double reflectionLimit,
                            LpcModel& output) noexcept {
    if (!chronologicalRows || order == 0 || order > LpcModel::maxOrder ||
        count <= order || rowStride <= order ||
        !std::isfinite(relativeDiagonalLoad) || relativeDiagonalLoad < 0. ||
        !std::isfinite(reflectionLimit) || !(reflectionLimit > 0. && reflectionLimit < 1.) ||
        count - 1 > (std::numeric_limits<std::size_t>::max() - order) / rowStride)
        return false;
    for (std::size_t row = 0; row < count; ++row)
        for (std::size_t k = 0; k <= order; ++k)
            if (!std::isfinite(chronologicalRows[row * rowStride + k])) return false;
    std::array<long double, LpcModel::maxOrder + 1> correlation{};
    for (std::size_t lag = 0; lag <= order; ++lag) {
        long double sum = 0.;
        for (std::size_t row = 0; row < count; ++row)
            sum += static_cast<long double>(chronologicalRows[row * rowStride]) *
                chronologicalRows[row * rowStride + lag];
        correlation[lag] = sum / static_cast<long double>(count);
        if (!std::isfinite(correlation[lag])) return false;
    }
    return lpc_detail::fit(correlation, order, relativeDiagonalLoad, reflectionLimit, output);
}

// Emits v0=input and vk=D_alpha(v[k-1]) for all24 stages. State is fixed
// instance-owned storage. Each call updates the complete chain, so subsequent
// model-order changes do not activate stale stages. No allocation or queue.
class AllpassDelayBasis {
  public:
    void reset() noexcept { states_.fill(0.); }
    // False leaves both the entire basis output and all states unchanged.
    bool process(double input, double alpha,
                 std::array<double, LpcModel::maxOrder + 1>& basis) noexcept {
        if (!std::isfinite(input) || !std::isfinite(alpha) || std::abs(alpha) >= 1.) return false;
        std::array<double, LpcModel::maxOrder + 1> values{};
        auto next = states_;
        values[0] = input;
        for (std::size_t k = 0; k < states_.size(); ++k) {
            values[k + 1] = states_[k] - alpha * values[k];
            next[k] = values[k] + alpha * values[k + 1];
            if (!std::isfinite(values[k + 1]) || !std::isfinite(next[k])) return false;
        }
        states_ = next;
        basis = values;
        return true;
    }
  private:
    std::array<double, LpcModel::maxOrder> states_{};
};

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

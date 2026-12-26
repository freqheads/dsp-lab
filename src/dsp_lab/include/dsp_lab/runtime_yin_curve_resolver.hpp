// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_pitch.hpp>
#include <dsp_lab/runtime_compensated_sum.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("fp-contract=off")
#endif

namespace dsp_lab::runtime::experimental {
enum class YinCurveResolverStatus { invalidArguments, notReady, unavailable, numericalRejected, silent, unvoiced, voiced };

// Additive experimental resolver. Arithmetic provenance:
// runtime_pitch_neumaier.hpp::NeumaierRollingYin::estimate(), inspected SHA256
// f2bed3c34ced811598ab2f2dbda5890ab4b165415280c75ff3a42838efb3fdd5.
// Retains generic CMNDF, first-threshold descent and parabolic interpolation.
// No VoxShift near-global/crossing/confirmation policy is present.
//
// Caller supplies full raw lags[0..maximumLag+1], disjoint writable normalized
// storage, a READY result with current samplesSeen, the ORIGINAL uncentered
// window energy, and explicit accumulator. Bounds come from validated setup.
// Arrays remain caller-owned. No allocation, history, fenv changes or I/O.
// The normalized curve is all NaN on numerical rejection; negatives are not
// clamped. Extra finite-total validation handles arbitrary external raw curves.
// Broad frozen-wrapper proof is REQUIRED before redirecting any ordinary tracker.
template<class Accumulator = DoubleNeumaierSum>
YinCurveResolverStatus resolveYinCurve(const RollingYinConfig& config,
        std::size_t minimumLag, std::size_t maximumLag,
        const double* raw, std::size_t rawAvailable,
        double* normalized, std::size_t normalizedAvailable,
        double uncenteredEnergy, RollingYinResult& result) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
    const double missing = std::numeric_limits<double>::quiet_NaN();
    // Invalid arguments / not-ready calls do not publish a query timestamp.
    result.updated = false; result.estimateSample = 0;
    result.voiced = false;
    result.frequencyHz = result.periodSamples = result.confidence = result.rms = 0.;
    if (!raw || !normalized || minimumLag < 1 || maximumLag < minimumLag ||
        maximumLag > std::numeric_limits<std::size_t>::max() - 2 ||
        rawAvailable < maximumLag + 2 || normalizedAvailable < maximumLag + 2 ||
        !std::isfinite(config.sampleRate) || config.sampleRate <= 0. ||
        !std::isfinite(config.minHz) || config.minHz <= 0. ||
        !std::isfinite(config.maxHz) || config.maxHz <= config.minHz ||
        config.maxHz > config.sampleRate / 2. || config.windowSamples < 2 ||
        !std::isfinite(config.threshold) || config.threshold <= 0. || config.threshold >= 1. ||
        !std::isfinite(config.silenceRms) || config.silenceRms < 0.) {
        if (normalized) std::fill(normalized, normalized + normalizedAvailable, missing);
        return YinCurveResolverStatus::invalidArguments;
    }
    std::fill(normalized, normalized + maximumLag + 2, missing);
    if (!result.ready) return YinCurveResolverStatus::notReady;
    result.updated = true; result.estimateSample = result.samplesSeen;
    normalized[0] = 1.;
    if (std::isfinite(uncenteredEnergy) && uncenteredEnergy >= 0.)
        result.rms = std::sqrt(uncenteredEnergy / static_cast<double>(config.windowSamples));
    Accumulator cumulative; cumulative.clear();
    bool numerical = true;
    for (std::size_t lag = 1; lag <= maximumLag + 1; ++lag) {
        const double value = raw[lag];
        if (!std::isfinite(value) || value < 0.) numerical = false;
        if (numerical) {
            cumulative.add(value);
            const double total = cumulative.value();
            if (!std::isfinite(total) || total < 0.) numerical = false;
            if (numerical) {
                normalized[lag] = total > 0. ? value * static_cast<double>(lag) / total : 1.;
                if (!std::isfinite(normalized[lag])) numerical = false;
            }
        }
        if (!numerical) normalized[lag] = missing;
    }
    if (!numerical || !std::isfinite(uncenteredEnergy) || uncenteredEnergy < 0.) {
        std::fill(normalized, normalized + maximumLag + 2, missing);
        return YinCurveResolverStatus::numericalRejected;
    }
    if (result.rms <= config.silenceRms) return YinCurveResolverStatus::silent;
    for (std::size_t lag = minimumLag; lag <= maximumLag; ++lag) {
        if (!(normalized[lag] < config.threshold)) continue;
        while (lag < maximumLag && normalized[lag + 1] < normalized[lag]) ++lag;
        const double a = normalized[lag - 1], b = normalized[lag], c = normalized[lag + 1];
        const double denominator = a - 2. * b + c;
        double displacement = 0.;
        if (denominator > 0.)
            displacement = std::clamp(.5 * (a - c) / denominator, -.5, .5);
        const double period = std::clamp(static_cast<double>(lag) + displacement,
            config.sampleRate / config.maxHz, config.sampleRate / config.minHz);
        result.periodSamples = period;
        result.frequencyHz = config.sampleRate / period;
        result.confidence = std::clamp(1. - b, 0., 1.);
        result.voiced = true;
        return YinCurveResolverStatus::voiced;
    }
    return YinCurveResolverStatus::unvoiced;
}
} // namespace dsp_lab::runtime::experimental

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

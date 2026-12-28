// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_fft_yin_curve.hpp>
#include <dsp_lab/runtime_yin_curve_resolver.hpp>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("fp-contract=off")
#endif

namespace dsp_lab::runtime::experimental {
enum class FftYinUncertifiedCurveUse { holdUnavailable, diagnosticOptIn };
enum class FftYinTrackerCurveState { noQuery, rawUnavailable, rawAmbiguous, uncertifiedHeld, resolverRejected, resolved };
struct FftYinOptions {
    FftYinCurveConfig curve{}; // Explicit W/lastLag/N/cadence; must match YIN setup.
    FftYinUncertifiedCurveUse uncertified = FftYinUncertifiedCurveUse::holdUnavailable;
};
struct FftYinTrackerDiagnostics {
    FftYinTrackerCurveState state = FftYinTrackerCurveState::noQuery;
    YinCurveResolverStatus resolution = YinCurveResolverStatus::notReady;
    double currentUncenteredRollingEnergy = 0.;
    bool inputRejected = false;
};

// Setup-only, transactional geometry/policy composition. All sound-specific
// window/range/cadence choices are already explicit in config. No plan tables,
// allocations, state/history or FP-mode changes occur here. Output may alias
// basePolicy; false preserves it. N is the smallest power of two covering
// W+floor(rate/minHz)+1, including interpolation support.
template<std::size_t MaxFft, std::size_t MaxHistory, std::size_t MaxComputedLag>
bool configureFftYinOptions(const RollingYinConfig& config,
        const FftYinOptions& basePolicy, FftYinOptions& outputOptions) noexcept {
    static_assert(MaxComputedLag >= 2, "FFT-YIN needs interpolation capacity");
    if (!std::isfinite(config.sampleRate) || config.sampleRate <= 0. ||
        !std::isfinite(config.minHz) || config.minHz <= 0. ||
        !std::isfinite(config.maxHz) || config.maxHz <= config.minHz ||
        config.maxHz > config.sampleRate / 2. || config.windowSamples < 2 ||
        config.windowSamples > MaxHistory || config.estimateCadence == 0 ||
        !std::isfinite(config.threshold) || config.threshold <= 0. || config.threshold >= 1. ||
        !std::isfinite(config.silenceRms) || config.silenceRms < 0. ||
        (basePolicy.uncertified != FftYinUncertifiedCurveUse::holdUnavailable &&
         basePolicy.uncertified != FftYinUncertifiedCurveUse::diagnosticOptIn)) return false;
    const long double first = std::ceil(static_cast<long double>(config.sampleRate) / config.maxHz);
    const long double last = std::floor(static_cast<long double>(config.sampleRate) / config.minHz);
    if (!std::isfinite(first) || !std::isfinite(last) || first < 1. || last < first ||
        last > static_cast<long double>(MaxComputedLag - 1)) return false;
    const auto lastLag = static_cast<std::size_t>(last) + 1;
    if (lastLag > MaxHistory - config.windowSamples) return false;
    const auto history = config.windowSamples + lastLag;
    std::size_t n = 2;
    while (n < history) {
        if (n > MaxFft / 2) return false;
        n *= 2;
    }
    FftYinOptions proposed = basePolicy;
    proposed.curve.window = config.windowSamples; proposed.curve.lastLag = lastLag;
    proposed.curve.fftSize = n; proposed.curve.queryCadence = config.estimateCadence;
    if (!CausalFftDifferenceCurve<MaxFft,MaxHistory,MaxComputedLag>::configurationSupported(proposed.curve)) return false;
    outputOptions = proposed; return true;
}

// Additive experimental tracker, never an automatic ordinary-tracker alias.
// Constructor requires an explicit policy; a consumer-owned setup adapter would
// supply it before the existing prepare(config) call. Actual callable subset
// used by an analysis consumer is provided below, with ordinary public config/
// result structs. No fake NEON/backend receipts or ordinary rolling-repair API exists.
template<std::size_t MaxFft, std::size_t MaxHistory, std::size_t MaxComputedLag,
         class Accumulator = DoubleNeumaierSum>
class FftYinTracker {
    static_assert(MaxComputedLag >= 2, "Tracker capacity must include interpolation support");
public:
    explicit FftYinTracker(const FftYinOptions& options) : options_(options) {}
    FftYinTracker(const FftYinTracker&) = delete;
    FftYinTracker& operator=(const FftYinTracker&) = delete;

    // Setup only. Throws on invalid/unsupported geometry, leaving prior state
    // intact. Generic config arithmetic follows the existing shared tracker.
    void prepare(const RollingYinConfig& config) {
        if (!std::isfinite(config.sampleRate) || config.sampleRate <= 0. ||
            !std::isfinite(config.minHz) || config.minHz <= 0. ||
            !std::isfinite(config.maxHz) || config.maxHz <= config.minHz ||
            config.maxHz > config.sampleRate / 2. || config.windowSamples < 2 ||
            !std::isfinite(config.threshold) || config.threshold <= 0. || config.threshold >= 1. ||
            !std::isfinite(config.silenceRms) || config.silenceRms < 0. || config.estimateCadence == 0)
            throw std::invalid_argument("Invalid FFT-YIN diagnostic configuration");
        const long double first = std::ceil(static_cast<long double>(config.sampleRate) / config.maxHz);
        const long double last = std::floor(static_cast<long double>(config.sampleRate) / config.minHz);
        if (last < first || first < 1. || last > static_cast<long double>(MaxComputedLag - 1))
            throw std::length_error("Unsupported FFT-YIN lag range including interpolation");
        const auto lower = static_cast<std::size_t>(first), upper = static_cast<std::size_t>(last);
        if (options_.curve.window != config.windowSamples || options_.curve.lastLag != upper + 1 ||
            options_.curve.queryCadence != config.estimateCadence ||
            (options_.uncertified != FftYinUncertifiedCurveUse::holdUnavailable &&
             options_.uncertified != FftYinUncertifiedCurveUse::diagnosticOptIn))
            throw std::invalid_argument("Explicit FFT geometry/cadence must match full YIN configuration");
        if (!curve_.prepare(options_.curve))
            throw std::invalid_argument("Unsupported FFT curve policy/capacity");
        config_ = config; minimumLag_ = lower; maximumLag_ = upper; prepared_ = true; reset();
    }

    void reset() noexcept {
        curve_.reset(); energy_.clear(); energyWrite_ = energyCount_ = nonzeroEnergy_ = 0;
        result_ = {}; diagnostics_ = {};
        std::fill(normalized_.begin(), normalized_.end(), nan());
    }

    RollingYinResult push(double sample) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        result_.updated = false; diagnostics_.inputRejected = false;
        if (!prepared_) return result_;
        if (!std::isfinite(sample) || std::abs(sample) > options_.curve.inputMagnitudeBound) {
            reset(); diagnostics_.inputRejected = true; return result_;
        }
        // Proposal for the ORIGINAL uncentered per-push energy arithmetic:
        // newest rounded square/add, oldest rounded square/remove, zero-count
        // clearing. Same W input support; no query-local/centered RMS substitute.
        // Source provenance is the existing private Neumaier push energy block;
        // finite dyadic traces are tested; broad preservation is not implied.
        const double oldSample = energyHistory_[energyWrite_];
        const double newestEnergy = roundedSquare(sample);
        energy_.add(newestEnergy);
        if (newestEnergy != 0.) ++nonzeroEnergy_;
        if (energyCount_ >= config_.windowSamples) {
            const double oldestEnergy = roundedSquare(oldSample);
            energy_.add(-oldestEnergy);
            if (oldestEnergy != 0.) --nonzeroEnergy_;
        }
        if (nonzeroEnergy_ == 0) energy_.clear();
        energyHistory_[energyWrite_] = sample;
        if (++energyWrite_ == config_.windowSamples) energyWrite_ = 0;
        if (energyCount_ < config_.windowSamples) ++energyCount_;
        diagnostics_.currentUncenteredRollingEnergy = energy_.value();

        const auto& raw = curve_.push(sample);
        result_.samplesSeen = raw.samplesSeen; result_.ready = raw.historyReady;
        if (!raw.updated) return result_;
        // Every original query clock is published, including numerical failure.
        // Never preserve the previous voiced estimate on an unavailable query.
        result_.updated = true; result_.estimateSample = raw.query.sample;
        diagnostics_.resolution = YinCurveResolverStatus::unavailable;
        result_.voiced = false;
        result_.frequencyHz = result_.periodSamples = result_.confidence = 0.;
        const double rollingEnergy = energy_.value();
        const double rollingRms = std::isfinite(rollingEnergy) && rollingEnergy >= 0.
            ? std::sqrt(rollingEnergy / static_cast<double>(config_.windowSamples)) : 0.;
        result_.rms = rollingRms;
        std::fill(normalized_.begin(), normalized_.end(), nan());
        if (!raw.query.computed) {
            diagnostics_.state = FftYinTrackerCurveState::rawUnavailable; return result_;
        }
        if (!raw.query.numericallyAvailable || raw.query.unresolvedLags) {
            diagnostics_.state = FftYinTrackerCurveState::rawAmbiguous; return result_;
        }
        if (!raw.query.approximationErrorCertified && options_.uncertified == FftYinUncertifiedCurveUse::holdUnavailable) {
            diagnostics_.state = FftYinTrackerCurveState::uncertifiedHeld; return result_;
        }
        for (std::size_t lag = 0; lag <= maximumLag_ + 1; ++lag)
            differences_[lag] = curve_.lastQueryDifference(lag);
        diagnostics_.resolution = resolveYinCurve<Accumulator>(config_, minimumLag_, maximumLag_,
            differences_.data(), differences_.size(), normalized_.data(), normalized_.size(),
            energy_.value(), result_);
        // The collector publishes this original query even if the resolver
        // rejects an internal argument; generic standalone error calls do not.
        result_.updated = true; result_.estimateSample = raw.query.sample;
        result_.rms = rollingRms;
        diagnostics_.state = diagnostics_.resolution == YinCurveResolverStatus::numericalRejected ||
            diagnostics_.resolution == YinCurveResolverStatus::invalidArguments
            ? FftYinTrackerCurveState::resolverRejected : FftYinTrackerCurveState::resolved;
        return result_;
    }

    const RollingYinResult& result() const noexcept { return result_; }
    const FftYinOptions& options() const noexcept { return options_; }
    bool prepared() const noexcept { return prepared_; }
    bool ready() const noexcept { return result_.ready; }
    std::size_t minimumLag() const noexcept { return minimumLag_; }
    std::size_t maximumLag() const noexcept { return maximumLag_; }
    std::size_t requiredHistorySamples() const noexcept { return curve_.requiredHistorySamples(); }
    double normalizedDifferenceAtLag(std::size_t lag) const noexcept {
        if (!result_.ready || result_.estimateSample == 0 || lag > maximumLag_ + 1) return nan();
        return normalized_[lag];
    }
    const FftYinTrackerDiagnostics& diagnostics() const noexcept { return diagnostics_; }
    const FftYinCurveObservation& rawObservation() const noexcept { return curve_.observation(); }
    double lastQueryDifference(std::size_t lag) const noexcept { return curve_.lastQueryDifference(lag); }
    double lastQueryFftDifference(std::size_t lag) const noexcept { return curve_.lastQueryFftDifference(lag); }
    std::uint32_t lastQueryFlags(std::size_t lag) const noexcept { return curve_.lastQueryFlags(lag); }
    // Intentionally no differenceAtLag(): its existing CURRENT per-push meaning
    // is not provided by a cached FFT query and is not used by the inspected
    // AdaptiveVoiceTracker. No selector/policy is added to the consumer here.
private:
    static double nan() noexcept { return std::numeric_limits<double>::quiet_NaN(); }
    static double roundedSquare(double value) noexcept { volatile double rounded = value * value; return rounded; }
    FftYinOptions options_;
    CausalFftDifferenceCurve<MaxFft, MaxHistory, MaxComputedLag, Accumulator> curve_{};
    RollingYinConfig config_{}; RollingYinResult result_{}; FftYinTrackerDiagnostics diagnostics_{};
    Accumulator energy_{};
    std::array<double, MaxHistory> energyHistory_{};
    std::array<double, MaxComputedLag + 1> normalized_{}, differences_{};
    std::size_t minimumLag_ = 0, maximumLag_ = 0, energyWrite_ = 0, energyCount_ = 0, nonzeroEnergy_ = 0;
    bool prepared_ = false;
};
} // namespace dsp_lab::runtime::experimental

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

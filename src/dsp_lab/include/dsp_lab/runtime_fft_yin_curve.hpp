// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_paired_real_fft.hpp>
#include <dsp_lab/runtime_compensated_sum.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
#error "Experimental compensated FFT differences require ordinary finite/FP semantics"
#endif

namespace dsp_lab::runtime::experimental {
// Explicit experimental API. Raw difference curves only: no CMNDF,
// threshold/trough selection, voicing, frequency, confirmation or audio output.
enum class FftYinCentering { none, newestSample };
enum class FftYinPairDeclineAction { independentTransforms, declineCurve };
enum class FftYinLiteralPolicy { none, suspiciousLags, allLagsOnAmbiguity };
enum class FftYinCurveStatus {
    notPrepared, awaitingHistory, approximate, literalRepaired, constantExact,
    ambiguous, pairedDomainDeclined, transformFailed, literalBudgetDeclined,
    invalidInput
};
enum FftYinLagFlag : std::uint32_t {
    fftYinNoFlag = 0, fftYinNonfinite = 1, fftYinNegative = 2, fftYinNearZeroDiagnostic = 4,
    fftYinInvalidEnergy = 8, fftYinLiteralResolved = 16, fftYinLiteralFailed = 32
};

// Classifies and preserves a raw value; never clamps or edits it. Exported
// here only to make fftYinNegative/fftYinNonfinite/small-positive guard controls explicit.
inline std::uint32_t fftYinDiagnosticLagFlags(double raw, double energy, double scale,
        double imaginary, double absoluteGuard, double relativeGuard) noexcept {
    std::uint32_t flags = fftYinNoFlag;
    if (!std::isfinite(raw) || !std::isfinite(imaginary)) flags |= fftYinNonfinite;
    if (!std::isfinite(energy) || energy < 0. || !std::isfinite(scale) || scale < 0.) flags |= fftYinInvalidEnergy;
    if (raw < 0.) flags |= fftYinNegative;
    if (std::isfinite(raw) && std::abs(raw) <= absoluteGuard + relativeGuard * scale) flags |= fftYinNearZeroDiagnostic;
    return flags;
}

struct FftYinCurveConfig {
    std::size_t window = 0, lastLag = 0, fftSize = 0, queryCadence = 0;
    double inputMagnitudeBound = 0.;
    FftYinCentering centering = FftYinCentering::none;
    double pairedMagnitudeRatio = 1.;
    FftYinPairDeclineAction pairDecline = FftYinPairDeclineAction::declineCurve;
    FftYinLiteralPolicy literalPolicy = FftYinLiteralPolicy::none;
    std::uint64_t literalPairBudget = 0;
    // Diagnostic screens ONLY. Neither is a certified FFT error bound or a
    // consumer audio threshold. Their values must be frozen before execution.
    double nearZeroAbsolute = 0., nearZeroRelativeEnergy = 0.;
};

struct FftYinCurveWork {
    std::uint64_t copiedSamples = 0, squareEvaluations = 0, energyWalkAdds = 0;
    std::uint64_t pairedAttempts = 0, pairedSuccesses = 0;
    std::uint64_t independentForwards = 0, inverseTransforms = 0, spectralProducts = 0;
    std::uint64_t literalLags = 0, literalPairs = 0, literalBudgetDeclines = 0;
};

struct FftYinCurveQuery {
    std::uint64_t sample = 0;
    bool computed = false, numericallyAvailable = false, constantHistory = false;
    // Always false in this prototype: availability is not an error certificate,
    // selector qualification, consumer admission or callback qualification.
    bool approximationErrorCertified = false;
    double center = 0., originalWindowEnergy = 0., originalWindowRms = 0.;
    double centeredWindowEnergy = 0., maximumImaginaryResidual = 0.;
    std::size_t suspiciousLags = 0, unresolvedLags = 0, rawNegativeLags = 0;
    FftYinCurveWork work{};
};

struct FftYinCurveObservation {
    FftYinCurveStatus status = FftYinCurveStatus::notPrepared;
    bool updated = false, historyReady = false, rejectedInput = false;
    std::uint64_t samplesSeen = 0;
    FftYinCurveQuery query{}; // Last query only, including on intervening pushes.
};

// Accumulator is explicit: noexcept clear(), add(double), value()->double.
// It must own no processing-time allocation and obey the declared FP policy.
// All storage is inline. Construct/prepare the potentially large owner outside
// processing; serialize push/reset/query. prepare() performs FFT setup only.
template<std::size_t MaxFft, std::size_t MaxHistory, std::size_t MaxLag,
         class Accumulator = DoubleNeumaierSum>
class CausalFftDifferenceCurve {
    static_assert(MaxHistory >= 3 && MaxHistory <= MaxFft && MaxLag < MaxHistory,
                  "Invalid bounded difference-curve capacities");
    static_assert(noexcept(std::declval<Accumulator&>().clear()) &&
                  noexcept(std::declval<Accumulator&>().add(0.)) &&
                  noexcept(std::declval<const Accumulator&>().value()),
                  "Accumulator operations must be noexcept");
    using Complex = std::complex<double>;
    using Plan = PreparedRadix2FFT<MaxFft, double>;
    using Paired = PairedRealFFT<MaxFft, double>;
public:
    // Failure preserves the prior configuration/history/curve. lastLag includes
    // interpolation support, not merely the final searched pitch lag.
    static bool configurationSupported(const FftYinCurveConfig& config) noexcept {
        if (config.window < 2 || config.window > MaxHistory || config.lastLag < 1 ||
            config.lastLag > MaxLag || config.lastLag > MaxHistory - config.window ||
            config.fftSize < config.window + config.lastLag || config.fftSize > MaxFft ||
            config.fftSize < 2 || (config.fftSize & (config.fftSize - 1)) != 0 ||
            config.queryCadence == 0 || !std::isfinite(config.inputMagnitudeBound) ||
            config.inputMagnitudeBound <= 0. ||
            config.inputMagnitudeBound > std::sqrt(std::numeric_limits<double>::max()) /
                (16. * double(config.fftSize)) / std::sqrt(double(config.fftSize)) ||
            !std::isfinite(config.pairedMagnitudeRatio) || config.pairedMagnitudeRatio < 1. ||
            !std::isfinite(config.nearZeroAbsolute) || config.nearZeroAbsolute < 0. ||
            !std::isfinite(config.nearZeroRelativeEnergy) || config.nearZeroRelativeEnergy < 0. ||
            config.nearZeroRelativeEnergy > 1. ||
            (config.centering != FftYinCentering::none && config.centering != FftYinCentering::newestSample) ||
            (config.pairDecline != FftYinPairDeclineAction::independentTransforms && config.pairDecline != FftYinPairDeclineAction::declineCurve) ||
            (config.literalPolicy != FftYinLiteralPolicy::none && config.literalPolicy != FftYinLiteralPolicy::suspiciousLags &&
             config.literalPolicy != FftYinLiteralPolicy::allLagsOnAmbiguity)) return false;
        return true;
    }

    bool prepare(const FftYinCurveConfig& config) noexcept {
        if (!configurationSupported(config)) return false;
        if (!plan_.prepare(config.fftSize)) return false;
        config_ = config; required_ = config.window + config.lastLag; prepared_ = true;
        reset(); return true;
    }

    // Keep preparation and tables. Unwritten/old history is inaccessible until
    // required_ actual new samples arrive. There is no fabricated preroll.
    void reset() noexcept {
        write_ = count_ = sinceQuery_ = 0;
        observation_ = {};
        observation_.status = prepared_ ? FftYinCurveStatus::awaitingHistory : FftYinCurveStatus::notPrepared;
    }

    const FftYinCurveObservation& push(double sample) noexcept {
        observation_.updated = observation_.rejectedInput = false;
        if (!prepared_) return observation_;
        if (!std::isfinite(sample) || std::abs(sample) > config_.inputMagnitudeBound) {
            reset(); observation_.rejectedInput = true;
            observation_.status = FftYinCurveStatus::invalidInput; return observation_;
        }
        const bool wasReady = observation_.historyReady;
        history_[write_] = sample;
        if (++write_ == required_) write_ = 0;
        if (count_ < required_) ++count_;
        if (observation_.samplesSeen != std::numeric_limits<std::uint64_t>::max()) ++observation_.samplesSeen;
        observation_.historyReady = count_ == required_;
        if (!observation_.historyReady) observation_.status = FftYinCurveStatus::awaitingHistory;
        if (observation_.historyReady && (!wasReady || ++sinceQuery_ >= config_.queryCadence)) {
            sinceQuery_ = 0; query();
        }
        return observation_;
    }

    bool prepared() const noexcept { return prepared_; }
    std::size_t requiredHistorySamples() const noexcept { return required_; }
    const FftYinCurveConfig& config() const noexcept { return config_; }
    const FftYinCurveObservation& observation() const noexcept { return observation_; }
    // These access the LAST QUERY, never a claimed current per-sample curve.
    // Failed queries do not expose an older curve under the newer timestamp.
    double lastQueryDifference(std::size_t lag) const noexcept {
        return observation_.query.computed && lag <= config_.lastLag ? effective_[lag] : nan();
    }
    double lastQueryFftDifference(std::size_t lag) const noexcept {
        return observation_.query.computed && lag <= config_.lastLag ? fftDifference_[lag] : nan();
    }
    std::uint32_t lastQueryFlags(std::size_t lag) const noexcept {
        return observation_.query.computed && lag <= config_.lastLag ? flags_[lag] : fftYinNoFlag;
    }
private:
    static double nan() noexcept { return std::numeric_limits<double>::quiet_NaN(); }
    static double square(double value) noexcept {
        volatile double rounded = value * value; // Explicit binary64 rounding.
        return rounded;
    }
    double age(std::size_t value) const noexcept {
        return value < write_ ? history_[write_ - 1 - value]
                             : history_[required_ - 1 - (value - write_)];
    }
    double literal(std::size_t lag) noexcept {
        Accumulator sum; sum.clear();
        for (std::size_t j = 0; j < config_.window; ++j) {
            sum.add(square(snapshot_[j] - snapshot_[j + lag]));
            ++observation_.query.work.literalPairs;
            ++observation_.query.work.squareEvaluations;
        }
        ++observation_.query.work.literalLags;
        return sum.value();
    }
    void query() noexcept {
        observation_.updated = true;
        observation_.query = {}; auto& q = observation_.query;
        q.sample = observation_.samplesSeen;
        q.center = config_.centering == FftYinCentering::newestSample ? age(0) : 0.;
        Accumulator original, shifted; original.clear(); shifted.clear();
        q.constantHistory = true;
        for (std::size_t j = 0; j < required_; ++j) {
            snapshot_[j] = age(j); ++q.work.copiedSamples;
            if (j && snapshot_[j] != snapshot_[0]) q.constantHistory = false;
            const double value = snapshot_[j] - q.center;
            recent_[j] = {j < config_.window ? value : 0., 0.};
            complete_[j] = {value, 0.};
            if (j < config_.window) {
                original.add(square(snapshot_[j])); shifted.add(square(value));
                q.work.squareEvaluations += 2;
            }
        }
        for (std::size_t j = required_; j < config_.fftSize; ++j) recent_[j] = complete_[j] = {};
        q.originalWindowEnergy = original.value();
        q.centeredWindowEnergy = shifted.value();
        if (!std::isfinite(q.originalWindowEnergy) || q.originalWindowEnergy < 0. ||
            !std::isfinite(q.centeredWindowEnergy) || q.centeredWindowEnergy < 0.) {
            observation_.status = FftYinCurveStatus::ambiguous; return;
        }
        q.originalWindowRms = std::sqrt(q.originalWindowEnergy / double(config_.window));
        if (q.constantHistory) {
            // Exact equality over ALL H samples implies every rounded delta²=0.
            // This is not an RMS threshold, fftYinNegative clamp, or DC blocker.
            for (std::size_t lag = 0; lag <= config_.lastLag; ++lag) {
                effective_[lag] = fftDifference_[lag] = 0.; flags_[lag] = fftYinNoFlag;
            }
            q.computed = q.numericallyAvailable = true;
            observation_.status = FftYinCurveStatus::constantExact; return;
        }
        ++q.work.pairedAttempts;
        if (Paired::forward(plan_, recent_.data(), complete_.data(), MaxFft,
                            recent_.data(), complete_.data(), work_.data(), MaxFft,
                            config_.fftSize, config_.pairedMagnitudeRatio)) {
            ++q.work.pairedSuccesses;
        } else {
            if (config_.pairDecline == FftYinPairDeclineAction::declineCurve) {
                observation_.status = FftYinCurveStatus::pairedDomainDeclined; return;
            }
            // Paired false preserves outputs, so the original prepared real
            // inputs remain intact. Reuse the SAME plan/length/normalization.
            ++q.work.independentForwards;
            if (!plan_.forward(recent_)) { observation_.status = FftYinCurveStatus::transformFailed; return; }
            ++q.work.independentForwards;
            if (!plan_.forward(complete_)) { observation_.status = FftYinCurveStatus::transformFailed; return; }
        }
        for (std::size_t k = 0; k < config_.fftSize; ++k) {
            recent_[k] = std::conj(recent_[k]) * complete_[k]; ++q.work.spectralProducts;
        }
        ++q.work.inverseTransforms;
        if (!plan_.inverse(recent_)) { observation_.status = FftYinCurveStatus::transformFailed; return; }
        effective_[0] = fftDifference_[0] = 0.; flags_[0] = fftYinNoFlag; // d0 is identically zero.
        for (std::size_t lag = 0; lag <= config_.lastLag; ++lag) {
            const double energy = shifted.value(), correlation = recent_[lag].real();
            const double raw = (q.centeredWindowEnergy + energy) - 2. * correlation;
            if (lag) {
                fftDifference_[lag] = effective_[lag] = raw;
                const double scale = std::abs(q.centeredWindowEnergy) + std::abs(energy) + 2. * std::abs(correlation);
                flags_[lag] = fftYinDiagnosticLagFlags(raw, energy, scale, recent_[lag].imag(),
                    config_.nearZeroAbsolute, config_.nearZeroRelativeEnergy);
                if (raw < 0.) ++q.rawNegativeLags;
                if (flags_[lag]) ++q.suspiciousLags;
            }
            q.maximumImaginaryResidual = std::max(q.maximumImaginaryResidual, std::abs(recent_[lag].imag()));
            if (lag < config_.lastLag) {
                shifted.add(-square(snapshot_[lag] - q.center));
                shifted.add(square(snapshot_[lag + config_.window] - q.center));
                q.work.squareEvaluations += 2; q.work.energyWalkAdds += 2;
            }
        }
        q.computed = true; q.unresolvedLags = q.suspiciousLags;
        const bool repair = q.suspiciousLags && config_.literalPolicy != FftYinLiteralPolicy::none;
        const std::size_t wanted = config_.literalPolicy == FftYinLiteralPolicy::allLagsOnAmbiguity
            ? config_.lastLag : q.suspiciousLags;
        if (repair && wanted > config_.literalPairBudget / config_.window) {
            ++q.work.literalBudgetDeclines;
            observation_.status = FftYinCurveStatus::literalBudgetDeclined; return;
        }
        if (repair) {
            q.unresolvedLags = 0;
            for (std::size_t lag = 1; lag <= config_.lastLag; ++lag) {
                if (config_.literalPolicy == FftYinLiteralPolicy::allLagsOnAmbiguity || flags_[lag]) {
                    const double value = literal(lag);
                    if (std::isfinite(value) && value >= 0.) {
                        effective_[lag] = value; flags_[lag] |= fftYinLiteralResolved;
                    } else { flags_[lag] |= fftYinLiteralFailed; ++q.unresolvedLags; }
                }
            }
        }
        q.numericallyAvailable = q.unresolvedLags == 0;
        observation_.status = !q.numericallyAvailable ? FftYinCurveStatus::ambiguous
            : repair ? FftYinCurveStatus::literalRepaired : FftYinCurveStatus::approximate;
    }

    Plan plan_{}; FftYinCurveConfig config_{}; FftYinCurveObservation observation_{};
    std::array<double, MaxHistory> history_{}, snapshot_{};
    std::array<double, MaxLag + 1> effective_{}, fftDifference_{};
    std::array<std::uint32_t, MaxLag + 1> flags_{};
    std::array<Complex, MaxFft> recent_{}, complete_{}, work_{};
    std::size_t required_ = 0, write_ = 0, count_ = 0, sinceQuery_ = 0;
    bool prepared_ = false;
};
} // namespace dsp_lab::runtime::experimental

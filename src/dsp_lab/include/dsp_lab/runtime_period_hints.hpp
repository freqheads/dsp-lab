// SPDX-License-Identifier: MIT
#ifndef DSP_LAB_RUNTIME_PERIOD_HINTS_HPP
#define DSP_LAB_RUNTIME_PERIOD_HINTS_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace dsp_lab { namespace runtime {

enum class CrossingPolarity { rising, falling };

struct CrossingPeriodConfig {
    double sampleRate = 48000.;
    double minHz = 65.;
    double maxHz = 1000.;
    double maxCrossingHz = 4000.;
    double center = 0.;
    double hysteresis = .01;
    CrossingPolarity polarity = CrossingPolarity::rising;
    std::size_t intervalHistory = 3;
    std::size_t requiredIntervals = 2;
    double relativeIntervalTolerance = .1;
    double periodBoundToleranceSamples = 1.e-3;
    std::size_t maxPeriodMultiple = 4;
    bool verifyWaveform = true;
    double comparisonPeriods = 1.;
    std::size_t minComparisonPairs = 16;
    std::size_t maxComparisonPairs = 1024;
    std::size_t maxHistorySamples = 16384;
};

struct CrossingPeriodCandidate {
    double periodSamples = 0.;
    double frequencyHz = 0.;
    std::size_t periodMultiple = 0;
    std::size_t supportingIntervals = 0;
    bool crossingSupported = false;
    double crossingConfidence = 0.;
    std::size_t requiredComparisonPairs = 0;
    std::size_t comparedPairs = 0;
    std::size_t requiredHistorySamples = 0;
    bool waveformReady = false;
    double normalizedDifference = std::numeric_limits<double>::quiet_NaN();
    double waveformConfidence = 0.;
};

struct CrossingPeriodResult {
    bool updated = false;
    bool crossingDetected = false;
    std::uint64_t samplesSeen = 0;
    // The crossing lies between zero-based samples endingSample-2 and endingSample-1.
    std::uint64_t crossingEndingSample = 0;
    double crossingFraction = 0.;
    double lastIntervalSamples = 0.;
    double meanIntervalSamples = 0.;
    double relativeIntervalSpread = 0.;
    std::size_t intervalCount = 0;
    std::size_t candidateCount = 0;
    std::array<CrossingPeriodCandidate, 8> candidates{};
};

// Caller-owned temporary verification storage. Capacity is in pair records.
// The storage is exclusive, writable and nonoverlapping for the whole call.
struct CrossingVerificationPair {
    double newest;
    double delayed;
};

struct CrossingVerificationScratch {
    CrossingVerificationPair* pairs = nullptr;
    std::size_t capacity = 0;
};

// Past-only evidence for repeated waveform crossings, not a fundamental detector.
// Include this opt-in header explicitly. Configuration and storage are instance-owned.
class CrossingPeriodHints {
public:
    CrossingPeriodHints() = default;
    CrossingPeriodHints(const CrossingPeriodHints&) = delete;
    CrossingPeriodHints& operator=(const CrossingPeriodHints&) = delete;
    CrossingPeriodHints(CrossingPeriodHints&&) = delete;
    CrossingPeriodHints& operator=(CrossingPeriodHints&&) = delete;

    void prepare(const CrossingPeriodConfig& config) {
        validate(config);
        const double longest = config.sampleRate / config.minHz;
        const double extent = std::ceil(longest) +
            (config.verifyWaveform ? static_cast<double>(config.maxComparisonPairs) : 0.);
        if (!std::isfinite(extent) || extent > static_cast<double>(config.maxHistorySamples) ||
            extent >= static_cast<double>(std::numeric_limits<std::size_t>::max()))
            throw std::length_error("CrossingPeriodHints history exceeds configured bound");
        const auto capacity = config.verifyWaveform ? static_cast<std::size_t>(extent) : 0;
        std::vector<double> next(capacity, 0.); // Failed allocation preserves previous state.
        ring_.swap(next);
        config_ = config;
        minimumPeriod_ = config.sampleRate / config.maxHz;
        maximumPeriod_ = longest;
        minimumCrossingPeriod_ = config.sampleRate / config.maxCrossingHz;
        expirySamples_ = static_cast<std::size_t>(std::ceil(longest)) + 1;
        safeMagnitude_ = std::sqrt(std::numeric_limits<double>::max()) / 16.;
        prepared_ = true;
        reset();
    }

    void reset() noexcept {
        std::fill(ring_.begin(), ring_.end(), 0.);
        intervals_.fill(0.);
        result_ = CrossingPeriodResult{};
        write_ = intervalWrite_ = intervalCount_ = 0;
        sinceCrossing_ = sinceConfirmation_ = pendingAge_ = 0;
        previous_ = previousFraction_ = pendingFraction_ = 0.;
        havePrevious_ = armed_ = pending_ = haveCrossing_ = false;
    }

    const CrossingPeriodResult& push(double sample) noexcept {
        return pushImpl(sample, {});
    }

    // No storage is retained. Null or capacity < configured maxComparisonPairs
    // uses the complete literal verifier, even if one candidate would fit.
    const CrossingPeriodResult& pushWithVerificationScratch(
        double sample, CrossingVerificationScratch scratch) noexcept {
        return pushImpl(sample, scratch);
    }

    bool prepared() const noexcept { return prepared_; }
    std::size_t historyCapacity() const noexcept { return ring_.size(); }
    const CrossingPeriodResult& result() const noexcept { return result_; }

private:
    const CrossingPeriodResult& pushImpl(double sample, CrossingVerificationScratch scratch) noexcept {
        if (!prepared_) return result_;
        const double centered = sample - config_.center;
        if (!std::isfinite(sample) || !std::isfinite(centered) ||
            std::fabs(sample) > safeMagnitude_ || std::fabs(centered) > safeMagnitude_) {
            reset();
            return result_;
        }
        result_.updated = result_.crossingDetected = false;
        if (result_.samplesSeen == std::numeric_limits<std::uint64_t>::max()) reset();
        ++result_.samplesSeen;
        if (!ring_.empty()) {
            ring_[write_] = centered;
            if (++write_ == ring_.size()) write_ = 0;
        }
        if (haveCrossing_) { ++sinceCrossing_; ++sinceConfirmation_; }
        if (pending_ && pendingAge_ < expirySamples_ + 1) ++pendingAge_;
        if (haveCrossing_ && sinceConfirmation_ > expirySamples_) {
            clearEvidence();
            haveCrossing_ = false;
            result_.updated = true;
        }
        const double value = config_.polarity == CrossingPolarity::rising ? centered : -centered;
        if (value <= -config_.hysteresis) {
            armed_ = true;
            pending_ = false;
        }
        if (havePrevious_ && armed_ && previous_ < 0. && value >= 0.) {
            const double a = -previous_, b = value;
            const double scale = std::max(a, b);
            pendingFraction_ = (a / scale) / (a / scale + b / scale);
            pendingAge_ = 0;
            pending_ = true;
        }
        if (armed_ && pending_ && value >= config_.hysteresis) {
            if (pendingAge_ <= expirySamples_) acceptCrossing(scratch);
            armed_ = pending_ = false;
        }
        previous_ = value;
        havePrevious_ = true;
        return result_;
    }

    static void validate(const CrossingPeriodConfig& c) {
        const auto finite = [](double x) { return std::isfinite(x); };
        if (!finite(c.sampleRate) || c.sampleRate <= 0. || !finite(c.minHz) ||
            !finite(c.maxHz) || c.minHz <= 0. || c.minHz >= c.maxHz ||
            c.maxHz > c.sampleRate / 2. || !finite(c.maxCrossingHz) ||
            c.maxCrossingHz < c.maxHz || c.maxCrossingHz > c.sampleRate / 2. ||
            !finite(c.center) || !finite(c.hysteresis) || c.hysteresis <= 0. ||
            (c.polarity != CrossingPolarity::rising && c.polarity != CrossingPolarity::falling) ||
            c.intervalHistory < 1 || c.intervalHistory > 64 || c.requiredIntervals < 1 ||
            c.requiredIntervals > c.intervalHistory || !finite(c.relativeIntervalTolerance) ||
            c.relativeIntervalTolerance <= 0. || c.relativeIntervalTolerance > 1. ||
            !finite(c.periodBoundToleranceSamples) || c.periodBoundToleranceSamples < 0. ||
            c.periodBoundToleranceSamples > 1. || c.maxPeriodMultiple < 1 ||
            c.maxPeriodMultiple > 8 || !finite(c.comparisonPeriods) ||
            c.comparisonPeriods <= 0. || c.comparisonPeriods > 64. ||
            c.minComparisonPairs < 2 || c.minComparisonPairs > c.maxComparisonPairs ||
            c.maxComparisonPairs > 4096 || c.maxHistorySamples < 4 ||
            c.maxHistorySamples > std::numeric_limits<std::size_t>::max() / 4)
            throw std::invalid_argument("Invalid CrossingPeriodHints configuration");
    }

    void clearEvidence() noexcept {
        intervalWrite_ = intervalCount_ = 0;
        result_.lastIntervalSamples = result_.meanIntervalSamples = result_.relativeIntervalSpread = 0.;
        result_.intervalCount = result_.candidateCount = 0;
        result_.candidates = {};
    }

    void acceptCrossing(CrossingVerificationScratch scratch) noexcept {
        result_.updated = result_.crossingDetected = true;
        result_.crossingEndingSample = result_.samplesSeen - pendingAge_;
        result_.crossingFraction = pendingFraction_;
        if (haveCrossing_) {
            const double interval = static_cast<double>(sinceCrossing_ - pendingAge_) +
                pendingFraction_ - previousFraction_;
            if (interval + config_.periodBoundToleranceSamples < minimumCrossingPeriod_ ||
                interval - config_.periodBoundToleranceSamples > maximumPeriod_) {
                clearEvidence();
            } else {
                intervals_[intervalWrite_] = interval;
                intervalWrite_ = (intervalWrite_ + 1) % config_.intervalHistory;
                intervalCount_ = std::min(intervalCount_ + 1, config_.intervalHistory);
                result_.lastIntervalSamples = interval;
                updateCandidates(scratch);
            }
        }
        previousFraction_ = pendingFraction_;
        sinceCrossing_ = pendingAge_;
        sinceConfirmation_ = 0;
        haveCrossing_ = true;
    }

    void updateCandidates(CrossingVerificationScratch scratch) noexcept {
        double mean = 0.;
        for (std::size_t i = 0; i < intervalCount_; ++i) mean += intervals_[i] / intervalCount_;
        double spread = 0.;
        for (std::size_t i = 0; i < intervalCount_; ++i)
            spread = std::max(spread, std::fabs(intervals_[i] - mean) / mean);
        result_.meanIntervalSamples = mean;
        result_.relativeIntervalSpread = spread;
        result_.intervalCount = intervalCount_;
        result_.candidateCount = 0;
        result_.candidates = {};
        for (std::size_t multiple = 1; multiple <= config_.maxPeriodMultiple; ++multiple) {
            double period = mean * multiple;
            if (period + config_.periodBoundToleranceSamples < minimumPeriod_ ||
                period - config_.periodBoundToleranceSamples > maximumPeriod_) continue;
            period = std::clamp(period, minimumPeriod_, maximumPeriod_);
            auto& candidate = result_.candidates[result_.candidateCount++];
            candidate.periodSamples = period;
            candidate.frequencyHz = config_.sampleRate / period;
            candidate.periodMultiple = multiple;
            candidate.supportingIntervals = intervalCount_;
            candidate.crossingSupported = intervalCount_ >= config_.requiredIntervals &&
                spread <= config_.relativeIntervalTolerance;
            candidate.crossingConfidence = std::min(1., static_cast<double>(intervalCount_) /
                config_.requiredIntervals) * std::max(0., 1. - spread / config_.relativeIntervalTolerance);
            if (config_.verifyWaveform) {
                if (scratch.pairs != nullptr && scratch.capacity >= config_.maxComparisonPairs)
                    verifyCached(candidate, scratch);
                else
                    verify(candidate);
            }
        }
    }

    double atAge(std::size_t age) const noexcept {
        const std::size_t newest = write_ == 0 ? ring_.size() - 1 : write_ - 1;
        return ring_[age <= newest ? newest - age : ring_.size() - (age - newest)];
    }

    double delayed(std::size_t age, std::size_t lag, double fraction) const noexcept {
        const double a = atAge(age + lag);
        return fraction == 0. ? a : a + fraction * (atAge(age + lag + 1) - a);
    }

    void verify(CrossingPeriodCandidate& c) const noexcept {
        const double desired = std::ceil(c.periodSamples * config_.comparisonPeriods);
        const auto pairs = static_cast<std::size_t>(std::clamp(desired,
            static_cast<double>(config_.minComparisonPairs), static_cast<double>(config_.maxComparisonPairs)));
        const auto lag = static_cast<std::size_t>(std::floor(c.periodSamples));
        const double fraction = c.periodSamples - lag;
        c.requiredComparisonPairs = pairs;
        c.requiredHistorySamples = pairs + lag + (fraction > 0. ? 1 : 0);
        if (result_.samplesSeen < c.requiredHistorySamples) return;
        c.comparedPairs = pairs;
        // Scale before differences/squares; subtract a common mean so DC does not
        // falsely inflate periodic agreement. All accesses are already observed.
        double scale = 0.;
        for (std::size_t j = 0; j < pairs; ++j)
            scale = std::max(scale, std::max(std::fabs(atAge(j)), std::fabs(delayed(j, lag, fraction))));
        if (scale == 0.) return;
        double mean = 0.;
        for (std::size_t j = 0; j < pairs; ++j)
            mean += (atAge(j) / scale + delayed(j, lag, fraction) / scale) / (2. * pairs);
        double difference = 0., energy = 0.;
        for (std::size_t j = 0; j < pairs; ++j) {
            const double a = atAge(j) / scale - mean;
            const double b = delayed(j, lag, fraction) / scale - mean;
            difference += (a - b) * (a - b);
            energy += a * a + b * b;
        }
        if (energy <= 0. || !std::isfinite(energy) || !std::isfinite(difference)) return;
        c.normalizedDifference = std::clamp(difference / energy, 0., 2.);
        c.waveformConfidence = std::max(0., 1. - c.normalizedDifference);
        c.waveformReady = true;
    }

    void verifyCached(CrossingPeriodCandidate& c, CrossingVerificationScratch scratch) const noexcept {
#if defined(__GNUC__) && !defined(__clang__)
        // GCC's cached evaluation has not met the exact literal contract.
        // Use the established arithmetic without touching caller scratch.
        (void) scratch;
        verify(c);
#else
        const double desired = std::ceil(c.periodSamples * config_.comparisonPeriods);
        const auto pairs = static_cast<std::size_t>(std::clamp(desired,
            static_cast<double>(config_.minComparisonPairs), static_cast<double>(config_.maxComparisonPairs)));
        const auto lag = static_cast<std::size_t>(std::floor(c.periodSamples));
        const double fraction = c.periodSamples - lag;
        c.requiredComparisonPairs = pairs;
        c.requiredHistorySamples = pairs + lag + (fraction > 0. ? 1 : 0);
        if (result_.samplesSeen < c.requiredHistorySamples) return;
        c.comparedPairs = pairs;
        double scale = 0.;
        for (std::size_t j = 0; j < pairs; ++j) {
            auto& pair = scratch.pairs[j];
            pair.newest = atAge(j);
            pair.delayed = delayed(j, lag, fraction);
            scale = std::max(scale, std::max(std::fabs(pair.newest), std::fabs(pair.delayed)));
        }
        if (scale == 0.) return;
        double mean = 0.;
        for (std::size_t j = 0; j < pairs; ++j) {
            auto& pair = scratch.pairs[j];
            pair.newest = pair.newest / scale;
            pair.delayed = pair.delayed / scale;
            mean += (pair.newest + pair.delayed) / (2. * pairs);
        }
        double difference = 0., energy = 0.;
#if defined(__clang__)
        // Vectorizing this recurrence can split the product from its default
        // contracted accumulation. Retain the original scalar reduction tree
        // without changing the caller's contraction policy (including off).
#pragma clang loop vectorize(disable) interleave(disable)
#endif
        for (std::size_t j = 0; j < pairs; ++j) {
            const double a = scratch.pairs[j].newest - mean;
            const double b = scratch.pairs[j].delayed - mean;
            difference += (a - b) * (a - b);
            energy += a * a + b * b;
        }
        if (energy <= 0. || !std::isfinite(energy) || !std::isfinite(difference)) return;
        c.normalizedDifference = std::clamp(difference / energy, 0., 2.);
        c.waveformConfidence = std::max(0., 1. - c.normalizedDifference);
        c.waveformReady = true;
#endif
    }

    CrossingPeriodConfig config_{};
    std::vector<double> ring_;
    std::array<double, 64> intervals_{};
    CrossingPeriodResult result_{};
    double minimumPeriod_ = 0., maximumPeriod_ = 0., minimumCrossingPeriod_ = 0.;
    double safeMagnitude_ = 0., previous_ = 0., previousFraction_ = 0., pendingFraction_ = 0.;
    std::size_t write_ = 0, intervalWrite_ = 0, intervalCount_ = 0;
    std::size_t sinceCrossing_ = 0, sinceConfirmation_ = 0, pendingAge_ = 0, expirySamples_ = 0;
    bool prepared_ = false, havePrevious_ = false, armed_ = false, pending_ = false, haveCrossing_ = false;
};

}} // namespace dsp_lab::runtime
#endif

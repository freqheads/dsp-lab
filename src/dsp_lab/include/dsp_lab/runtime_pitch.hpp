// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

// Error-free transforms below require separately rounded operations, including
// when a caller requests fast contraction. Keep that policy local to this block.
#if !defined(__clang__) && !defined(__GNUC__)
#error "RollingYin currently requires Clang or GCC local FP contraction controls"
#endif

namespace dsp_lab::runtime {

// Detection settings, not an audio filter or a pitch/formant processing policy.
struct RollingYinConfig {
    double sampleRate = 48000.;
    double minHz = 65.;
    double maxHz = 1000.;
    std::size_t windowSamples = 256;
    double threshold = .15;
    double silenceRms = 1.e-6;
    std::size_t estimateCadence = 1;
};

struct RollingYinResult {
    bool ready = false;
    bool voiced = false;
    bool updated = false;
    double frequencyHz = 0.;
    double periodSamples = 0.;
    double confidence = 0.;
    double rms = 0.;
    std::uint64_t samplesSeen = 0;
    std::uint64_t estimateSample = 0;
};

// A causal analysis-only YIN variant with a fixed newest-first pair window:
// D_tau[n] = sum(j=0..W-1) (x[n-j] - x[n-j-tau])^2.
// Each push adds one newest pair and removes one oldest pair at every lag.
// There is no periodic full-window difference recomputation or audio output.
// Prepare allocates; push/reset/query allocate nothing and perform no host I/O.
// Serialize all operations on an instance. Compile without fast-math or
// reassociation: compensated arithmetic relies on the written expression order.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("fp-contract=off")
#endif
class RollingYin {
    struct Sum {
        double high = 0., low = 0.;
        void clear() noexcept { high = low = 0.; }
        void add(double value) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
            // Error-free TwoSum followed by renormalization with the low part.
            const double total = high + value;
            const double recovered = total - high;
            const double error = (high - (total - recovered)) + (value - recovered);
            const double tail = low + error;
            high = total + tail;
            const double recoveredTail = high - total;
            low = (total - (high - recoveredTail)) + (tail - recoveredTail);
        }
        double value() const noexcept { return high + low; }
    };

  public:
    RollingYin() = default;
    RollingYin(const RollingYin&) = delete;
    RollingYin& operator=(const RollingYin&) = delete;
    // Transfer the complete owned state; leave the source safely unprepared.
    // Assignment can release old destination storage: move outside processing.
    RollingYin(RollingYin&& other) noexcept { swapState(other); }
    RollingYin& operator=(RollingYin&& other) noexcept {
        if (this != &other) {
            RollingYin moved(std::move(other));
            swapState(moved);
        }
        return *this;
    }

    // Validates and allocates before replacing the old configuration/state.
    // Invalid arguments, length errors and allocation failures leave it intact.
    void prepare(const RollingYinConfig& config) {
        if (!std::isfinite(config.sampleRate) || !(config.sampleRate > 0.) ||
            !std::isfinite(config.minHz) || !(config.minHz > 0.) ||
            !std::isfinite(config.maxHz) || !(config.maxHz > config.minHz) ||
            config.maxHz > config.sampleRate / 2. || config.windowSamples < 2 ||
            !std::isfinite(config.threshold) || !(config.threshold > 0.) ||
            !(config.threshold < 1.) || !std::isfinite(config.silenceRms) ||
            config.silenceRms < 0. || config.estimateCadence == 0)
            throw std::invalid_argument("RollingYin requires finite rate/range, W>=2, threshold in(0,1), nonnegative silence RMS and cadence>=1");

        const long double first = std::ceil(static_cast<long double>(config.sampleRate) / config.maxHz);
        const long double last = std::floor(static_cast<long double>(config.sampleRate) / config.minHz);
        const auto sizeLimit = std::numeric_limits<std::size_t>::max();
        if (last < first)
            throw std::invalid_argument("RollingYin frequency range contains no integer lag");
        if (last > static_cast<long double>(sizeLimit - 2) ||
            config.windowSamples > sizeLimit - 2)
            throw std::length_error("RollingYin history size overflow");
        const auto maxLag = static_cast<std::size_t>(last);
        if (maxLag > sizeLimit - config.windowSamples - 2)
            throw std::length_error("RollingYin history size overflow");

        RollingYin next;
        next.config_ = config;
        next.minimumLag_ = static_cast<std::size_t>(first);
        next.maximumLag_ = maxLag;
        next.required_ = config.windowSamples + maxLag + 1;
        // One spare slot keeps the oldest removed pair readable after writing
        // the newest sample; no unwritten sample is ever part of a valid pair.
        next.history_.assign(next.required_ + 1, 0.);
        next.differences_.resize(maxLag + 2);
        next.nonzeroPairs_.assign(maxLag + 2, 0);
        next.normalized_.assign(maxLag + 2, quietNaN());
        // Bound squared terms, window sums and their cumulative normalization.
        next.maximumInput_ = std::sqrt(std::numeric_limits<double>::max() /
            (16. * static_cast<double>(config.windowSamples) * static_cast<double>(maxLag + 1)));
        next.prepared_ = true;
        *this = std::move(next);
    }

    // Preserve prepared storage/settings, discard every history and estimate.
    void reset() noexcept {
        std::fill(history_.begin(), history_.end(), 0.);
        for (auto& difference : differences_) difference.clear();
        std::fill(nonzeroPairs_.begin(), nonzeroPairs_.end(), 0);
        std::fill(normalized_.begin(), normalized_.end(), quietNaN());
        energy_.clear();
        nonzeroEnergy_ = write_ = count_ = sinceEstimate_ = 0;
        result_ = {};
    }

    // Returns the cached estimate plus this push's history/updated flags.
    // Before prepare, this is a no-op returning the default result. Nonfinite
    // or square-unsafe input resets the prepared tracker and is discarded.
    RollingYinResult push(double sample) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        result_.updated = false;
        if (!prepared_) return result_;
        if (!std::isfinite(sample) || std::abs(sample) > maximumInput_) {
            reset();
            return result_;
        }
        const bool wasReady = result_.ready;
        history_[write_] = sample;
        const auto window = config_.windowSamples;

        const double newestEnergy = roundedSquare(sample);
        energy_.add(newestEnergy);
        if (newestEnergy != 0.) ++nonzeroEnergy_;
        if (count_ >= window) {
            const double old = ago(window);
            const double oldestEnergy = roundedSquare(old);
            energy_.add(-oldestEnergy);
            if (oldestEnergy != 0.) --nonzeroEnergy_;
        }
        if (nonzeroEnergy_ == 0) energy_.clear();

        // Complete removal pairs form a prefix of all available newest pairs.
        // Keep each lag's rounded newest-add/oldest-remove order unchanged.
        const auto available = std::min(count_, maximumLag_ + 1);
        const auto removable = count_ >= window
            ? std::min(count_ - window, maximumLag_ + 1) : std::size_t(0);
        const double oldestSample = removable ? ago(window) : 0.;
        for (std::size_t lag = 1; lag <= removable; ++lag) {
            const double delta = sample - ago(lag);
            const double newest = roundedSquare(delta);
            differences_[lag].add(newest);
            if (newest != 0.) ++nonzeroPairs_[lag];
            const double oldDelta = oldestSample - ago(window + lag);
            const double oldest = roundedSquare(oldDelta);
            differences_[lag].add(-oldest);
            if (oldest != 0.) --nonzeroPairs_[lag];
            if (nonzeroPairs_[lag] == 0) differences_[lag].clear();
        }
        for (std::size_t lag = removable + 1; lag <= available; ++lag) {
            const double delta = sample - ago(lag);
            const double newest = roundedSquare(delta);
            differences_[lag].add(newest);
            if (newest != 0.) ++nonzeroPairs_[lag];
            if (nonzeroPairs_[lag] == 0) differences_[lag].clear();
        }
        // Larger lags have never received a pair since prepare/reset; their
        // cleared sums and counters already equal the original inactive path.

        if (++write_ == history_.size()) write_ = 0;
        if (count_ < history_.size()) ++count_;
        if (result_.samplesSeen != std::numeric_limits<std::uint64_t>::max())
            ++result_.samplesSeen;
        result_.ready = count_ >= required_;
        if (result_.ready && (!wasReady || ++sinceEstimate_ >= config_.estimateCadence)) {
            sinceEstimate_ = 0;
            estimate();
        }
        return result_;
    }

    const RollingYinResult& result() const noexcept { return result_; }
    bool prepared() const noexcept { return prepared_; }
    bool ready() const noexcept { return result_.ready; }
    std::size_t minimumLag() const noexcept { return minimumLag_; }
    std::size_t maximumLag() const noexcept { return maximumLag_; }
    std::size_t requiredHistorySamples() const noexcept { return required_; }

    // Current complete W-pair sum. Includes lag maxLag+1 for interpolation.
    // Invalid lag/unprepared/incomplete history returns NaN, without throwing.
    double differenceAtLag(std::size_t lag) const noexcept {
        if (!result_.ready || lag == 0 || lag > maximumLag_ + 1) return quietNaN();
        return differences_[lag].value();
    }
    // Last estimate's curve, possibly older than the current difference sums
    // when cadence>1. Index0 is conventionally1; maxLag+1 is available.
    double normalizedDifferenceAtLag(std::size_t lag) const noexcept {
        if (!result_.ready || result_.estimateSample == 0 || lag > maximumLag_ + 1)
            return quietNaN();
        return normalized_[lag];
    }

  private:
    void swapState(RollingYin& other) noexcept {
        using std::swap;
        swap(config_, other.config_);
        swap(result_, other.result_);
        history_.swap(other.history_);
        normalized_.swap(other.normalized_);
        differences_.swap(other.differences_);
        nonzeroPairs_.swap(other.nonzeroPairs_);
        swap(energy_, other.energy_);
        swap(minimumLag_, other.minimumLag_);
        swap(maximumLag_, other.maximumLag_);
        swap(required_, other.required_);
        swap(write_, other.write_);
        swap(count_, other.count_);
        swap(sinceEstimate_, other.sinceEstimate_);
        swap(nonzeroEnergy_, other.nonzeroEnergy_);
        swap(maximumInput_, other.maximumInput_);
        swap(prepared_, other.prepared_);
    }

    static double quietNaN() noexcept { return std::numeric_limits<double>::quiet_NaN(); }
    static double roundedSquare(double value) noexcept {
        // Explicit fast contraction can fuse an inlined squared term into
        // TwoSum despite local pragma requests. Materialize its double rounding
        // before either addition or removal; this local scalar is not shared.
        volatile double rounded = value * value;
        return rounded;
    }
    // Called only after the new input occupies write_, and only with age<=count_.
    double ago(std::size_t age) const noexcept {
        const auto index = write_ >= age ? write_ - age : history_.size() - (age - write_);
        return history_[index];
    }

    void estimate() noexcept {
        result_.updated = true;
        result_.estimateSample = result_.samplesSeen;
        result_.voiced = false;
        result_.frequencyHz = result_.periodSamples = result_.confidence = 0.;
        result_.rms = 0.;
        normalized_[0] = 1.;
        Sum cumulative;
        bool numerical = true;
        for (std::size_t lag = 1; lag <= maximumLag_ + 1; ++lag) {
            const double value = differences_[lag].value();
            if (!std::isfinite(value) || value < 0.) numerical = false;
            if (numerical) {
                cumulative.add(value);
                const double total = cumulative.value();
                normalized_[lag] = total > 0. ? value * static_cast<double>(lag) / total : 1.;
                if (!std::isfinite(normalized_[lag])) numerical = false;
            }
            if (!numerical) normalized_[lag] = quietNaN();
        }
        const double energy = energy_.value();
        if (!numerical || !std::isfinite(energy) || energy < 0.) {
            std::fill(normalized_.begin(), normalized_.end(), quietNaN());
            return; // Conservative rejection, never clamp negative evidence.
        }
        result_.rms = std::sqrt(energy / static_cast<double>(config_.windowSamples));
        if (result_.rms <= config_.silenceRms) return;
        for (std::size_t lag = minimumLag_; lag <= maximumLag_; ++lag) {
            if (!(normalized_[lag] < config_.threshold)) continue;
            while (lag < maximumLag_ && normalized_[lag + 1] < normalized_[lag]) ++lag;
            const double a = normalized_[lag - 1], b = normalized_[lag], c = normalized_[lag + 1];
            const double denominator = a - 2. * b + c;
            double displacement = 0.;
            if (denominator > 0.)
                displacement = std::clamp(.5 * (a - c) / denominator, -.5, .5);
            const double period = std::clamp(static_cast<double>(lag) + displacement,
                config_.sampleRate / config_.maxHz, config_.sampleRate / config_.minHz);
            result_.periodSamples = period;
            result_.frequencyHz = config_.sampleRate / period;
            result_.confidence = std::clamp(1. - b, 0., 1.);
            result_.voiced = true;
            return;
        }
    }

    RollingYinConfig config_{};
    RollingYinResult result_{};
    std::vector<double> history_, normalized_;
    std::vector<Sum> differences_;
    std::vector<std::size_t> nonzeroPairs_;
    Sum energy_;
    std::size_t minimumLag_ = 0, maximumLag_ = 0, required_ = 0;
    std::size_t write_ = 0, count_ = 0, sinceEstimate_ = 0, nonzeroEnergy_ = 0;
    double maximumInput_ = 0.;
    bool prepared_ = false;
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif

} // namespace dsp_lab::runtime

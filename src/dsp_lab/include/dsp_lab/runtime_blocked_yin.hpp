// Optional experimental backend; complete-consumer qualification is separate.
// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_pitch.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace dsp_lab::runtime::experimental {

// The aligned policy deliberately changes estimate publication clocks, not
// history or the newest-W-pair statistic. It adds no audio-output queue.
enum class BlockedYinEstimateGrid {
    sampleCadence, nextBlockBoundary, nominalCadenceAtBlockBoundary
};

// Same newest-W-pair statistic and clocks, deliberately different summation.
// No old RollingYinBackend encoding, exact-arithmetic or SIMD trait is reused.
// W must be divisible by8; current caller W is a multiple of32 at every rate.
// Prepare allocates transactionally; all other operations are serialized.
class BlockedRollingYin8 {
    struct Sum {
        double high = 0., low = 0.;
        void add(double value) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
            const double total = high + value;
            low += std::abs(high) >= std::abs(value)
                ? (high - total) + value : (value - total) + high;
            high = total;
        }
        double value() const noexcept { return high + low; }
    };
public:
    static constexpr std::size_t blockSize = 8;
    static constexpr bool preservesAccumulatorSequence = false;
    static constexpr unsigned compiledLaneCount() noexcept {
#if defined(__aarch64__)
        return 4;
#else
        return 1;
#endif
    }
    BlockedRollingYin8() = default;
    BlockedRollingYin8(const BlockedRollingYin8&) = delete;
    BlockedRollingYin8& operator=(const BlockedRollingYin8&) = delete;
    BlockedRollingYin8(BlockedRollingYin8&& other) noexcept { swap(other); }
    BlockedRollingYin8& operator=(BlockedRollingYin8&& other) noexcept {
        if (this != &other) { BlockedRollingYin8 empty; empty.swap(other); swap(empty); }
        return *this;
    }
    void prepare(const RollingYinConfig& config) {
        prepareWithEstimateGrid(config, BlockedYinEstimateGrid::sampleCadence);
    }
    void prepareWithEstimateGrid(const RollingYinConfig& config, BlockedYinEstimateGrid grid) {
        if (!std::isfinite(config.sampleRate) || !(config.sampleRate > 0.) ||
            !std::isfinite(config.minHz) || !(config.minHz > 0.) ||
            !std::isfinite(config.maxHz) || !(config.maxHz > config.minHz) ||
            config.maxHz > config.sampleRate / 2. || config.windowSamples < 8 ||
            config.windowSamples % blockSize || !std::isfinite(config.threshold) ||
            !(config.threshold > 0. && config.threshold < 1.) ||
            !std::isfinite(config.silenceRms) || config.silenceRms < 0. || !config.estimateCadence ||
            (grid != BlockedYinEstimateGrid::sampleCadence &&
             grid != BlockedYinEstimateGrid::nextBlockBoundary &&
             grid != BlockedYinEstimateGrid::nominalCadenceAtBlockBoundary))
            throw std::invalid_argument("BlockedRollingYin8 requires finite YIN config and W divisible by8");
        const long double first = std::ceil(static_cast<long double>(config.sampleRate) / config.maxHz);
        const long double last = std::floor(static_cast<long double>(config.sampleRate) / config.minHz);
        const auto limit = std::numeric_limits<std::size_t>::max();
        if (last < first || last > static_cast<long double>(limit - blockSize - 3) ||
            config.windowSamples > limit - blockSize - 3 ||
            static_cast<std::size_t>(last) > limit - config.windowSamples - blockSize - 2)
            throw std::length_error("BlockedRollingYin8 history/lag range overflow");
        BlockedRollingYin8 next;
        next.config_ = config; next.grid_ = grid; next.first_ = static_cast<std::size_t>(first);
        next.last_ = static_cast<std::size_t>(last);
        next.required_ = config.windowSamples + next.last_ + 1;
        next.history_.assign(next.required_ + 1 + blockSize, 0.);
        next.high_.assign(next.last_ + 2, 0.); next.low_ = next.high_;
        next.nonzeroBlocks_.assign(next.last_ + 2, 0);
        next.normalized_.assign(next.last_ + 2, nan());
        next.maximumInput_ = std::sqrt(std::numeric_limits<double>::max() /
            (16. * double(config.windowSamples) * double(next.last_ + 1)));
        next.prepared_ = true;
        swap(next);
    }
    void reset() noexcept {
        std::fill(history_.begin(), history_.end(), 0.);
        std::fill(high_.begin(), high_.end(), 0.);
        std::fill(low_.begin(), low_.end(), 0.);
        std::fill(nonzeroBlocks_.begin(), nonzeroBlocks_.end(), 0);
        std::fill(normalized_.begin(), normalized_.end(), nan());
        result_ = {}; energy_ = {}; nonzeroEnergy_ = 0;
        write_ = count_ = phase_ = sinceEstimate_ = nonzeroHistory_ = 0;
        estimateDue_ = false;
    }
    RollingYinResult push(double sample) noexcept {
        result_.updated = false;
        if (!prepared_) return result_;
        if (!std::isfinite(sample) || std::abs(sample) > maximumInput_) { reset(); return result_; }
        const bool wasReady = result_.ready;
        const bool historyWasZero = nonzeroHistory_ == 0;
        if (history_[write_] != 0.) --nonzeroHistory_;
        history_[write_] = sample;
        if (sample != 0.) ++nonzeroHistory_;
        // Only exact zeros over the COMPLETE physical history qualify. The
        // energy window alone omits older lag/partial-block support, and a
        // squared sample can underflow while the sample itself is nonzero.
        if (!nonzeroHistory_ && !historyWasZero) {
            std::fill(high_.begin(), high_.end(), 0.);
            std::fill(low_.begin(), low_.end(), 0.);
            std::fill(nonzeroBlocks_.begin(), nonzeroBlocks_.end(), 0);
        }
        if (++write_ == history_.size()) write_ = 0;
        if (count_ < history_.size()) ++count_;
        const double newest = square(sample);
        energy_.add(newest); if (newest != 0.) ++nonzeroEnergy_;
        if (count_ > config_.windowSamples) {
            const double oldest = square(ago(config_.windowSamples));
            energy_.add(-oldest); if (oldest != 0.) --nonzeroEnergy_;
        }
        if (!nonzeroEnergy_) energy_ = {};
        // Fixed sample-grid blocks: query and callback boundaries never move it.
        if (++phase_ == blockSize) {
            phase_ = 0;
            if (nonzeroHistory_) commitBlock();
        }
        if (result_.samplesSeen != std::numeric_limits<std::uint64_t>::max()) ++result_.samplesSeen;
        result_.ready = count_ >= required_;
        if (grid_ == BlockedYinEstimateGrid::sampleCadence) {
            if (result_.ready && (!wasReady || ++sinceEstimate_ >= config_.estimateCadence)) {
                sinceEstimate_ = 0; estimate();
            }
        } else if (grid_ == BlockedYinEstimateGrid::nextBlockBoundary && result_.ready) {
            // Saturation preserves the due request even at SIZE_MAX cadence.
            if (sinceEstimate_ < config_.estimateCadence) ++sinceEstimate_;
            if (!phase_ && (!result_.estimateSample || sinceEstimate_ >= config_.estimateCadence)) {
                sinceEstimate_ = 0; estimate();
            }
        } else if (grid_ == BlockedYinEstimateGrid::nominalCadenceAtBlockBoundary && result_.ready) {
            if (!wasReady || ++sinceEstimate_ >= config_.estimateCadence) {
                sinceEstimate_ = 0;
                estimateDue_ = true;
            }
            if (!phase_ && estimateDue_) {
                estimateDue_ = false;
                estimate();
            }
        }
        return result_;
    }
    const RollingYinResult& result() const noexcept { return result_; }
    bool prepared() const noexcept { return prepared_; }
    bool ready() const noexcept { return result_.ready; }
    std::size_t minimumLag() const noexcept { return first_; }
    std::size_t maximumLag() const noexcept { return last_; }
    std::size_t requiredHistorySamples() const noexcept { return required_; }
    std::size_t blockPhase() const noexcept { return phase_; }
    BlockedYinEstimateGrid estimateGrid() const noexcept { return grid_; }
    double differenceAtLag(std::size_t lag) const noexcept {
        if (!prepared_ || !result_.ready || lag < 1 || lag > last_ + 1 || count_ < config_.windowSamples + lag) return nan();
        Sum sum{high_[lag], low_[lag]};
        auto nonzero = nonzeroBlocks_[lag];
        if (phase_) {
            // Aligned total ends phase samples ago. Remove its WHOLE oldest
            // rounded block before rebuilding surviving tail + new head.
            // Subtracting only old partial terms could expose lost tiny terms.
            const auto start = phase_ + config_.windowSamples - blockSize;
            const double oldBlock = positive(lag, start, blockSize);
            sum.add(-oldBlock); if (oldBlock != 0.) --nonzero;
            if (!nonzero) sum = {};
            const double tail = positive(lag, start, blockSize - phase_);
            const double head = positive(lag, 0, phase_);
            sum.add(tail); sum.add(head);
            if (tail != 0.) ++nonzero;
            if (head != 0.) ++nonzero;
        }
        return nonzero ? sum.value() : 0.;
    }
    double normalizedDifferenceAtLag(std::size_t lag) const noexcept {
        if (!result_.ready || !result_.estimateSample || lag > last_ + 1) return nan();
        return normalized_[lag];
    }
private:
    static double nan() noexcept { return std::numeric_limits<double>::quiet_NaN(); }
    static double square(double value) noexcept {
        volatile double rounded = value * value;
        return rounded;
    }
    std::size_t index(std::size_t age) const noexcept {
        const auto newest = write_ ? write_ - 1 : history_.size() - 1;
        return newest >= age ? newest - age : history_.size() - (age - newest);
    }
    double ago(std::size_t age) const noexcept { return history_[index(age)]; }
    double positive(std::size_t lag, std::size_t age, std::size_t length) const noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        double total = 0.;
        for (std::size_t offset = length; offset != 0; --offset) {
            const auto current = age + offset - 1;
            if (current + lag >= count_) continue; // Never invent startup samples.
            total += square(ago(current) - ago(current + lag));
        }
        return total;
    }
    void commitScalar(std::size_t lag) noexcept {
        const double added = positive(lag, 0, blockSize);
        const double removed = positive(lag, config_.windowSamples, blockSize);
        Sum sum{high_[lag], low_[lag]};
        sum.add(added); if (added != 0.) ++nonzeroBlocks_[lag];
        sum.add(-removed); if (removed != 0.) --nonzeroBlocks_[lag];
        if (!nonzeroBlocks_[lag]) sum = {};
        high_[lag] = sum.high; low_[lag] = sum.low;
    }
#if defined(__aarch64__)
    float64x2_t reversePair(std::size_t age) const noexcept {
        const auto at = index(age);
        if (at) { const auto pair = vld1q_f64(history_.data() + at - 1); return vextq_f64(pair, pair, 1); }
        const double seam[2]{history_[0], history_.back()}; return vld1q_f64(seam);
    }
    static float64x2_t squarePair(float64x2_t value) noexcept {
        float64x2_t rounded;
        __asm__ volatile("fmul %0.2d, %1.2d, %1.2d" : "=w"(rounded) : "w"(value));
        return rounded;
    }
    static void compensated(float64x2_t& high, float64x2_t& low, float64x2_t value) noexcept {
        const auto total = vaddq_f64(high, value);
        const auto recovered = vsubq_f64(total, high);
        const auto error = vaddq_f64(vsubq_f64(high, vsubq_f64(total, recovered)), vsubq_f64(value, recovered));
        low = vaddq_f64(low, error); high = total;
    }
    void commitFour(std::size_t lag, bool remove) noexcept {
        auto added0 = vdupq_n_f64(0.), added1 = added0;
        auto removed0 = added0, removed1 = added0;
        for (std::size_t offset = blockSize; offset != 0; --offset) {
            const auto age = offset - 1;
            const auto sample = vdupq_n_f64(ago(age));
            added0 = vaddq_f64(added0, squarePair(vsubq_f64(sample, reversePair(age + lag))));
            added1 = vaddq_f64(added1, squarePair(vsubq_f64(sample, reversePair(age + lag + 2))));
            if (remove) {
                const auto oldAge = config_.windowSamples + age;
                const auto old = vdupq_n_f64(ago(oldAge));
                removed0 = vaddq_f64(removed0, squarePair(vsubq_f64(old, reversePair(oldAge + lag))));
                removed1 = vaddq_f64(removed1, squarePair(vsubq_f64(old, reversePair(oldAge + lag + 2))));
            }
        }
        const auto zero = vdupq_n_f64(0.);
        for (unsigned pair = 0; pair != 2; ++pair) {
            const auto at = lag + 2 * pair;
            const auto added = pair ? added1 : added0, removed = pair ? removed1 : removed0;
            auto high = vld1q_f64(high_.data() + at), low = vld1q_f64(low_.data() + at);
            auto count = vld1q_u64(nonzeroBlocks_.data() + at);
            compensated(high, low, added); compensated(high, low, vnegq_f64(removed));
            count = vsubq_u64(count, vcgtq_f64(added, zero));
            count = vaddq_u64(count, vcgtq_f64(removed, zero));
            const auto clear = vceqq_u64(count, vdupq_n_u64(0));
            vst1q_f64(high_.data() + at, vbslq_f64(clear, zero, high));
            vst1q_f64(low_.data() + at, vbslq_f64(clear, zero, low));
            vst1q_u64(nonzeroBlocks_.data() + at, count);
        }
    }
#endif
    void commitBlock() noexcept {
        const auto available = std::min(last_ + 1, count_ - 1);
        std::size_t lag = 1;
#if defined(__aarch64__)
        for (; lag + 3 <= available; lag += 4) {
            const bool fullAdd = count_ > blockSize - 1 + lag + 3;
            const bool fullRemove = count_ > config_.windowSamples + blockSize - 1 + lag + 3;
            const bool noRemove = count_ <= config_.windowSamples + lag;
            if (fullAdd && (fullRemove || noRemove)) commitFour(lag, fullRemove);
            else for (std::size_t tail = lag; tail != lag + 4; ++tail) commitScalar(tail);
        }
#endif
        for (; lag <= available; ++lag) commitScalar(lag);
    }
    void estimate() noexcept {
        result_.updated = true; result_.estimateSample = result_.samplesSeen;
        result_.voiced = false; result_.frequencyHz = result_.periodSamples = result_.confidence = result_.rms = 0.;
        if (!nonzeroHistory_) {
            std::fill(normalized_.begin(), normalized_.end(), 1.);
            return;
        }
        normalized_[0] = 1.; Sum cumulative; bool numerical = true;
        for (std::size_t lag = 1; lag <= last_ + 1; ++lag) {
            const double value = differenceAtLag(lag);
            if (!std::isfinite(value) || value < 0.) numerical = false;
            if (numerical) {
                cumulative.add(value);
                const double total = cumulative.value();
                normalized_[lag] = total > 0. ? value * double(lag) / total : 1.;
                if (!std::isfinite(normalized_[lag])) numerical = false;
            }
            if (!numerical) normalized_[lag] = nan();
        }
        const double energy = energy_.value();
        if (!numerical || !std::isfinite(energy) || energy < 0.) {
            std::fill(normalized_.begin(), normalized_.end(), nan()); return;
        }
        result_.rms = std::sqrt(energy / double(config_.windowSamples));
        if (result_.rms <= config_.silenceRms) return;
        for (std::size_t lag = first_; lag <= last_; ++lag) {
            if (!(normalized_[lag] < config_.threshold)) continue;
            while (lag < last_ && normalized_[lag + 1] < normalized_[lag]) ++lag;
            const double a = normalized_[lag - 1], b = normalized_[lag], c = normalized_[lag + 1];
            const double curvature = a - 2. * b + c;
            const double shift = curvature > 0. ? std::clamp(.5 * (a - c) / curvature, -.5, .5) : 0.;
            result_.periodSamples = std::clamp(double(lag) + shift, config_.sampleRate / config_.maxHz, config_.sampleRate / config_.minHz);
            result_.frequencyHz = config_.sampleRate / result_.periodSamples;
            result_.confidence = std::clamp(1. - b, 0., 1.); result_.voiced = true; return;
        }
    }
    void swap(BlockedRollingYin8& other) noexcept {
        using std::swap;
        swap(config_, other.config_); swap(grid_, other.grid_); swap(result_, other.result_); swap(energy_, other.energy_);
        history_.swap(other.history_); high_.swap(other.high_); low_.swap(other.low_);
        normalized_.swap(other.normalized_); nonzeroBlocks_.swap(other.nonzeroBlocks_);
        swap(first_, other.first_); swap(last_, other.last_); swap(required_, other.required_);
        swap(write_, other.write_); swap(count_, other.count_); swap(phase_, other.phase_);
        swap(sinceEstimate_, other.sinceEstimate_); swap(nonzeroEnergy_, other.nonzeroEnergy_);
        swap(nonzeroHistory_, other.nonzeroHistory_);
        swap(estimateDue_, other.estimateDue_);
        swap(maximumInput_, other.maximumInput_); swap(prepared_, other.prepared_);
    }
    RollingYinConfig config_{}; BlockedYinEstimateGrid grid_ = BlockedYinEstimateGrid::sampleCadence;
    RollingYinResult result_{}; Sum energy_;
    std::vector<double> history_, high_, low_, normalized_;
    std::vector<std::uint64_t> nonzeroBlocks_;
    std::size_t first_ = 0, last_ = 0, required_ = 0, write_ = 0, count_ = 0, phase_ = 0;
    std::size_t sinceEstimate_ = 0, nonzeroEnergy_ = 0, nonzeroHistory_ = 0;
    double maximumInput_ = 0.; bool prepared_ = false, estimateDue_ = false;
};
} // namespace dsp_lab::runtime::experimental

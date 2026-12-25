// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_pitch.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace dsp_lab::runtime {
// Append-only: scalar=0/neon4=1 retain their identities and defaults.
// TwoSum uses interleaved storage; SoA retains ordinary Neumaier arithmetic.
// The appended composition uses separate storage and the existing TwoSum pair.
// INTERLEAVE30_BEGIN backend
enum class RollingYinBackend { scalar, neon4, neon4TwoSum, neon4SoA, neon4SoATwoSum, neon4SoATwoSumInterleaved4 };
// INTERLEAVE30_END backend
enum class RollingYinLagStorage { interleaved, separate };
enum class RollingYinLagUpdate { eager, deferred8 };
// Explicit startup schedule. Public readiness, window, publication and history
// stay unchanged; deferred8 retains each lag's chronological arithmetic.
enum class RollingYinStartupLagUpdate { eager, deferred8 };
// INTERLEAVE30_BEGIN enum
// Optional instruction ordering only; serialPairs retains the original path.
enum class RollingYinReplayOrder { serialPairs, interleaved4 };
// INTERLEAVE30_END enum
// Explicit additive operation only. Ordinary push() retains strict rejection.
enum class RollingYinNegativeDifferencePolicy { none, literalWindowRecompute };
// Caller-owned, saturating operation counts. No state/member-layout addition.
struct RollingYinNegativeDifferenceStatistics {
    std::uint64_t lagRepairAttempts = 0;
    std::uint64_t lagRepairs = 0;
    std::uint64_t estimateRecomputations = 0;
    std::uint64_t rejectedCalls = 0;
    std::uint64_t pairEvaluations = 0;
    std::uint64_t budgetRejectedCalls = 0;
};
// Caller allocates/prepares storage OUTSIDE processing. Supply maxLag+1 entries
// to cover every possible negative lag; insufficient capacity rejects unchanged.
// Scratch must not overlap tracker/counters and must be exclusively owned.
struct RollingYinLiteralLagRepair {
    std::size_t lag = 0, nonzeroPairs = 0;
    double high = 0., low = 0.;
};
namespace detail {
// Empty eager specialization keeps pending state out of the eager object.
template<RollingYinLagUpdate> struct RollingYinPendingState {};
template<> struct RollingYinPendingState<RollingYinLagUpdate::deferred8> {
    std::size_t pending_ = 0;
};
} // namespace detail

// Optional Neumaier arithmetic and lag-lane backend. Deferred8 changes the
// timing of floating-point flags/traps per push (and during const replay), not
// the configured estimate/publication clock. Use a qualified masked-trap FP
// environment; this block never changes fenv, FTZ/DAZ or rounding mode.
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
template<RollingYinBackend Backend = RollingYinBackend::scalar,
         RollingYinLagUpdate LagUpdate = RollingYinLagUpdate::eager,
         RollingYinStartupLagUpdate StartupUpdate = RollingYinStartupLagUpdate::eager>
class NeumaierRollingYin : private detail::RollingYinPendingState<LagUpdate> {
    static_assert(Backend == RollingYinBackend::scalar || Backend == RollingYinBackend::neon4 ||
                  Backend == RollingYinBackend::neon4TwoSum || Backend == RollingYinBackend::neon4SoA ||
                  Backend == RollingYinBackend::neon4SoATwoSum || Backend == RollingYinBackend::neon4SoATwoSumInterleaved4,
                  "Unsupported RollingYin backend");
    static_assert(LagUpdate == RollingYinLagUpdate::eager ||
                  LagUpdate == RollingYinLagUpdate::deferred8,
                  "Unsupported RollingYin lag update policy");
    // TwoSum is qualified only for eager lag SIMD updates. Do not silently
    // combine it with the separate deferred replay schedule.
    static_assert(Backend != RollingYinBackend::neon4TwoSum ||
                  LagUpdate == RollingYinLagUpdate::eager,
                  "RollingYin neon4TwoSum requires the eager lag update policy");
    static constexpr bool separateLagStorage = Backend == RollingYinBackend::neon4SoA ||
                                               Backend == RollingYinBackend::neon4SoATwoSum ||
                                               Backend == RollingYinBackend::neon4SoATwoSumInterleaved4;
    static constexpr bool deferred = LagUpdate == RollingYinLagUpdate::deferred8;
    static_assert(StartupUpdate == RollingYinStartupLagUpdate::eager ||
                  StartupUpdate == RollingYinStartupLagUpdate::deferred8,
                  "Unsupported startup lag-update policy");
    static_assert(StartupUpdate == RollingYinStartupLagUpdate::eager || deferred,
                  "Deferred startup requires the deferred8 lag-update policy");
    static constexpr bool deferredStartup = StartupUpdate == RollingYinStartupLagUpdate::deferred8;
    // INTERLEAVE30_BEGIN policy_guard
    static constexpr RollingYinReplayOrder ReplayOrder =
        Backend == RollingYinBackend::neon4SoATwoSumInterleaved4
            ? RollingYinReplayOrder::interleaved4 : RollingYinReplayOrder::serialPairs;
    static_assert(ReplayOrder != RollingYinReplayOrder::interleaved4 ||
                  (Backend == RollingYinBackend::neon4SoATwoSumInterleaved4 && deferred && deferredStartup),
                  "Interleaved4 replay requires SoA TwoSum with both deferred8 schedules");
    // INTERLEAVE30_END policy_guard
    static constexpr std::size_t batchSize = 8;
    struct Sum {
        double high = 0., low = 0.;
        void clear() noexcept { high = low = 0.; }
        void add(double value) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
            // Neumaier compensation, deliberately no low renormalization.
            const double total = high + value;
            if (std::abs(high) >= std::abs(value))
                low += (high - total) + value;
            else
                low += (value - total) + high;
            high = total;
        }
        double value() const noexcept {
            return high + low;
        }
    };

    // Both SoA requests instantiate this storage. The ordinary two specializations
    // retain std::vector<Sum> itself, with no extra object state/allocation.
    // This proxy is for scalar boundary/fallback operations, never vector loads.
    struct SeparateLagSums {
        std::vector<double> high, low;
        struct Reference {
            double& high;
            double& low;
            operator Sum() const noexcept { return {high, low}; }
            Reference& operator=(const Sum& sum) noexcept {
                high = sum.high; low = sum.low;
                return *this;
            }
            void clear() noexcept { high = low = 0.; }
            void add(double value) noexcept {
                Sum local{high, low};
                local.add(value); // Original scalar compensation, without renormalization.
                high = local.high; low = local.low;
            }
            double value() const noexcept { return high + low; }
        };
        Reference operator[](std::size_t lag) noexcept { return {high[lag], low[lag]}; }
        Sum operator[](std::size_t lag) const noexcept { return {high[lag], low[lag]}; }
        void resize(std::size_t size) {
            // Used only on transactional prepare()'s temporary owner.
            high.resize(size); low.resize(size);
        }
        void clearValues() noexcept {
            std::fill(high.begin(), high.end(), 0.);
            std::fill(low.begin(), low.end(), 0.);
        }
        void swap(SeparateLagSums& other) noexcept {
            high.swap(other.high); low.swap(other.low);
        }
    };

#if defined(__aarch64__)
    static __attribute__((always_inline)) float64x2_t roundedSquarePair(float64x2_t value) noexcept {
        // Force FMUL to round before the independently rounded compensation.
        // This boundary also holds with caller -ffp-contract=fast.
        float64x2_t rounded;
        __asm__ volatile("fmul %0.2d, %1.2d, %1.2d" : "=w"(rounded) : "w"(value));
        return rounded;
    }
    static __attribute__((always_inline)) void addNeumaierPair(
            float64x2_t& high, float64x2_t& low, float64x2_t value) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        if constexpr (Backend == RollingYinBackend::neon4TwoSum ||
                      Backend == RollingYinBackend::neon4SoATwoSum || Backend == RollingYinBackend::neon4SoATwoSumInterleaved4) {
            addTwoSumPair(high, low, value);
            return;
        }
        const auto total = vaddq_f64(high, value);
        const auto highDominates = vcgeq_f64(vabsq_f64(high), vabsq_f64(value));
        const auto highError = vaddq_f64(vsubq_f64(high, total), value);
        const auto valueError = vaddq_f64(vsubq_f64(value, total), high);
        low = vaddq_f64(low, vbslq_f64(highDominates, highError, valueError));
        high = total;
    }
    // Explicit optional lag-SIMD residual only. RNE with masked traps; the
    // bounded AArch64 qualification covered FZ off/on, not arbitrary FP modes.
    // Scalar seams, energy, normalization and all state rules stay Neumaier.
    static __attribute__((always_inline)) void addTwoSumPair(
            float64x2_t& high, float64x2_t& low, float64x2_t value) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        const auto total = vaddq_f64(high, value);
        const auto recovered = vsubq_f64(total, high);
        const auto error = vaddq_f64(vsubq_f64(high, vsubq_f64(total, recovered)),
                                    vsubq_f64(value, recovered));
        low = vaddq_f64(low, error);
        high = total;
    }
    // Caller proves each reverse-ordered two-sample interval is in one live
    // history span. memcpy accesses object representations, never alias-casts
    // a Sum or size_t array to a different scalar type.
    template<bool Remove> __attribute__((always_inline)) void updateNeumaierPair(
            std::size_t lag, std::size_t newestIndex, std::size_t oldestIndex,
            float64x2_t sample, float64x2_t oldestSample) noexcept {
        static_assert(std::is_standard_layout<Sum>::value &&
            std::is_trivially_copyable<Sum>::value && sizeof(Sum) == 2 * sizeof(double) &&
            offsetof(Sum, low) == sizeof(double), "explicit Sum representation contract");
        static_assert(sizeof(std::size_t) == sizeof(std::uint64_t), "ARM64 count width");
        double packed[4];
        std::uint64_t counts[2];
        std::memcpy(packed, differences_.data() + lag, sizeof(packed));
        std::memcpy(counts, nonzeroPairs_.data() + lag, sizeof(counts));
        auto sums = vld2q_f64(packed);
        auto high = sums.val[0], low = sums.val[1];
        auto count = vld1q_u64(counts);
        const auto zero = vdupq_n_f64(0.);
        auto newestHistory = vld1q_f64(history_.data() + newestIndex - 1);
        newestHistory = vextq_f64(newestHistory, newestHistory, 1);
        const auto newest = roundedSquarePair(vsubq_f64(sample, newestHistory));
        addNeumaierPair(high, low, newest);
        // Each true mask is UINT64_MAX: subtract increments, add decrements.
        count = vsubq_u64(count, vcgtq_f64(newest, zero));
        if constexpr (Remove) {
            auto oldestHistory = vld1q_f64(history_.data() + oldestIndex - 1);
            oldestHistory = vextq_f64(oldestHistory, oldestHistory, 1);
            const auto oldest = roundedSquarePair(vsubq_f64(oldestSample, oldestHistory));
            addNeumaierPair(high, low, vnegq_f64(oldest));
            count = vaddq_u64(count, vcgtq_f64(oldest, zero));
        }
        const auto clear = vceqq_u64(count, vdupq_n_u64(0));
        sums.val[0] = vbslq_f64(clear, zero, high);
        sums.val[1] = vbslq_f64(clear, zero, low);
        vst2q_f64(packed, sums);
        vst1q_u64(counts, count);
        std::memcpy(differences_.data() + lag, packed, sizeof(packed));
        std::memcpy(nonzeroPairs_.data() + lag, counts, sizeof(counts));
    }
    template<bool Remove> __attribute__((always_inline)) void updateSeparateNeumaierPair(
            std::size_t lag, std::size_t newestIndex, std::size_t oldestIndex,
            float64x2_t sample, float64x2_t oldestSample) noexcept {
        static_assert(sizeof(std::size_t) == sizeof(std::uint64_t), "ARM64 count width");
        std::uint64_t counts[2];
        std::memcpy(counts, nonzeroPairs_.data() + lag, sizeof(counts));
        auto high = vld1q_f64(differences_.high.data() + lag);
        auto low = vld1q_f64(differences_.low.data() + lag);
        auto count = vld1q_u64(counts);
        const auto zero = vdupq_n_f64(0.);
        auto newestHistory = vld1q_f64(history_.data() + newestIndex - 1);
        newestHistory = vextq_f64(newestHistory, newestHistory, 1);
        const auto newest = roundedSquarePair(vsubq_f64(sample, newestHistory));
        addNeumaierPair(high, low, newest);
        // Each true mask is UINT64_MAX: subtract increments, add decrements.
        count = vsubq_u64(count, vcgtq_f64(newest, zero));
        if constexpr (Remove) {
            auto oldestHistory = vld1q_f64(history_.data() + oldestIndex - 1);
            oldestHistory = vextq_f64(oldestHistory, oldestHistory, 1);
            const auto oldest = roundedSquarePair(vsubq_f64(oldestSample, oldestHistory));
            addNeumaierPair(high, low, vnegq_f64(oldest));
            count = vaddq_u64(count, vcgtq_f64(oldest, zero));
        }
        const auto clear = vceqq_u64(count, vdupq_n_u64(0));
        high = vbslq_f64(clear, zero, high);
        low = vbslq_f64(clear, zero, low);
        vst1q_f64(differences_.high.data() + lag, high);
        vst1q_f64(differences_.low.data() + lag, low);
        vst1q_u64(counts, count);
        std::memcpy(nonzeroPairs_.data() + lag, counts, sizeof(counts));
    }
    template<bool Remove> __attribute__((always_inline)) void updateLagStoragePair(
            std::size_t lag, std::size_t newestIndex, std::size_t oldestIndex,
            float64x2_t sample, float64x2_t oldestSample) noexcept {
        if constexpr (separateLagStorage)
            updateSeparateNeumaierPair<Remove>(lag, newestIndex, oldestIndex, sample, oldestSample);
        else
            updateNeumaierPair<Remove>(lag, newestIndex, oldestIndex, sample, oldestSample);
    }
    template<bool Remove> __attribute__((always_inline)) void updateNeumaierRange(
            std::size_t lag, std::size_t end, double sample, double oldestSample,
            std::size_t window) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        if (lag > end) return;
        const auto size = history_.size();
        auto newestIndex = write_ >= lag ? write_ - lag : size - (lag - write_);
        const auto oldestAge = Remove ? window + lag : 0;
        auto oldestIndex = write_ >= oldestAge ? write_ - oldestAge : size - (oldestAge - write_);
        const auto newestVector = vdupq_n_f64(sample);
        const auto oldestVector = vdupq_n_f64(oldestSample);
        while (lag <= end) {
            // Ascending lag walks history backwards. Split at either ring seam;
            // every SIMD load therefore reads two complete, valid live pairs.
            auto span = std::min(end - lag + 1, newestIndex + 1);
            if constexpr (Remove) span = std::min(span, oldestIndex + 1);
            std::size_t offset = 0;
            for (; offset + 3 < span; offset += 4) {
                updateLagStoragePair<Remove>(lag + offset, newestIndex - offset,
                    Remove ? oldestIndex - offset : 0, newestVector, oldestVector);
                updateLagStoragePair<Remove>(lag + offset + 2, newestIndex - offset - 2,
                    Remove ? oldestIndex - offset - 2 : 0, newestVector, oldestVector);
            }
            for (; offset + 1 < span; offset += 2)
                updateLagStoragePair<Remove>(lag + offset, newestIndex - offset,
                    Remove ? oldestIndex - offset : 0, newestVector, oldestVector);
            // At most one seam/end boundary lane. Keep scalar written order.
            if (offset < span) {
                const auto currentLag = lag + offset;
                const double newest = roundedSquare(sample - history_[newestIndex - offset]);
                differences_[currentLag].add(newest);
                if (newest != 0.) ++nonzeroPairs_[currentLag];
                if constexpr (Remove) {
                    const double oldest = roundedSquare(oldestSample - history_[oldestIndex - offset]);
                    differences_[currentLag].add(-oldest);
                    if (oldest != 0.) --nonzeroPairs_[currentLag];
                }
                if (nonzeroPairs_[currentLag] == 0) differences_[currentLag].clear();
            }
            lag += span;
            newestIndex = span == newestIndex + 1 ? size - 1 : newestIndex - span;
            if constexpr (Remove)
                oldestIndex = span == oldestIndex + 1 ? size - 1 : oldestIndex - span;
        }
    }
#endif

  public:
    static constexpr RollingYinBackend requestedBackend = Backend;
    static constexpr RollingYinLagUpdate lagUpdatePolicy = LagUpdate;
    static constexpr RollingYinStartupLagUpdate startupLagUpdatePolicy = StartupUpdate;
    // INTERLEAVE30_BEGIN traits
    static constexpr RollingYinReplayOrder requestedReplayOrder = ReplayOrder;
    static constexpr RollingYinReplayOrder compiledReplayOrder() noexcept {
#if defined(__aarch64__)
        return ReplayOrder;
#else
        return RollingYinReplayOrder::serialPairs;
#endif
    }
    // INTERLEAVE30_END traits
    static constexpr RollingYinLagStorage lagStoragePolicy = separateLagStorage
        ? RollingYinLagStorage::separate : RollingYinLagStorage::interleaved;
    static constexpr std::size_t maximumPendingSamples = deferred ? batchSize - 1 : 0;
    static constexpr RollingYinBackend compiledBackend() noexcept {
#if defined(__aarch64__)
        if constexpr (Backend == RollingYinBackend::neon4SoATwoSum || Backend == RollingYinBackend::neon4SoATwoSumInterleaved4)
            return RollingYinBackend::neon4TwoSum;
        else if constexpr (separateLagStorage) return RollingYinBackend::neon4;
        else return Backend;
#else
        return RollingYinBackend::scalar;
#endif
    }

    NeumaierRollingYin() = default;
    NeumaierRollingYin(const NeumaierRollingYin&) = delete;
    NeumaierRollingYin& operator=(const NeumaierRollingYin&) = delete;
    // Transfer the complete owned state; leave the source safely unprepared.
    // Assignment can release old destination storage: move outside processing.
    NeumaierRollingYin(NeumaierRollingYin&& other) noexcept { swapState(other); }
    NeumaierRollingYin& operator=(NeumaierRollingYin&& other) noexcept {
        if (this != &other) {
            NeumaierRollingYin moved(std::move(other));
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
            throw std::invalid_argument("NeumaierRollingYin requires finite rate/range, W>=2, threshold in(0,1), nonnegative silence RMS and cadence>=1");

        const long double first = std::ceil(static_cast<long double>(config.sampleRate) / config.maxHz);
        const long double last = std::floor(static_cast<long double>(config.sampleRate) / config.minHz);
        const auto sizeLimit = std::numeric_limits<std::size_t>::max();
        if (last < first)
            throw std::invalid_argument("NeumaierRollingYin frequency range contains no integer lag");
        if (last > static_cast<long double>(sizeLimit - 2) ||
            config.windowSamples > sizeLimit - 2)
            throw std::length_error("NeumaierRollingYin history size overflow");
        const auto maxLag = static_cast<std::size_t>(last);
        if (maxLag > sizeLimit - config.windowSamples - 2)
            throw std::length_error("NeumaierRollingYin history size overflow");

        if constexpr (deferred) {
            if (config.windowSamples > sizeLimit - 2 - batchSize ||
                    maxLag > sizeLimit - config.windowSamples - 2 - batchSize)
                throw std::length_error("NeumaierRollingYin deferred history size overflow");
        }
        NeumaierRollingYin next;
        next.config_ = config;
        next.minimumLag_ = static_cast<std::size_t>(first);
        next.maximumLag_ = maxLag;
        next.required_ = config.windowSamples + maxLag + 1;
        // One spare slot keeps the oldest removed pair readable after writing
        // the newest sample; no unwritten sample is ever part of a valid pair.
        if constexpr (deferred) {
            // Retain pending removal pairs; acquisition/ready threshold is unchanged.
            next.history_.assign(next.required_ + 1 + batchSize, 0.);
        } else {
            next.history_.assign(next.required_ + 1, 0.);
        }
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
        if constexpr (separateLagStorage) differences_.clearValues();
        else { for (auto& difference : differences_) difference.clear(); }
        std::fill(nonzeroPairs_.begin(), nonzeroPairs_.end(), 0);
        std::fill(normalized_.begin(), normalized_.end(), quietNaN());
        energy_.clear();
        nonzeroEnergy_ = write_ = count_ = sinceEstimate_ = 0;
        result_ = {};
        if constexpr (deferred) this->pending_ = 0;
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

        // Eager startup remains the default; the explicit startup policy can
        // batch observed pairs and flush before the first ready estimate.
        if constexpr (deferred) {
            if (wasReady || deferredStartup) ++this->pending_;
        }
        if (!deferred || (!wasReady && !deferredStartup)) {
            // Complete removal pairs form a prefix of all available newest pairs.
            // Keep each lag's rounded newest-add/oldest-remove order unchanged.
            const auto available = std::min(count_, maximumLag_ + 1);
            const auto removable = count_ >= window
                ? std::min(count_ - window, maximumLag_ + 1) : std::size_t(0);
            const double oldestSample = removable ? ago(window) : 0.;
#if defined(__aarch64__)
            if constexpr (Backend == RollingYinBackend::neon4 ||
                          Backend == RollingYinBackend::neon4TwoSum || Backend == RollingYinBackend::neon4SoA ||
                          Backend == RollingYinBackend::neon4SoATwoSum || Backend == RollingYinBackend::neon4SoATwoSumInterleaved4) {
                updateNeumaierRange<true>(1, removable, sample, oldestSample, window);
                updateNeumaierRange<false>(removable + 1, available, sample, oldestSample, window);
            } else
#endif
            {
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
            }
        // Larger lags retain the exact cleared inactive state.
        }

        if (++write_ == history_.size()) write_ = 0;
        if constexpr (deferred) {
            if (count_ < required_ + 1) ++count_;
            if (this->pending_ == batchSize) flushPending();
        } else {
            if (count_ < history_.size()) ++count_;
        }
        if (result_.samplesSeen != std::numeric_limits<std::uint64_t>::max())
            ++result_.samplesSeen;
        result_.ready = count_ >= required_;
        if (result_.ready && (!wasReady || ++sinceEstimate_ >= config_.estimateCadence)) {
            sinceEstimate_ = 0;
            if constexpr (deferred) flushPending();
            estimate();
        }
        return result_;
    }

    // Explicit opt-in, immediately after this sample's updated ordinary push().
    // Rebuild only finite-negative lag sums from the EXACT current W pairs.
    // No push/flush/window/lag/publication-clock change, allocation or I/O.
    // none is a literal no-op; ordinary push() never invokes this operation.
    RollingYinResult applyNegativeDifferencePolicy(
            RollingYinNegativeDifferencePolicy policy,
            RollingYinNegativeDifferenceStatistics& statistics,
            RollingYinLiteralLagRepair* scratch,
            std::size_t scratchCapacity,
            std::size_t maxPairEvaluations) noexcept {
        if (policy != RollingYinNegativeDifferencePolicy::literalWindowRecompute ||
                !prepared_ || !result_.ready || !result_.updated || result_.voiced ||
                result_.estimateSample != result_.samplesSeen)
            return result_;
        if constexpr (deferred) {
            // Ordinary push() flushes pending work BEFORE every estimate().
            // Require that exact aligned boundary; never flush/replay here.
            if (this->pending_ != 0) return result_;
        }
        // estimate() invalidates the ENTIRE curve on numerical rejection.
        // A finite sentinel therefore means the current ordinary curve passed
        // its raw-lag/energy checks: silence or threshold rejection needs no
        // repair scan. Public operations cannot change that curve's lag sums
        // while retaining this updated/current-clock, pending-zero boundary.
        if (std::isfinite(normalized_[0])) return result_;
        // Preflight the COMPLETE raw curve, including interpolation support.
        // A NaN/Inf anywhere or invalid energy rejects before any tracker edit.
        std::size_t negativeCount = 0;
        for (std::size_t lag = 1; lag <= maximumLag_ + 1; ++lag) {
            const double value = differences_[lag].value();
            if (!std::isfinite(value)) {
                countNegativeDifferenceEvent(statistics.rejectedCalls);
                return result_;
            }
            if (value < 0.) ++negativeCount;
        }
        const double energy = energy_.value();
        if (!std::isfinite(energy) || energy < 0.) {
            countNegativeDifferenceEvent(statistics.rejectedCalls);
            return result_;
        }
        if (negativeCount == 0) return result_;
        // Bound ALL prospective literal pair work before any pair evaluation.
        // Caller chooses the per-call budget; zero never permits a repair.
        if (negativeCount > std::numeric_limits<std::size_t>::max() / config_.windowSamples ||
                negativeCount * config_.windowSamples > maxPairEvaluations) {
            countNegativeDifferenceEvent(statistics.rejectedCalls);
            countNegativeDifferenceEvent(statistics.budgetRejectedCalls);
            return result_;
        }
        if (scratch == nullptr || scratchCapacity < negativeCount) {
            countNegativeDifferenceEvent(statistics.rejectedCalls);
            return result_;
        }
        // All exact W-pair lag supports lie in ages1..required_. Reject corrupt,
        // nonfinite or unsafe retained samples before staging/committing a lag.
        for (std::size_t age = 1; age <= required_; ++age) {
            const double sample = ago(age);
            if (!std::isfinite(sample) || std::abs(sample) > maximumInput_) {
                countNegativeDifferenceEvent(statistics.rejectedCalls);
                return result_;
            }
        }
        std::size_t staged = 0;
        for (std::size_t lag = 1; lag <= maximumLag_ + 1; ++lag) {
            if (!(differences_[lag].value() < 0.)) continue;
            countNegativeDifferenceEvent(statistics.lagRepairAttempts);
            Sum literal;
            std::size_t nonzero = 0;
            if (!rebuildLiteralLagDifference(lag, literal, nonzero, statistics)) {
                countNegativeDifferenceEvent(statistics.rejectedCalls);
                return result_; // Scratch/counters may change; tracker did not.
            }
            scratch[staged++] = {lag, nonzero, literal.high, literal.low};
        }
        // Preflight the entire prospective normalized curve with the SAME
        // expression/accumulation as estimate(). Detect overflow/nonfinite
        // normalization BEFORE any accumulator, count, result or curve commit.
        Sum cumulative;
        std::size_t repairedIndex = 0;
        for (std::size_t lag = 1; lag <= maximumLag_ + 1; ++lag) {
            double value = differences_[lag].value();
            if (repairedIndex < staged && scratch[repairedIndex].lag == lag) {
                const auto& candidate = scratch[repairedIndex++];
                value = candidate.high + candidate.low;
            }
            if (!std::isfinite(value) || value < 0.) {
                countNegativeDifferenceEvent(statistics.rejectedCalls);
                return result_;
            }
            cumulative.add(value);
            const double total = cumulative.value();
            const double normalized = total > 0. ? value * static_cast<double>(lag) / total : 1.;
            if (!std::isfinite(total) || !std::isfinite(normalized)) {
                countNegativeDifferenceEvent(statistics.rejectedCalls);
                return result_;
            }
        }
        // Serialized instance + nonoverlapping caller scratch are preconditions.
        // All fallible work is complete; commit every staged lag as one operation.
        for (std::size_t index = 0; index < staged; ++index) {
            const auto& candidate = scratch[index];
            differences_[candidate.lag].high = candidate.high;
            differences_[candidate.lag].low = candidate.low;
            nonzeroPairs_[candidate.lag] = candidate.nonzeroPairs;
            countNegativeDifferenceEvent(statistics.lagRepairs);
        }
        // Original estimator body/thresholds, same sample/publication clock.
        // This is extra cold-path work, not another input/estimate cadence tick.
        estimate();
        countNegativeDifferenceEvent(statistics.estimateRecomputations);
        return result_;
    }

    const RollingYinResult& result() const noexcept { return result_; }
    // Commit pending lag work only; no estimate, clock change or publication.
    // Adding callback-end flushes changes the schedule and requires requalification.
    void flushPendingLagSums() noexcept {
        if constexpr (deferred) flushPending();
    }
    bool prepared() const noexcept { return prepared_; }
    bool ready() const noexcept { return result_.ready; }
    std::size_t minimumLag() const noexcept { return minimumLag_; }
    std::size_t maximumLag() const noexcept { return maximumLag_; }
    std::size_t requiredHistorySamples() const noexcept { return required_; }

    // Current complete W-pair sum. Includes lag maxLag+1 for interpolation.
    // Invalid lag/unprepared/incomplete history returns NaN, without throwing.
    double differenceAtLag(std::size_t lag) const noexcept {
        if (!result_.ready || lag == 0 || lag > maximumLag_ + 1) return quietNaN();
        if constexpr (deferred) {
            auto local = differences_[lag];
            auto count = nonzeroPairs_[lag];
            replayLag(lag, local, count);
            return local.value();
        } else {
            return differences_[lag].value();
        }
    }
    // Last estimate's curve, possibly older than the current difference sums
    // when cadence>1. Index0 is conventionally1; maxLag+1 is available.
    double normalizedDifferenceAtLag(std::size_t lag) const noexcept {
        if (!result_.ready || result_.estimateSample == 0 || lag > maximumLag_ + 1)
            return quietNaN();
        return normalized_[lag];
    }

  private:
    static void countNegativeDifferenceEvent(std::uint64_t& count) noexcept {
        if (count != std::numeric_limits<std::uint64_t>::max()) ++count;
    }

    bool rebuildLiteralLagDifference(std::size_t lag, Sum& literal,
            std::size_t& nonzero,
            RollingYinNegativeDifferenceStatistics& statistics) const noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        // write_ is NEXT input slot. age1 is x[n], ageW is x[n-W+1].
        // Positive rounded terms only; no add/remove cancellation, epsilon,
        // magnitude threshold, new history, fitting or selected-lag exception.
        for (std::size_t age = 1; age <= config_.windowSamples; ++age) {
            const double newer = ago(age), older = ago(age + lag);
            const double term = roundedSquare(newer - older);
            countNegativeDifferenceEvent(statistics.pairEvaluations);
            if (!std::isfinite(term) || term < 0.) return false;
            literal.add(term);
            if (term != 0.) ++nonzero;
        }
        const double value = literal.value();
        return std::isfinite(value) && value >= 0.;
    }

    void swapState(NeumaierRollingYin& other) noexcept {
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
        if constexpr (deferred) swap(this->pending_, other.pending_);
    }

    // write_ is now the NEXT input slot. Pending samples are retained at ages
    // this->pending_..1. Replay each lag's exact original add/remove/count/clear order.
    // This is also the const current-value query: it never flushes other lags.
    void replayLag(std::size_t lag, Sum& sum, std::size_t& count) const noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
        for (std::size_t age = this->pending_; age != 0; --age) {
            const double newest = roundedSquare(ago(age) - ago(age + lag));
            sum.add(newest);
            if (newest != 0.) ++count;
            const double oldest = roundedSquare(ago(age + config_.windowSamples) -
                ago(age + config_.windowSamples + lag));
            sum.add(-oldest);
            if (oldest != 0.) --count;
            if (count == 0) sum.clear();
        }
    }

#if defined(__aarch64__)
    static __attribute__((always_inline)) float64x2_t loadReversePair(
            const double* history, std::size_t index, std::size_t size) noexcept {
        if (index != 0) {
            const auto pair = vld1q_f64(history + index - 1);
            return vextq_f64(pair, pair, 1);
        }
        // Both elements are retained ring samples; never read across a seam.
        return vcombine_f64(vdup_n_f64(history[0]), vdup_n_f64(history[size - 1]));
    }

    __attribute__((always_inline)) void replayPair(std::size_t lag,
            const double* newestSamples, const double* oldestSamples) noexcept {
        static_assert(std::is_standard_layout<Sum>::value &&
            std::is_trivially_copyable<Sum>::value && sizeof(Sum) == 2 * sizeof(double) &&
            offsetof(Sum, low) == sizeof(double), "explicit Sum representation contract");
        static_assert(sizeof(std::size_t) == sizeof(std::uint64_t), "ARM64 count width");
        double packed[4];
        std::uint64_t counts[2];
        std::memcpy(packed, differences_.data() + lag, sizeof(packed));
        std::memcpy(counts, nonzeroPairs_.data() + lag, sizeof(counts));
        auto sums = vld2q_f64(packed);
        auto high = sums.val[0], low = sums.val[1];
        auto count = vld1q_u64(counts);
        const auto zero = vdupq_n_f64(0.);
        const auto size = history_.size();
        const auto newestAge = this->pending_ + lag;
        const auto oldestAge = newestAge + config_.windowSamples;
        auto newestIndex = write_ >= newestAge ? write_ - newestAge : size - (newestAge - write_);
        auto oldestIndex = write_ >= oldestAge ? write_ - oldestAge : size - (oldestAge - write_);
        for (std::size_t frame = 0; frame < this->pending_; ++frame) {
            const auto newestHistory = loadReversePair(history_.data(), newestIndex, size);
            const auto newest = roundedSquarePair(vsubq_f64(vdupq_n_f64(newestSamples[frame]), newestHistory));
            addNeumaierPair(high, low, newest);
            count = vsubq_u64(count, vcgtq_f64(newest, zero));
            const auto oldestHistory = loadReversePair(history_.data(), oldestIndex, size);
            const auto oldest = roundedSquarePair(vsubq_f64(vdupq_n_f64(oldestSamples[frame]), oldestHistory));
            addNeumaierPair(high, low, vnegq_f64(oldest));
            count = vaddq_u64(count, vcgtq_f64(oldest, zero));
            const auto clear = vceqq_u64(count, vdupq_n_u64(0));
            high = vbslq_f64(clear, zero, high);
            low = vbslq_f64(clear, zero, low);
            if (++newestIndex == size) newestIndex = 0;
            if (++oldestIndex == size) oldestIndex = 0;
        }
        sums.val[0] = high; sums.val[1] = low;
        vst2q_f64(packed, sums);
        vst1q_u64(counts, count);
        std::memcpy(differences_.data() + lag, packed, sizeof(packed));
        std::memcpy(nonzeroPairs_.data() + lag, counts, sizeof(counts));
    }
    __attribute__((always_inline)) void replaySeparatePair(std::size_t lag,
            const double* newestSamples, const double* oldestSamples) noexcept {
        static_assert(sizeof(std::size_t) == sizeof(std::uint64_t), "ARM64 count width");
        std::uint64_t counts[2];
        std::memcpy(counts, nonzeroPairs_.data() + lag, sizeof(counts));
        auto high = vld1q_f64(differences_.high.data() + lag);
        auto low = vld1q_f64(differences_.low.data() + lag);
        auto count = vld1q_u64(counts);
        const auto zero = vdupq_n_f64(0.);
        const auto size = history_.size();
        const auto newestAge = this->pending_ + lag;
        const auto oldestAge = newestAge + config_.windowSamples;
        auto newestIndex = write_ >= newestAge ? write_ - newestAge : size - (newestAge - write_);
        auto oldestIndex = write_ >= oldestAge ? write_ - oldestAge : size - (oldestAge - write_);
        for (std::size_t frame = 0; frame < this->pending_; ++frame) {
            const auto newestHistory = loadReversePair(history_.data(), newestIndex, size);
            const auto newest = roundedSquarePair(vsubq_f64(vdupq_n_f64(newestSamples[frame]), newestHistory));
            addNeumaierPair(high, low, newest);
            count = vsubq_u64(count, vcgtq_f64(newest, zero));
            const auto oldestHistory = loadReversePair(history_.data(), oldestIndex, size);
            const auto oldest = roundedSquarePair(vsubq_f64(vdupq_n_f64(oldestSamples[frame]), oldestHistory));
            addNeumaierPair(high, low, vnegq_f64(oldest));
            count = vaddq_u64(count, vcgtq_f64(oldest, zero));
            const auto clear = vceqq_u64(count, vdupq_n_u64(0));
            high = vbslq_f64(clear, zero, high);
            low = vbslq_f64(clear, zero, low);
            if (++newestIndex == size) newestIndex = 0;
            if (++oldestIndex == size) oldestIndex = 0;
        }
        vst1q_f64(differences_.high.data() + lag, high);
        vst1q_f64(differences_.low.data() + lag, low);
        vst1q_u64(counts, count);
        std::memcpy(nonzeroPairs_.data() + lag, counts, sizeof(counts));
    }
    // INTERLEAVE30_BEGIN kernel
    // Two independent two-lag chains share each sample broadcast. Every lane
    // retains its original chronological term/count/zero-clear operations.
    // Only complete contiguous four-lag spans use this path; the original
    // paired routines retain all ring seams and unsupported spans unchanged.
    template<bool Remove> __attribute__((always_inline)) void replaySeparateFour(std::size_t lag,
            const double* newestSamples, const double* oldestSamples) noexcept {
        const auto size = history_.size();
        const auto newestAge = this->pending_ + lag;
        auto newestIndex = write_ >= newestAge ? write_ - newestAge : size - (newestAge - write_);
        const auto oldestAge = newestAge + config_.windowSamples;
        auto oldestIndex = write_ >= oldestAge ? write_ - oldestAge : size - (oldestAge - write_);
        if (newestIndex < 3 || this->pending_ > size - newestIndex ||
                (Remove && (oldestIndex < 3 || this->pending_ > size - oldestIndex))) {
            if constexpr (Remove) {
                replaySeparatePair(lag, newestSamples, oldestSamples);
                replaySeparatePair(lag + 2, newestSamples, oldestSamples);
            } else {
                replayStartupAddPair(lag, newestSamples);
                replayStartupAddPair(lag + 2, newestSamples);
            }
            return;
        }
        static_assert(sizeof(std::size_t) == sizeof(std::uint64_t), "ARM64 count width");
        std::uint64_t counts[4];
        std::memcpy(counts, nonzeroPairs_.data() + lag, sizeof(counts));
        auto count0 = vld1q_u64(counts), count1 = vld1q_u64(counts + 2);
        auto high0 = vld1q_f64(differences_.high.data() + lag);
        auto low0 = vld1q_f64(differences_.low.data() + lag);
        auto high1 = vld1q_f64(differences_.high.data() + lag + 2);
        auto low1 = vld1q_f64(differences_.low.data() + lag + 2);
        const auto zero = vdupq_n_f64(0.);
        const auto zeroCount = vdupq_n_u64(0);
        const auto reverse = [](const double* samples, std::size_t index) noexcept {
            const auto pair = vld1q_f64(samples + index - 1);
            return vextq_f64(pair, pair, 1);
        };
        for (std::size_t frame = 0; frame < this->pending_; ++frame) {
            const auto sample = vdupq_n_f64(newestSamples[frame]);
            const auto newest0 = roundedSquarePair(vsubq_f64(sample, reverse(history_.data(), newestIndex)));
            const auto newest1 = roundedSquarePair(vsubq_f64(sample, reverse(history_.data(), newestIndex - 2)));
            addNeumaierPair(high0, low0, newest0);
            addNeumaierPair(high1, low1, newest1);
            count0 = vsubq_u64(count0, vcgtq_f64(newest0, zero));
            count1 = vsubq_u64(count1, vcgtq_f64(newest1, zero));
            if constexpr (Remove) {
                const auto oldestSample = vdupq_n_f64(oldestSamples[frame]);
                const auto oldest0 = roundedSquarePair(vsubq_f64(oldestSample, reverse(history_.data(), oldestIndex)));
                const auto oldest1 = roundedSquarePair(vsubq_f64(oldestSample, reverse(history_.data(), oldestIndex - 2)));
                addNeumaierPair(high0, low0, vnegq_f64(oldest0));
                addNeumaierPair(high1, low1, vnegq_f64(oldest1));
                count0 = vaddq_u64(count0, vcgtq_f64(oldest0, zero));
                count1 = vaddq_u64(count1, vcgtq_f64(oldest1, zero));
                ++oldestIndex;
            }
            const auto clear0 = vceqq_u64(count0, zeroCount), clear1 = vceqq_u64(count1, zeroCount);
            high0 = vbslq_f64(clear0, zero, high0); low0 = vbslq_f64(clear0, zero, low0);
            high1 = vbslq_f64(clear1, zero, high1); low1 = vbslq_f64(clear1, zero, low1);
            ++newestIndex;
        }
        vst1q_f64(differences_.high.data() + lag, high0);
        vst1q_f64(differences_.low.data() + lag, low0);
        vst1q_f64(differences_.high.data() + lag + 2, high1);
        vst1q_f64(differences_.low.data() + lag + 2, low1);
        vst1q_u64(counts, count0); vst1q_u64(counts + 2, count1);
        std::memcpy(nonzeroPairs_.data() + lag, counts, sizeof(counts));
    }
    // INTERLEAVE30_END kernel
    __attribute__((always_inline)) void replayLagStoragePair(std::size_t lag,
            const double* newestSamples, const double* oldestSamples) noexcept {
        if constexpr (separateLagStorage)
            replaySeparatePair(lag, newestSamples, oldestSamples);
        else
            replayPair(lag, newestSamples, oldestSamples);
    }
#endif

    // Startup has two advancing frontiers: available newest pairs and valid
    // oldest removals. Never substitute reset zeros for unobserved history.
    void replayStartupLag(std::size_t lag) noexcept {
        Sum sum = differences_[lag];
        auto nonzero = nonzeroPairs_[lag];
        for (std::size_t age = this->pending_; age != 0; --age) {
            const auto previousCount = count_ - age;
            if (lag > previousCount) continue;
            const double newest = roundedSquare(ago(age) - ago(age + lag));
            sum.add(newest);
            if (newest != 0.) ++nonzero;
            if (previousCount >= config_.windowSamples && lag <= previousCount - config_.windowSamples) {
                const double oldest = roundedSquare(ago(age + config_.windowSamples) -
                    ago(age + config_.windowSamples + lag));
                sum.add(-oldest);
                if (oldest != 0.) --nonzero;
            }
            if (nonzero == 0) sum.clear();
        }
        differences_[lag] = sum;
        nonzeroPairs_[lag] = nonzero;
    }
#if defined(__aarch64__)
    // Both lag lanes have ALL newest pairs, and NO removals, in this batch.
    // The full-removal prefix uses the existing steady replay pair unchanged.
    __attribute__((always_inline)) void replayStartupAddPair(std::size_t lag,
            const double* newestSamples) noexcept {
        static_assert(sizeof(std::size_t) == sizeof(std::uint64_t), "ARM64 count width");
        double packed[4];
        std::uint64_t counts[2];
        std::memcpy(counts, nonzeroPairs_.data() + lag, sizeof(counts));
        float64x2_t high, low;
        if constexpr (separateLagStorage) {
            high = vld1q_f64(differences_.high.data() + lag);
            low = vld1q_f64(differences_.low.data() + lag);
        } else {
            static_assert(std::is_standard_layout<Sum>::value &&
                std::is_trivially_copyable<Sum>::value && sizeof(Sum) == 2 * sizeof(double) &&
                offsetof(Sum, low) == sizeof(double), "explicit Sum representation contract");
            std::memcpy(packed, differences_.data() + lag, sizeof(packed));
            const auto sums = vld2q_f64(packed); high = sums.val[0]; low = sums.val[1];
        }
        auto nonzero = vld1q_u64(counts);
        const auto zero = vdupq_n_f64(0.);
        const auto size = history_.size(), age = this->pending_ + lag;
        auto index = write_ >= age ? write_ - age : size - (age - write_);
        for (std::size_t frame = 0; frame < this->pending_; ++frame) {
            const auto history = loadReversePair(history_.data(), index, size);
            const auto newest = roundedSquarePair(vsubq_f64(vdupq_n_f64(newestSamples[frame]), history));
            addNeumaierPair(high, low, newest);
            nonzero = vsubq_u64(nonzero, vcgtq_f64(newest, zero));
            const auto clear = vceqq_u64(nonzero, vdupq_n_u64(0));
            high = vbslq_f64(clear, zero, high); low = vbslq_f64(clear, zero, low);
            if (++index == size) index = 0;
        }
        if constexpr (separateLagStorage) {
            vst1q_f64(differences_.high.data() + lag, high);
            vst1q_f64(differences_.low.data() + lag, low);
        } else {
            float64x2x2_t sums; sums.val[0] = high; sums.val[1] = low;
            vst2q_f64(packed, sums);
            std::memcpy(differences_.data() + lag, packed, sizeof(packed));
        }
        vst1q_u64(counts, nonzero);
        std::memcpy(nonzeroPairs_.data() + lag, counts, sizeof(counts));
    }
#endif
    void flushStartupPending() noexcept {
        const auto lastPrevious = count_ - 1;
        const auto lastLag = maximumLag_ + 1;
        const auto anyAddEnd = std::min(lastLag, lastPrevious);
        std::size_t lag = 1;
#if defined(__aarch64__)
        if constexpr (Backend == RollingYinBackend::neon4 || Backend == RollingYinBackend::neon4SoA ||
                      Backend == RollingYinBackend::neon4SoATwoSum || Backend == RollingYinBackend::neon4SoATwoSumInterleaved4) {
            const auto firstPrevious = count_ - this->pending_, window = config_.windowSamples;
            const auto fullRemovalEnd = firstPrevious > window ? std::min(lastLag, firstPrevious - window) : 0;
            const auto anyRemovalEnd = lastPrevious > window ? std::min(lastLag, lastPrevious - window) : 0;
            const auto fullAddEnd = std::min(lastLag, firstPrevious);
            double newestSamples[batchSize], oldestSamples[batchSize];
            for (std::size_t frame = 0; frame < this->pending_; ++frame) {
                const auto age = this->pending_ - frame;
                newestSamples[frame] = ago(age);
                if (fullRemovalEnd) oldestSamples[frame] = ago(age + window);
            }
            // INTERLEAVE30_BEGIN startup_remove
            if constexpr (ReplayOrder == RollingYinReplayOrder::interleaved4)
                for (; lag + 3 <= fullRemovalEnd; lag += 4)
                    replaySeparateFour<true>(lag, newestSamples, oldestSamples);
            // INTERLEAVE30_END startup_remove
            for (; lag + 1 <= fullRemovalEnd; lag += 2)
                replayLagStoragePair(lag, newestSamples, oldestSamples);
            for (; lag <= anyRemovalEnd; ++lag) replayStartupLag(lag);
            // INTERLEAVE30_BEGIN startup_add
            if constexpr (ReplayOrder == RollingYinReplayOrder::interleaved4)
                for (; lag + 3 <= fullAddEnd; lag += 4)
                    replaySeparateFour<false>(lag, newestSamples, oldestSamples);
            // INTERLEAVE30_END startup_add
            for (; lag + 1 <= fullAddEnd; lag += 2)
                replayStartupAddPair(lag, newestSamples);
        }
#endif
        for (; lag <= anyAddEnd; ++lag) replayStartupLag(lag);
        this->pending_ = 0;
    }

    void flushPending() noexcept {
        if (this->pending_ == 0) return;
        if constexpr (deferredStartup) {
            // Include the first-ready push: its pending batch can still contain
            // incomplete removal support. The unchanged estimate follows this.
            if (count_ <= required_) { flushStartupPending(); return; }
        }
        std::size_t lag = 1;
#if defined(__aarch64__)
        if constexpr (Backend == RollingYinBackend::neon4 || Backend == RollingYinBackend::neon4SoA ||
                      Backend == RollingYinBackend::neon4SoATwoSum || Backend == RollingYinBackend::neon4SoATwoSumInterleaved4) {
            // Fixed stack workspace, no allocation or retained second audio ring.
            double newestSamples[batchSize];
            double oldestSamples[batchSize];
            for (std::size_t frame = 0; frame < this->pending_; ++frame) {
                const auto age = this->pending_ - frame;
                newestSamples[frame] = ago(age);
                oldestSamples[frame] = ago(age + config_.windowSamples);
            }
            // INTERLEAVE30_BEGIN steady
            if constexpr (ReplayOrder == RollingYinReplayOrder::interleaved4) {
                for (; lag + 3 <= maximumLag_ + 1; lag += 4)
                    replaySeparateFour<true>(lag, newestSamples, oldestSamples);
            } else
            // INTERLEAVE30_END steady
            for (; lag + 3 <= maximumLag_ + 1; lag += 4) {
                replayLagStoragePair(lag, newestSamples, oldestSamples);
                replayLagStoragePair(lag + 2, newestSamples, oldestSamples);
            }
            for (; lag + 1 <= maximumLag_ + 1; lag += 2)
                replayLagStoragePair(lag, newestSamples, oldestSamples);
        }
#endif
        for (; lag <= maximumLag_ + 1; ++lag) {
            if constexpr (separateLagStorage) {
                Sum local = differences_[lag];
                auto count = nonzeroPairs_[lag];
                replayLag(lag, local, count);
                differences_[lag] = local;
                nonzeroPairs_[lag] = count;
            } else {
                auto local = differences_[lag];
                auto count = nonzeroPairs_[lag];
                replayLag(lag, local, count);
                differences_[lag] = local;
                nonzeroPairs_[lag] = count;
            }
        }
        this->pending_ = 0;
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
    using LagSums = std::conditional_t<separateLagStorage, SeparateLagSums, std::vector<Sum>>;
    LagSums differences_;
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

// SPDX-License-Identifier: MIT
// Direct complete-owner comparison against the hash-bound original dev29 header.
#include "runtime_neumaier_negative_repair_access.hpp"
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include <dsp_lab/runtime_pitch_neumaier29.hpp>
#undef private
#include <cfenv>
#include <memory>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif

namespace {
namespace rt = dsp_lab::runtime;
namespace old = dsp_lab::runtime29;
using Candidate = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4SoATwoSumInterleaved4,
    rt::RollingYinLagUpdate::deferred8, rt::RollingYinStartupLagUpdate::deferred8>;
using Serial = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4SoATwoSum,
    rt::RollingYinLagUpdate::deferred8, rt::RollingYinStartupLagUpdate::deferred8>;
using Original = old::NeumaierRollingYin<old::RollingYinBackend::neon4SoATwoSum,
    old::RollingYinLagUpdate::deferred8, old::RollingYinStartupLagUpdate::deferred8>;
static_assert(std::is_same<rt::NeumaierRollingYin<>,
    rt::NeumaierRollingYin<rt::RollingYinBackend::scalar, rt::RollingYinLagUpdate::eager,
                          rt::RollingYinStartupLagUpdate::eager>>::value, "old defaults retain three-argument type");
static_assert(int(rt::RollingYinBackend::scalar) == 0 && int(rt::RollingYinBackend::neon4) == 1 &&
    int(rt::RollingYinBackend::neon4TwoSum) == 2 && int(rt::RollingYinBackend::neon4SoA) == 3 &&
    int(rt::RollingYinBackend::neon4SoATwoSum) == 4 &&
    int(rt::RollingYinBackend::neon4SoATwoSumInterleaved4) == 5, "existing backend ordinals unchanged; append five");
static_assert(sizeof(Candidate) == sizeof(Original) && alignof(Candidate) == alignof(Original),
              "replay order adds no owner storage or alignment");
static_assert(sizeof(Serial) == sizeof(Original) && alignof(Serial) == alignof(Original));
static_assert(Candidate::requestedReplayOrder == rt::RollingYinReplayOrder::interleaved4);
static_assert(Candidate::requestedBackend == rt::RollingYinBackend::neon4SoATwoSumInterleaved4);
static_assert(Candidate::lagStoragePolicy == rt::RollingYinLagStorage::separate);
static_assert(Candidate::lagUpdatePolicy == rt::RollingYinLagUpdate::deferred8 &&
              Candidate::startupLagUpdatePolicy == rt::RollingYinStartupLagUpdate::deferred8);
static_assert(Serial::requestedBackend == rt::RollingYinBackend::neon4SoATwoSum);
static_assert(Serial::requestedReplayOrder == rt::RollingYinReplayOrder::serialPairs);
static_assert(int(rt::RollingYinReplayOrder::serialPairs) == 0 &&
              int(rt::RollingYinReplayOrder::interleaved4) == 1);
static_assert(std::is_nothrow_move_constructible<Candidate>::value &&
              std::is_nothrow_move_assignable<Candidate>::value &&
              !std::is_copy_constructible<Candidate>::value);
#if defined(__aarch64__)
static_assert(Candidate::compiledReplayOrder() == rt::RollingYinReplayOrder::interleaved4);
static_assert(Candidate::compiledBackend() == rt::RollingYinBackend::neon4TwoSum);
#else
static_assert(Candidate::compiledReplayOrder() == rt::RollingYinReplayOrder::serialPairs);
static_assert(Candidate::compiledBackend() == rt::RollingYinBackend::scalar);
#endif
static_assert(Serial::compiledReplayOrder() == rt::RollingYinReplayOrder::serialPairs);
bool monitoring = false;
std::uint64_t allocations = 0, frees = 0, checks = 0, failures = 0, queries = 0;
std::uint64_t pendingSeen[8]{}, forcedSeen[8]{};
bool tinyPendingSeen[2][8]{}, maximumLagParitySeen[2]{};
std::size_t currentFrame = 0;
std::uint64_t bits(double value) { std::uint64_t out; std::memcpy(&out, &value, sizeof out); return out; }
void check(bool ok, const char* label) {
    ++checks;
    if (!ok && ++failures <= 16) std::fprintf(stderr, "DIFFERENCE %s frame=%zu\n", label, currentFrame);
}
void exact(double a, double b, const char* label, std::size_t lag = 0) {
    ++checks;
    if (bits(a) != bits(b) && ++failures <= 16)
        std::fprintf(stderr, "DIFFERENCE %s frame=%zu lag=%zu old=%016llx new=%016llx\n",
            label, currentFrame, lag, static_cast<unsigned long long>(bits(a)),
            static_cast<unsigned long long>(bits(b)));
}
void resultEqual(const rt::RollingYinResult& a, const rt::RollingYinResult& b) {
    check(a.ready == b.ready && a.updated == b.updated && a.voiced == b.voiced &&
        a.samplesSeen == b.samplesSeen && a.estimateSample == b.estimateSample,
        "complete result flags and publication clocks");
    exact(a.frequencyHz, b.frequencyHz, "frequency"); exact(a.periodSamples, b.periodSamples, "period");
    exact(a.confidence, b.confidence, "confidence"); exact(a.rms, b.rms, "RMS");
}
template<class T> T clone(const T& a) {
    T b; b.config_ = a.config_; b.result_ = a.result_; b.history_ = a.history_;
    b.normalized_ = a.normalized_; b.differences_ = a.differences_; b.nonzeroPairs_ = a.nonzeroPairs_;
    b.energy_ = a.energy_; b.minimumLag_ = a.minimumLag_; b.maximumLag_ = a.maximumLag_;
    b.required_ = a.required_; b.write_ = a.write_; b.count_ = a.count_; b.sinceEstimate_ = a.sinceEstimate_;
    b.nonzeroEnergy_ = a.nonzeroEnergy_; b.maximumInput_ = a.maximumInput_; b.prepared_ = a.prepared_;
    b.pending_ = a.pending_; return b;
}
template<class A, class B> void stateEqual(const A& a, const B& b) {
    resultEqual(a.result_, b.result_);
    exact(a.config_.sampleRate, b.config_.sampleRate, "config rate");
    exact(a.config_.minHz, b.config_.minHz, "config min Hz");
    exact(a.config_.maxHz, b.config_.maxHz, "config max Hz");
    exact(a.config_.threshold, b.config_.threshold, "config threshold");
    exact(a.config_.silenceRms, b.config_.silenceRms, "config silence");
    check(a.config_.windowSamples == b.config_.windowSamples &&
          a.config_.estimateCadence == b.config_.estimateCadence, "config window/cadence");
    check(a.write_ == b.write_ && a.count_ == b.count_ && a.pending_ == b.pending_ &&
        a.sinceEstimate_ == b.sinceEstimate_ && a.nonzeroEnergy_ == b.nonzeroEnergy_ &&
        a.minimumLag_ == b.minimumLag_ && a.maximumLag_ == b.maximumLag_ &&
        a.required_ == b.required_ && a.prepared_ == b.prepared_, "complete owner scalar state");
    exact(a.maximumInput_, b.maximumInput_, "input bound");
    exact(a.energy_.high, b.energy_.high, "energy high"); exact(a.energy_.low, b.energy_.low, "energy low");
    check(a.history_.size() == b.history_.size() && a.normalized_.size() == b.normalized_.size() &&
        a.nonzeroPairs_.size() == b.nonzeroPairs_.size(), "owner array extents");
    if (a.history_.size() != b.history_.size() || a.normalized_.size() != b.normalized_.size() ||
        a.nonzeroPairs_.size() != b.nonzeroPairs_.size()) return;
    for (std::size_t i = 0; i < a.history_.size(); ++i) exact(a.history_[i], b.history_[i], "history", i);
    for (std::size_t i = 0; i < a.normalized_.size(); ++i) exact(a.normalized_[i], b.normalized_[i], "normalized", i);
    for (std::size_t i = 0; i < a.nonzeroPairs_.size(); ++i) {
        exact(a.differences_[i].high, b.differences_[i].high, "lag high", i);
        exact(a.differences_[i].low, b.differences_[i].low, "lag low", i);
        check(a.nonzeroPairs_[i] == b.nonzeroPairs_[i], "nonzero pair count");
    }
}
void clearFlags() {
    (void)std::feclearexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr, %0" :: "r"(std::uint64_t(0)) : "memory");
#endif
}
std::uint64_t flags() {
#if defined(__aarch64__)
    std::uint64_t out; __asm__ volatile("mrs %0, fpsr" : "=r"(out)); return out;
#else
    return std::uint64_t(std::fetestexcept(FE_ALL_EXCEPT));
#endif
}
template<class T> void historyGeometry(const T& tracker) {
    check(tracker.history_.size() == tracker.config_.windowSamples + tracker.maximumLag_ + 10,
          "deferred history includes the complete eight-sample retention margin");
    maximumLagParitySeen[tracker.maximumLag_ % 2] = true;
    if (!tracker.pending_) return;
    check(tracker.pending_ <= 8, "private replay pending is in one through eight");
    if (tracker.config_.windowSamples == 2 || tracker.config_.windowSamples == 3)
        tinyPendingSeen[tracker.config_.windowSamples - 2][tracker.pending_ - 1] = true;
    for (std::size_t lag = 1; lag + 3 <= tracker.maximumLag_ + 1; lag += 4) {
        const auto newestAge = tracker.pending_ + lag;
        const auto oldestAge = newestAge + tracker.config_.windowSamples;
        check(newestAge < tracker.history_.size() && oldestAge < tracker.history_.size(),
              "four-lag first-lane ages remain strictly within history even at tiny windows");
        check(tracker.pending_ + lag + 3 + tracker.config_.windowSamples < tracker.history_.size(),
              "four-lag last-lane complete old age fits the retained history");
    }
}
void push(Original& a, Candidate& b, double value, bool fullState) {
    clearFlags(); monitoring = true; const auto ar = a.push(value); const auto af = flags(); monitoring = false;
    clearFlags(); monitoring = true; const auto br = b.push(value); const auto bf = flags(); monitoring = false;
    check(af == bf, "same complete-push exception flags"); resultEqual(ar, br);
    check(a.pending_ == b.pending_ && b.pending_ <= 7, "same pending bound"); ++pendingSeen[b.pending_];
    historyGeometry(b);
#if defined(DSP_LAB_INTERLEAVE_TEST_CORRUPT) && DSP_LAB_INTERLEAVE_TEST_CORRUPT
    if (currentFrame == 21 && b.nonzeroPairs_.size() > 4) b.differences_.low[4] = 0x1p-100;
#endif
    if (fullState) stateEqual(a, b);
}
void flush(Original& a, Candidate& b) {
    clearFlags(); monitoring = true; a.flushPendingLagSums(); const auto af = flags(); monitoring = false;
    clearFlags(); monitoring = true; b.flushPendingLagSums(); const auto bf = flags(); monitoring = false;
    check(af == bf, "same explicit-flush exception flags"); stateEqual(a, b);
}
void queriesEqual(const Original& a, const Candidate& b) {
    for (std::size_t lag = 0; lag <= a.maximumLag() + 2; ++lag) {
        clearFlags(); monitoring = true; const double av = a.differenceAtLag(lag); const auto af = flags(); monitoring = false;
        clearFlags(); monitoring = true; const double bv = b.differenceAtLag(lag); const auto bf = flags(); monitoring = false;
        exact(av, bv, "current query", lag); check(af == bf, "same current-query exception flags");
        exact(a.normalizedDifferenceAtLag(lag), b.normalizedDifferenceAtLag(lag), "published curve query", lag);
        ++queries;
    }
    // Reference queries are immutable; direct original-owner equality after
    // candidate queries witnesses that no pending state was materialized.
    stateEqual(a, b);
}
struct Environment {
    std::fenv_t saved{};
#if defined(__aarch64__)
    std::uint64_t fpcr = 0, fpsr = 0, nearest = 0;
#elif defined(__SSE__)
    unsigned csr = 0, nearest = 0;
#endif
    Environment() {
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr" : "=r"(fpcr)); __asm__ volatile("mrs %0,fpsr" : "=r"(fpsr));
#elif defined(__SSE__)
        csr = _mm_getcsr();
#endif
        check(std::feholdexcept(&saved) == 0 && std::fesetround(FE_TONEAREST) == 0, "masked nearest environment");
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr" : "=r"(nearest));
#elif defined(__SSE__)
        nearest = _mm_getcsr();
#endif
    }
    void select(int fz) {
#if defined(__aarch64__)
        const auto value = (nearest & ~(std::uint64_t(1) << 24)) | (std::uint64_t(fz) << 24);
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(value) : "memory");
        std::uint64_t actual; __asm__ volatile("mrs %0,fpcr" : "=r"(actual)); check(actual == value, "actual ARM FZ scope");
#elif defined(__SSE__)
        const auto value = (nearest & ~((1u << 15) | (1u << 6))) | (unsigned(fz) << 15);
        _mm_setcsr(value); check(_mm_getcsr() == value, "actual SSE FTZ scope, DAZ off");
#else
        (void)fz;
#endif
    }
    ~Environment() {
        (void)std::fesetenv(&saved);
#if defined(__aarch64__)
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(fpcr) : "memory");
        __asm__ volatile("msr fpsr,%0" :: "r"(fpsr) : "memory");
#elif defined(__SSE__)
        _mm_setcsr(csr);
#endif
    }
};
void exercise(std::size_t window, int scenario, bool full, bool odd = false) {
    rt::RollingYinConfig cfg; cfg.sampleRate = full ? 44100. : 8000.;
    cfg.minHz = full ? 65. : odd ? 520. : 500.; cfg.maxHz = full ? 1000. : 2000.;
    cfg.windowSamples = window; cfg.estimateCadence = 29; cfg.silenceRms = 1.e-7;
    Original a; Candidate b; a.prepare(cfg); b.prepare(cfg); stateEqual(a, b);
    const auto required = a.requiredHistorySamples();
    const auto count = required + (full ? 768 : 320);
    std::uint32_t random = 913; std::uint64_t firstReady = 0;
    for (std::size_t frame = 0; frame < count; ++frame) {
        currentFrame = frame; random = 1664525u * random + 1013904223u;
        double x = double(int(random >> 16) - 32768) * 0x1p-19;
        if (scenario == 1) x = .125 * std::sin(.173 * double(frame));
        if (scenario == 2) x = frame % 3 ? 0x1p-520 : -0x1p-530;
        if (scenario == 3) x = frame % 5 == 0 ? .5 : frame % 5 == 1 ? -0x1p-40 : 0.;
        if (scenario == 4 && frame == required + 5) x = std::numeric_limits<double>::quiet_NaN();
        if (scenario == 4 && frame == required + 11) x = std::numeric_limits<double>::infinity();
        if (!full && frame > required + 128) x = 0.;
        if (full) x = .1 * std::sin(6.2831853071795864769 * 800. * double(frame) / cfg.sampleRate)
                       + .025 * std::cos(6.2831853071795864769 * 1600. * double(frame) / cfg.sampleRate);
        push(a, b, x, true);
        if (a.result().ready && !firstReady) firstReady = a.result().samplesSeen;
        if (!full || a.result().updated || frame % 29 == 0 || b.write_ < 8) queriesEqual(a, b);
        if (b.pending_ && (!forcedSeen[b.pending_ - 1] || frame % 127 == 0)) {
            const auto length = b.pending_; auto ac = clone(a); auto bc = clone(b);
            flush(ac, bc); ++forcedSeen[length - 1];
            for (std::size_t lag = 0; lag <= a.maximumLag() + 1; ++lag)
                exact(b.differenceAtLag(lag), bc.differenceAtLag(lag), "current query versus selected materialization", lag);
            stateEqual(a, b);
        }
        if (frame == required + 3) {
            Original movedA(std::move(a)); Candidate movedB(std::move(b));
            check(!a.prepared() && !b.prepared(), "move leaves both sources unprepared");
            a = std::move(movedA); b = std::move(movedB);
            check(!movedA.prepared() && !movedB.prepared(), "move assignment leaves sources unprepared"); stateEqual(a, b);
        }
    }
    if (scenario != 4) check(firstReady == required, "same exact first readiness sample");
    auto beforeA = clone(a); auto beforeB = clone(b); auto invalid = cfg; invalid.sampleRate = 0.;
    bool rejectedA = false, rejectedB = false;
    try { a.prepare(invalid); } catch (const std::invalid_argument&) { rejectedA = true; }
    try { b.prepare(invalid); } catch (const std::invalid_argument&) { rejectedB = true; }
    check(rejectedA && rejectedB, "invalid prepare rejected transactionally");
    stateEqual(a, beforeA); stateEqual(b, beforeB); stateEqual(a, b);
    monitoring = true; a.reset(); b.reset(); monitoring = false; stateEqual(a, b);
    check(!a.ready() && !b.ready() && b.pending_ == 0 && b.result().samplesSeen == 0, "reset clears complete publication/pending state");
}
void forcedEight(std::size_t window = 31, bool odd = false) {
    rt::RollingYinConfig cfg; cfg.sampleRate = 8000; cfg.minHz = odd ? 520. : 500.; cfg.maxHz = 2000;
    cfg.windowSamples = window; cfg.estimateCadence = 29;
    Original a; Candidate b; a.prepare(cfg); b.prepare(cfg);
    for (std::size_t n = 0; n < a.requiredHistorySamples(); ++n) {
        currentFrame = n; push(a, b, .125 * std::sin(.173 * double(n)), false);
    }
    check(a.pending_ == 0 && a.sinceEstimate_ == 0, "first publication flush is an exact batch origin");
    auto priorA = clone(a); auto priorB = clone(b);
    for (std::size_t n = 0; n < 8; ++n) {
        currentFrame = n; push(a, b, .0625 * std::cos(.227 * double(n)), true);
    }
    check(a.pending_ == 0 && b.pending_ == 0, "automatic full-eight replay completed");
    auto stagedA = clone(a); auto stagedB = clone(b);
    // Recreate the exact pre-replay state at eight: live history/energy/results
    // are already the post-push values, only lag storage and pending differ.
    stagedA.differences_ = priorA.differences_; stagedB.differences_ = priorB.differences_;
    stagedA.nonzeroPairs_ = priorA.nonzeroPairs_; stagedB.nonzeroPairs_ = priorB.nonzeroPairs_;
    stagedA.pending_ = stagedB.pending_ = 8;
    historyGeometry(stagedB);
    flush(stagedA, stagedB); stateEqual(a, stagedA); stateEqual(b, stagedB); ++forcedSeen[7];
}
void drift() {
    // Same procedural stream as the existing independent mathematical contract.
    // That contract is also compiled unchanged except for its owner alias.
    rt::RollingYinConfig cfg; cfg.sampleRate = 8000.; cfg.minHz = 125.; cfg.maxHz = 1000.;
    cfg.windowSamples = 127; cfg.estimateCadence = 13; cfg.silenceRms = 1.e-14;
    Original a; Candidate b; a.prepare(cfg); b.prepare(cfg);
    for (std::size_t n = 0; n < 150000; ++n) {
        currentFrame = n;
        const double x = n < 50000 ? .8 * std::sin(.171 * double(n)) + .13 * std::cos(.071 * double(n))
            : n < 100000 ? .25 + 1.e-10 * std::sin(6.2831853071795864769 * 250. * double(n) / cfg.sampleRate) : .25;
        push(a, b, x, n % 997 == 0 || n + 1 == 150000);
        if (n % 997 == 0) queriesEqual(a, b);
        if (n > 100300 && a.result().updated) check(!a.result().voiced && !b.result().voiced, "constant drift tail remains unvoiced");
    }
    flush(a, b); stateEqual(a, b);
}
} // namespace

void* operator new(std::size_t n) { if (monitoring) ++allocations; if (auto* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { if (monitoring && p) ++frees; std::free(p); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

int main() {
    require(Candidate::requestedReplayOrder == rt::RollingYinReplayOrder::interleaved4,
            "the fixture exercises the explicitly requested interleaved policy");
    const auto rounding = std::fegetround();
#if defined(__aarch64__)
    std::uint64_t originalFpcr, originalFpsr;
    __asm__ volatile("mrs %0,fpcr" : "=r"(originalFpcr)); __asm__ volatile("mrs %0,fpsr" : "=r"(originalFpsr));
    constexpr int armScopes = 2;
#else
    constexpr int armScopes = 0;
#endif
#if defined(__SSE__)
    const auto originalCsr = _mm_getcsr();
#endif
#if defined(__aarch64__) || defined(__SSE__)
    constexpr int scopes = 2;
#else
    constexpr int scopes = 1;
#endif
    {
        Environment environment;
        for (int fz = 0; fz < scopes; ++fz) {
            environment.select(fz);
            for (std::size_t window : {std::size_t(2), std::size_t(3), std::size_t(7), std::size_t(8), std::size_t(31)})
                for (int scenario = 0; scenario < 5; ++scenario) exercise(window, scenario, false);
            exercise(2, 3, false, true); exercise(3, 2, false, true);
            exercise(704, 0, true); forcedEight();
            for (std::size_t window : {std::size_t(2), std::size_t(3)}) {
                forcedEight(window); forcedEight(window, true);
            }
            drift();
        }
    }
    check(std::fegetround() == rounding, "caller rounding restored");
#if defined(__aarch64__)
    std::uint64_t finalFpcr, finalFpsr;
    __asm__ volatile("mrs %0,fpcr" : "=r"(finalFpcr)); __asm__ volatile("mrs %0,fpsr" : "=r"(finalFpsr));
    check(finalFpcr == originalFpcr && finalFpsr == originalFpsr, "caller FPCR/FPSR restored exactly");
#elif defined(__SSE__)
    check(_mm_getcsr() == originalCsr, "caller MXCSR restored exactly");
#endif
    for (auto value : pendingSeen) check(value > 0, "every pending length zero through seven observed");
    for (auto value : forcedSeen) check(value > 0, "every explicit flush length one through eight observed");
    for (const auto& window : tinyPendingSeen)
        for (bool value : window) check(value, "tiny windows two/three each cover private pending one through eight");
    check(maximumLagParitySeen[0] && maximumLagParitySeen[1], "odd and even maximum lag geometries observed");
    check(allocations == 0 && frees == 0, "processing/query/flush/reset allocation and free counts");
    const auto processingAllocations = allocations, processingFrees = frees;
    monitoring = true; void* witness = ::operator new(32); ::operator delete(witness); monitoring = false;
    check(allocations == processingAllocations + 1 && frees == processingFrees + 1, "allocation positive control");
    std::printf("{\"checks\":%llu,\"failures\":%llu,\"queries\":%llu,\"pending_seen\":[",
        static_cast<unsigned long long>(checks), static_cast<unsigned long long>(failures), static_cast<unsigned long long>(queries));
    for (int i = 0; i < 8; ++i) std::printf("%s%s", i ? "," : "", pendingSeen[i] ? "true" : "false");
    std::printf("],\"forced_flush_seen\":[");
    for (int i = 0; i < 8; ++i) std::printf("%s%s", i ? "," : "", forcedSeen[i] ? "true" : "false");
    std::printf("],\"tiny_window_pending_seen\":[");
    for (int w = 0; w < 2; ++w) {
        std::printf("%s[", w ? "," : "");
        for (int p = 0; p < 8; ++p) std::printf("%s%s", p ? "," : "", tinyPendingSeen[w][p] ? "true" : "false");
        std::printf("]");
    }
    std::printf("],\"full_rate\":44100,\"full_window\":704,\"full_cadence\":29,\"drift_samples\":150000,"
        "\"requested_backend\":%d,\"compiled_backend\":%d,\"requested_replay\":%d,\"compiled_replay\":%d,\"native_arm_fz_scopes\":%d,\"environment_scopes\":%d,"
        "\"candidate_bytes\":%zu,\"candidate_alignment\":%zu,\"original_bytes\":%zu,\"original_alignment\":%zu,"
        "\"processing_allocations\":%llu,\"processing_frees\":%llu}\n",
        int(Candidate::requestedBackend), int(Candidate::compiledBackend()),
        int(Candidate::requestedReplayOrder), int(Candidate::compiledReplayOrder()), armScopes, scopes,
        sizeof(Candidate), alignof(Candidate), sizeof(Original), alignof(Original),
        static_cast<unsigned long long>(processingAllocations), static_cast<unsigned long long>(processingFrees));
    return failures ? 1 : 0;
}

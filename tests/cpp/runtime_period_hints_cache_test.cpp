// SPDX-License-Identifier: MIT
// Exact, synthetic cache31 kernel/control probe. No audio I/O or timing.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <type_traits>

#ifndef DSP_LAB_CROSSING_REFERENCE_HEADER
#error "Define DSP_LAB_CROSSING_REFERENCE_HEADER as the frozen v29 header path"
#endif
// Dependencies are included above. Only this test sees implementation state;
// the frozen reference header's bytes are neither copied nor patched here.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#define dsp_lab dsp_lab_crossing31_reference
#include DSP_LAB_CROSSING_REFERENCE_HEADER
#undef dsp_lab
#undef DSP_LAB_RUNTIME_PERIOD_HINTS_HPP
#include <dsp_lab/runtime_period_hints.hpp>
#undef private

#if defined(__GNUC__) || defined(__clang__)
#define CROSSING_NOINLINE __attribute__((noinline))
#else
#define CROSSING_NOINLINE
#endif

namespace {
namespace old = dsp_lab_crossing31_reference::runtime;
namespace now = dsp_lab::runtime;
#if defined(__GNUC__) && !defined(__clang__)
constexpr bool verificationUsesScratch = false;
constexpr const char* verificationBackend = "literal-gcc-fallback";
#else
constexpr bool verificationUsesScratch = true;
constexpr const char* verificationBackend = "cached";
#endif
using OldPush = const old::CrossingPeriodResult& (old::CrossingPeriodHints::*)(double) noexcept;
using CurrentPush = const now::CrossingPeriodResult& (now::CrossingPeriodHints::*)(double) noexcept;
static_assert(std::is_same<decltype(&old::CrossingPeriodHints::push), OldPush>::value, "frozen push signature");
static_assert(std::is_same<decltype(&now::CrossingPeriodHints::push), CurrentPush>::value, "old push remains unambiguous");
static_assert(sizeof(old::CrossingPeriodHints) == sizeof(now::CrossingPeriodHints), "class size unchanged");
static_assert(alignof(old::CrossingPeriodHints) == alignof(now::CrossingPeriodHints), "class alignment unchanged");
static_assert(sizeof(old::CrossingPeriodConfig) == sizeof(now::CrossingPeriodConfig), "config size unchanged");
static_assert(sizeof(old::CrossingPeriodResult) == sizeof(now::CrossingPeriodResult), "result size unchanged");
static_assert(!std::is_copy_constructible<now::CrossingPeriodHints>::value &&
              !std::is_move_constructible<now::CrossingPeriodHints>::value, "ownership unchanged");

bool trackMemory = false, failNextAllocation = false;
std::size_t allocationCalls = 0, deallocationCalls = 0, failedAllocationCalls = 0;
const char* activeCase = "startup";
const char* activeRole = "control";
std::size_t activeSample = 0, activeCandidate = 8;
bool environmentSaved = false;
#if defined(__aarch64__)
std::uint64_t savedControl = 0, savedStatus = 0;
CROSSING_NOINLINE std::uint64_t readControl() noexcept {
    std::uint64_t value; __asm__ volatile("mrs %0, fpcr" : "=r"(value) : : "memory"); return value;
}
CROSSING_NOINLINE std::uint64_t readStatus() noexcept {
    std::uint64_t value; __asm__ volatile("mrs %0, fpsr" : "=r"(value) : : "memory"); return value;
}
CROSSING_NOINLINE void writeControl(std::uint64_t value) noexcept {
    __asm__ volatile("msr fpcr, %0\n\tisb" : : "r"(value) : "memory");
}
CROSSING_NOINLINE void writeStatus(std::uint64_t value) noexcept {
    __asm__ volatile("msr fpsr, %0" : : "r"(value) : "memory");
}
#else
std::fenv_t savedEnvironment{};
#endif

void restoreEnvironment() noexcept {
    if (!environmentSaved) return;
#if defined(__aarch64__)
    writeControl(savedControl); writeStatus(savedStatus);
#else
    (void) std::fesetenv(&savedEnvironment);
#endif
}
[[noreturn]] void fail(const char* field, std::uint64_t expected = 0, std::uint64_t actual = 0) {
    trackMemory = false;
    std::fprintf(stderr, "FAIL case=%s sample=%zu role=%s candidate=%zu field=%s expected=0x%016llx actual=0x%016llx\n",
                 activeCase, activeSample, activeRole, activeCandidate, field,
                 static_cast<unsigned long long>(expected), static_cast<unsigned long long>(actual));
    restoreEnvironment();
    std::exit(1);
}
void require(bool condition, const char* field) { if (!condition) fail(field); }
std::uint64_t bits(double value) noexcept {
    static_assert(sizeof(value) == sizeof(std::uint64_t), "binary64 probe required");
    std::uint64_t result; std::memcpy(&result, &value, sizeof(result)); return result;
}
double number(std::uint64_t value) noexcept {
    double result; std::memcpy(&result, &value, sizeof(result)); return result;
}
struct Counters {
    std::size_t pushCalls = 0, stateChecks = 0, candidateChecks = 0, doubleChecks = 0, fpChecks = 0;
    std::size_t crossingEvents = 0, readyCandidates = 0, multipleCandidates = 0, wraps = 0, expirations = 0;
    std::size_t scratchPositiveCases = 0, mixedScratchPositiveCases = 0, shortFitsCandidates = 0;
    std::size_t fallbackChecks = 0, verifierCases = 0, failureControls = 0;
    std::size_t allocationPositiveControls = 0, processingAllocationCalls = 0, processingDeallocationCalls = 0;
    std::size_t fzPasses = 0;
} counts;
void equalDouble(double a, double b, const char* field) {
    ++counts.doubleChecks;
    if (bits(a) != bits(b)) fail(field, bits(a), bits(b));
}
#define EQ_FIELD(field) do { if (a.field != b.field) fail(#field, static_cast<std::uint64_t>(a.field), static_cast<std::uint64_t>(b.field)); } while (false)
#define EQ_DOUBLE(field) equalDouble(a.field, b.field, #field)
template<class A, class B> void equalConfig(const A& a, const B& b) {
    EQ_DOUBLE(sampleRate); EQ_DOUBLE(minHz); EQ_DOUBLE(maxHz); EQ_DOUBLE(maxCrossingHz);
    EQ_DOUBLE(center); EQ_DOUBLE(hysteresis);
    if (static_cast<int>(a.polarity) != static_cast<int>(b.polarity)) fail("config.polarity");
    EQ_FIELD(intervalHistory); EQ_FIELD(requiredIntervals); EQ_DOUBLE(relativeIntervalTolerance);
    EQ_DOUBLE(periodBoundToleranceSamples); EQ_FIELD(maxPeriodMultiple); EQ_FIELD(verifyWaveform);
    EQ_DOUBLE(comparisonPeriods); EQ_FIELD(minComparisonPairs); EQ_FIELD(maxComparisonPairs); EQ_FIELD(maxHistorySamples);
}
template<class A, class B> void equalCandidate(const A& a, const B& b) {
    ++counts.candidateChecks;
    EQ_DOUBLE(periodSamples); EQ_DOUBLE(frequencyHz); EQ_FIELD(periodMultiple); EQ_FIELD(supportingIntervals);
    EQ_FIELD(crossingSupported); EQ_DOUBLE(crossingConfidence); EQ_FIELD(requiredComparisonPairs);
    EQ_FIELD(comparedPairs); EQ_FIELD(requiredHistorySamples); EQ_FIELD(waveformReady);
    EQ_DOUBLE(normalizedDifference); EQ_DOUBLE(waveformConfidence);
}
template<class A, class B> void equalResult(const A& a, const B& b) {
    EQ_FIELD(updated); EQ_FIELD(crossingDetected); EQ_FIELD(samplesSeen); EQ_FIELD(crossingEndingSample);
    EQ_DOUBLE(crossingFraction); EQ_DOUBLE(lastIntervalSamples); EQ_DOUBLE(meanIntervalSamples);
    EQ_DOUBLE(relativeIntervalSpread); EQ_FIELD(intervalCount); EQ_FIELD(candidateCount);
    // Inactive candidates are included: NaN payloads and signed zeros matter.
    for (std::size_t i = 0; i < 8; ++i) { activeCandidate = i; equalCandidate(a.candidates[i], b.candidates[i]); }
    activeCandidate = 8;
}
template<class A, class B> void equalState(const A& a, const B& b, const char* role) {
    activeRole = role; ++counts.stateChecks;
    equalConfig(a.config_, b.config_); equalResult(a.result_, b.result_);
    if (a.ring_.size() != b.ring_.size()) fail("ring.size");
    if (a.ring_.capacity() != b.ring_.capacity()) fail("ring.capacity");
    for (std::size_t i = 0; i < a.ring_.size(); ++i) equalDouble(a.ring_[i], b.ring_[i], "ring.value");
    for (std::size_t i = 0; i < 64; ++i) equalDouble(a.intervals_[i], b.intervals_[i], "intervals.value");
    EQ_DOUBLE(minimumPeriod_); EQ_DOUBLE(maximumPeriod_); EQ_DOUBLE(minimumCrossingPeriod_);
    EQ_DOUBLE(safeMagnitude_); EQ_DOUBLE(previous_); EQ_DOUBLE(previousFraction_); EQ_DOUBLE(pendingFraction_);
    EQ_FIELD(write_); EQ_FIELD(intervalWrite_); EQ_FIELD(intervalCount_); EQ_FIELD(sinceCrossing_);
    EQ_FIELD(sinceConfirmation_); EQ_FIELD(pendingAge_); EQ_FIELD(expirySamples_); EQ_FIELD(prepared_);
    EQ_FIELD(havePrevious_); EQ_FIELD(armed_); EQ_FIELD(pending_); EQ_FIELD(haveCrossing_);
    if (a.prepared() != b.prepared() || a.historyCapacity() != b.historyCapacity()) fail("public.storage");
    equalResult(a.result(), b.result());
}
#undef EQ_FIELD
#undef EQ_DOUBLE

struct Boundary { std::uint64_t control = 0, status = 0; int exceptions = 0; };
std::uint64_t selectedControl = 0;
void startBoundary(std::uint64_t seed) noexcept {
#if defined(__aarch64__)
    writeStatus(seed);
#else
    (void) std::feclearexcept(FE_ALL_EXCEPT);
    if (seed) (void) std::feraiseexcept(FE_INEXACT);
#endif
}
Boundary endBoundary() noexcept {
    Boundary b;
#if defined(__aarch64__)
    b.control = readControl(); b.status = readStatus();
#else
    b.control = static_cast<std::uint64_t>(std::fegetround());
    b.status = static_cast<std::uint64_t>(std::fetestexcept(FE_ALL_EXCEPT));
#endif
    b.exceptions = std::fetestexcept(FE_ALL_EXCEPT); return b;
}
template<class Function> CROSSING_NOINLINE Boundary operation(Function function, std::uint64_t seed = 0) {
    startBoundary(seed); function(); return endBoundary();
}
void equalBoundary(const Boundary& a, const Boundary& b, const char* role) {
    activeRole = role; ++counts.fpChecks;
    if (a.control != selectedControl || b.control != selectedControl) fail("FP.control.changed", selectedControl, b.control);
    if (a.status != b.status) fail("FP.status", a.status, b.status);
    if (a.exceptions != b.exceptions) fail("FP.exceptions", static_cast<std::uint64_t>(a.exceptions), static_cast<std::uint64_t>(b.exceptions));
}
old::CrossingPeriodConfig referenceConfig(const now::CrossingPeriodConfig& c) {
    old::CrossingPeriodConfig r;
#define COPY(field) r.field = c.field
    COPY(sampleRate); COPY(minHz); COPY(maxHz); COPY(maxCrossingHz); COPY(center); COPY(hysteresis);
    r.polarity = static_cast<old::CrossingPolarity>(static_cast<int>(c.polarity));
    COPY(intervalHistory); COPY(requiredIntervals); COPY(relativeIntervalTolerance); COPY(periodBoundToleranceSamples);
    COPY(maxPeriodMultiple); COPY(verifyWaveform); COPY(comparisonPeriods); COPY(minComparisonPairs);
    COPY(maxComparisonPairs); COPY(maxHistorySamples);
#undef COPY
    return r;
}
constexpr std::uint64_t sentinelNewest = UINT64_C(0x7ff80000c0310001);
constexpr std::uint64_t sentinelDelayed = UINT64_C(0xfff80000c0310002);
void fillScratch(std::vector<now::CrossingVerificationPair>& storage) {
    for (auto& pair : storage) { pair.newest = number(sentinelNewest); pair.delayed = number(sentinelDelayed); }
}
bool sentinel(const now::CrossingVerificationPair& pair) {
    return bits(pair.newest) == sentinelNewest && bits(pair.delayed) == sentinelDelayed;
}
void guards(const std::vector<now::CrossingVerificationPair>& storage, const char* role) {
    activeRole = role; require(sentinel(storage.front()) && sentinel(storage.back()), "scratch.canary");
}
struct Fixture {
    old::CrossingPeriodHints reference;
    now::CrossingPeriodHints ordinary, cached, nullView, shortView, mixed;
    std::vector<now::CrossingVerificationPair> cacheStorage, shortStorage, mixedStorage;
    now::CrossingVerificationScratch cache{}, shortScratch{}, mixedScratch{};
    std::size_t previousCandidates = 0;
    Fixture(const now::CrossingPeriodConfig& config, const char* name, bool prepare = true)
        : cacheStorage(config.maxComparisonPairs + 2), shortStorage(config.maxComparisonPairs + 2),
          mixedStorage(config.maxComparisonPairs + 2) {
        activeCase = name; activeSample = 0;
        fillScratch(cacheStorage); fillScratch(shortStorage); fillScratch(mixedStorage);
        cache = {cacheStorage.data() + 1, config.maxComparisonPairs};
        shortScratch = {shortStorage.data() + 1, config.maxComparisonPairs - 1};
        mixedScratch = {mixedStorage.data() + 1, config.maxComparisonPairs};
        if (prepare) {
            const auto rc = referenceConfig(config);
            const auto boundary = operation([&] { reference.prepare(rc); });
            equalBoundary(boundary, operation([&] { ordinary.prepare(config); }), "default.prepare");
            equalBoundary(boundary, operation([&] { cached.prepare(config); }), "cached.prepare");
            equalBoundary(boundary, operation([&] { nullView.prepare(config); }), "null.prepare");
            equalBoundary(boundary, operation([&] { shortView.prepare(config); }), "short.prepare");
            equalBoundary(boundary, operation([&] { mixed.prepare(config); }), "mixed.prepare");
        }
        compare();
    }
    void compare() {
        equalState(reference, ordinary, "default"); equalState(reference, cached, "cached");
        equalState(reference, nullView, "null"); equalState(reference, shortView, "short"); equalState(reference, mixed, "mixed");
        guards(cacheStorage, "cached"); guards(mixedStorage, "mixed"); guards(shortStorage, "short");
        for (const auto& pair : shortStorage) { ++counts.fallbackChecks; require(sentinel(pair), "short.view.must.not.write"); }
    }
    void step(double sample, std::size_t index) {
        activeSample = index; const std::uint64_t seed = (index & 1) ? UINT64_C(0x80) : 0;
        const auto boundary = operation([&] { (void) reference.push(sample); }, seed);
        equalBoundary(boundary, operation([&] { (void) ordinary.push(sample); }, seed), "default.push");
        equalBoundary(boundary, operation([&] { (void) cached.pushWithVerificationScratch(sample, cache); }, seed), "cached.push");
        equalBoundary(boundary, operation([&] { (void) nullView.pushWithVerificationScratch(sample, {nullptr, cache.capacity}); }, seed), "null.push");
        equalBoundary(boundary, operation([&] { (void) shortView.pushWithVerificationScratch(sample, shortScratch); }, seed), "short.push");
        equalBoundary(boundary, operation([&] {
            switch (index % 4) {
            case 0: (void) mixed.push(sample); break;
            case 1: (void) mixed.pushWithVerificationScratch(sample, mixedScratch); break;
            case 2: (void) mixed.pushWithVerificationScratch(sample, {nullptr, cache.capacity}); break;
            default: (void) mixed.pushWithVerificationScratch(sample, shortScratch); break;
            }
        }, seed), "mixed.push");
        counts.pushCalls += 6;
#if defined(DSP_LAB_TEST_CORRUPT_CROSSING_TRACE) && DSP_LAB_TEST_CORRUPT_CROSSING_TRACE
        if (index == 17 && std::strcmp(activeCase, "chronology") == 0)
            cached.result_.candidates[7].normalizedDifference = number(bits(cached.result_.candidates[7].normalizedDifference) ^ UINT64_C(1));
#endif
        compare();
        const auto& r = reference.result();
        counts.crossingEvents += r.crossingDetected ? 1 : 0;
        if (r.updated) for (std::size_t i = 0; i < r.candidateCount; ++i) {
            counts.readyCandidates += r.candidates[i].waveformReady ? 1 : 0;
            counts.multipleCandidates += r.candidates[i].periodMultiple > 1 ? 1 : 0;
            // The short view fits this candidate, yet the configured-max rule
            // must still choose the complete literal path and leave it intact.
            counts.shortFitsCandidates += r.candidates[i].comparedPairs != 0 &&
                r.candidates[i].requiredComparisonPairs < shortScratch.capacity ? 1 : 0;
        }
        counts.wraps += !reference.ring_.empty() && reference.write_ == 0 && r.samplesSeen != 0 ? 1 : 0;
        counts.expirations += r.updated && !r.crossingDetected && r.candidateCount == 0 && previousCandidates != 0 ? 1 : 0;
        previousCandidates = r.candidateCount;
    }
    void reset() {
        const auto boundary = operation([&] { reference.reset(); });
        equalBoundary(boundary, operation([&] { ordinary.reset(); }), "default.reset");
        equalBoundary(boundary, operation([&] { cached.reset(); }), "cached.reset");
        equalBoundary(boundary, operation([&] { nullView.reset(); }), "null.reset");
        equalBoundary(boundary, operation([&] { shortView.reset(); }), "short.reset");
        equalBoundary(boundary, operation([&] { mixed.reset(); }), "mixed.reset");
        previousCandidates = 0; compare();
    }
    void finish(bool mustUseCache, bool mustUseMixed = false) {
        bool touched = false, mixedTouched = false;
        for (std::size_t i = 1; i + 1 < cacheStorage.size(); ++i) touched = touched || !sentinel(cacheStorage[i]);
        for (std::size_t i = 1; i + 1 < mixedStorage.size(); ++i) mixedTouched = mixedTouched || !sentinel(mixedStorage[i]);
        if (mustUseCache && verificationUsesScratch) require(touched, "cached.storage.positive.control");
        else require(!touched && !mixedTouched, "fallback.disabled.or.unprepared.scratch.untouched");
        if (mustUseMixed && verificationUsesScratch) require(mixedTouched, "mixed.storage.positive.control");
        counts.scratchPositiveCases += touched ? 1 : 0;
        counts.mixedScratchPositiveCases += mixedTouched ? 1 : 0;
    }
};

void beginProcessing() { allocationCalls = deallocationCalls = 0; trackMemory = true; }
void endProcessing() {
    trackMemory = false;
    counts.processingAllocationCalls += allocationCalls; counts.processingDeallocationCalls += deallocationCalls;
    require(allocationCalls == 0 && deallocationCalls == 0, "processing.allocated.or.freed");
}
std::uint32_t randomBits(std::uint32_t& state) noexcept { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
void chronology() {
    const auto crossingBefore = counts.crossingEvents, readyBefore = counts.readyCandidates;
    const auto multipleBefore = counts.multipleCandidates, wrapsBefore = counts.wraps;
    const auto expiryBefore = counts.expirations, shortFitsBefore = counts.shortFitsCandidates;
    now::CrossingPeriodConfig config;
    config.sampleRate = 44100.; config.hysteresis = .015; config.maxPeriodMultiple = 8;
    config.periodBoundToleranceSamples = .15; config.minComparisonPairs = 7; config.maxComparisonPairs = 97;
    config.comparisonPeriods = .47;
    Fixture f(config, "chronology");
    std::uint32_t random = 0x31c0ffeeu;
    constexpr double pi = 3.1415926535897932384626433832795;
    beginProcessing();
    for (std::size_t n = 0; n < 3200; ++n) {
        double sample = 0.;
        if (n < 800) sample = .25 * std::sin(2. * pi * 800. * static_cast<double>(n) / config.sampleRate - .7);
        else if (n < 1400) sample = .21 * std::sin(2. * pi * 220. * static_cast<double>(n) / config.sampleRate + .3);
        else if (n < 1600) sample = (static_cast<double>(randomBits(random)) / 4294967296. - .5) * .5;
        else if (n >= 1800 && n < 2500) {
            const double phase = 2. * pi * 311.7 * static_cast<double>(n) / config.sampleRate;
            sample = .18 * std::sin(phase) + .04 * std::sin(2. * phase + .2);
        }
        if (n == 1700) sample = std::numeric_limits<double>::quiet_NaN();
        if (n == 1750) sample = std::numeric_limits<double>::infinity();
        if (n == 1800) f.reset();
        f.step(sample, n);
    }
    endProcessing(); f.finish(true, true);
    require(counts.crossingEvents - crossingBefore > 20 && counts.readyCandidates - readyBefore > 10 &&
            counts.multipleCandidates - multipleBefore > 10, "chronology.coverage");
    require(counts.wraps - wrapsBefore > 1 && counts.expirations - expiryBefore > 0, "wrap.and.expiry.coverage");
    require(counts.shortFitsCandidates > shortFitsBefore, "short.fallback.fits.actual.candidate.control");
}
void tinyAndEntryControls() {
    now::CrossingPeriodConfig config; config.sampleRate = 8000.; config.minHz = 500.; config.maxHz = 1000.;
    config.maxCrossingHz = 4000.; config.minComparisonPairs = config.maxComparisonPairs = 2;
    config.maxPeriodMultiple = 8; config.hysteresis = .03;
    {
        Fixture f(config, "tiny-two-pairs"); beginProcessing();
        for (std::size_t n = 0; n < 96; ++n) f.step((n % 8 < 4) ? -.2 : .2, n);
        endProcessing(); f.finish(true);
        f.reference.result_.samplesSeen = std::numeric_limits<std::uint64_t>::max();
        f.ordinary.result_.samplesSeen = f.cached.result_.samplesSeen = f.nullView.result_.samplesSeen =
            f.shortView.result_.samplesSeen = f.mixed.result_.samplesSeen = std::numeric_limits<std::uint64_t>::max();
        beginProcessing(); f.step(.125, 96); endProcessing();
        require(f.reference.result().samplesSeen == 1, "counter.rollover.resets.then.accepts");
    }
    {
        Fixture f(config, "unprepared", false); beginProcessing();
        f.step(.1, 0); f.step(std::numeric_limits<double>::quiet_NaN(), 1);
        endProcessing(); f.finish(false);
    }
    {
        config.verifyWaveform = false;
        Fixture f(config, "verification-disabled"); beginProcessing();
        for (std::size_t n = 0; n < 8; ++n) f.step(n < 4 ? -.2 : .2, n);
        endProcessing(); f.finish(false);
    }
}

template<class Hints> void putAge(Hints& hints, std::size_t age, double value) {
    const std::size_t newest = hints.write_ == 0 ? hints.ring_.size() - 1 : hints.write_ - 1;
    hints.ring_[age <= newest ? newest - age : hints.ring_.size() - (age - newest)] = value;
}
void verifierCase(const char* name, std::size_t pairCount, double period, int contents,
                  bool insufficient, bool poisonExtra, bool expectReady, bool expectInvalid) {
    activeCase = name; activeSample = 0; activeRole = "verifier";
    now::CrossingPeriodConfig config; config.sampleRate = 44100.;
    config.minComparisonPairs = config.maxComparisonPairs = pairCount;
    old::CrossingPeriodHints reference; now::CrossingPeriodHints literal, cached;
    reference.prepare(referenceConfig(config)); literal.prepare(config); cached.prepare(config);
    for (std::size_t age = 0; age < reference.ring_.size(); ++age) {
        double value = 0.;
        if (contents == 1) value = .25;
        if (contents == 2) value = static_cast<double>(static_cast<int>((age * 17) % 127) - 63) / 64.;
        if (contents == 3) value = number((age & 1) ? UINT64_C(0x8000000000000001) : UINT64_C(2));
        if (contents == 4) value = (age & 1) ? -std::sqrt(std::numeric_limits<double>::max()) / 32. : std::sqrt(std::numeric_limits<double>::max()) / 32.;
        putAge(reference, age, value); putAge(literal, age, value); putAge(cached, age, value);
    }
    const std::size_t lag = static_cast<std::size_t>(period);
    const std::size_t needed = pairCount + lag + (period > static_cast<double>(lag) ? 1 : 0);
    reference.result_.samplesSeen = literal.result_.samplesSeen = cached.result_.samplesSeen = insufficient ? needed - 1 : reference.ring_.size();
    if (poisonExtra) {
        const double poison = number(UINT64_C(0x7ff0000000000031));
        putAge(reference, pairCount + lag, poison); putAge(literal, pairCount + lag, poison); putAge(cached, pairCount + lag, poison);
    }
    old::CrossingPeriodCandidate a; now::CrossingPeriodCandidate b, c;
    a.periodSamples = b.periodSamples = c.periodSamples = period;
    std::vector<now::CrossingVerificationPair> storage(pairCount + 2); fillScratch(storage);
    const now::CrossingVerificationScratch scratch{storage.data() + 1, pairCount};
    beginProcessing();
    const auto boundary = operation([&] { reference.verify(a); });
    equalBoundary(boundary, operation([&] { literal.verify(b); }), "literal.verify");
    equalBoundary(boundary, operation([&] { cached.verifyCached(c, scratch); }), "cached.verify");
    activeRole = "literal.verify"; equalCandidate(a, b); equalState(reference, literal, "literal.verify");
    activeRole = "cached.verify"; equalCandidate(a, c); equalState(reference, cached, "cached.verify");
    guards(storage, "cached.verify"); endProcessing();
    require(a.waveformReady == expectReady, "verifier.expected.readiness");
    if (expectInvalid) require((boundary.exceptions & FE_INVALID) != 0, "fractional.poison.positive.control");
    else if (poisonExtra) require((boundary.exceptions & FE_INVALID) == 0, "integer.extra.read.guard");
    if (insufficient || !verificationUsesScratch)
        for (const auto& pair : storage) require(sentinel(pair), "fallback.or.insufficient.history.scratch.untouched");
    ++counts.verifierCases;
}
void verifierBoundaries() {
    verifierCase("insufficient", 8, 64.25, 2, true, false, false, false);
    verifierCase("zero-scale", 8, 64., 0, false, false, false, false);
    verifierCase("zero-energy", 8, 64., 1, false, false, false, false);
    verifierCase("integer-poison-guard", 8, 64., 2, false, true, true, false);
    verifierCase("fractional-poison-control", 8, 64.25, 2, false, true, false, true);
    // Subnormal readiness depends on FZ. Exact result/state/flags remain checked.
    activeCase = "tiny-subnormal";
    const bool fz = (selectedControl & (UINT64_C(1) << 24)) != 0;
    verifierCase("tiny-subnormal", 8, 64., 3, false, false, !fz, false);
    verifierCase("safe-large", 8, 64.25, 4, false, false, true, false);
    verifierCase("max-4096-pairs", 4096, 64.25, 2, false, false, true, false);
}

void failureControls() {
    activeCase = "prepare-failures"; activeSample = 0;
    now::CrossingPeriodConfig config; config.sampleRate = 44100.; config.maxComparisonPairs = 31; config.minComparisonPairs = 2;
    old::CrossingPeriodHints reference, control; now::CrossingPeriodHints current;
    reference.prepare(referenceConfig(config)); control.prepare(referenceConfig(config)); current.prepare(config);
    for (std::size_t n = 0; n < 16; ++n) {
        const double x = n < 8 ? -.2 : .2;
        (void) reference.push(x); (void) control.push(x); (void) current.push(x); counts.pushCalls += 3;
    }
    const auto unchanged = [&] {
        equalState(control, reference, "reference.rollback"); equalState(control, current, "current.rollback");
    };
    bool oldThrew = false, newThrew = false;
    auto bad = config; bad.sampleRate = 0.;
    auto boundary = operation([&] {
        try { reference.prepare(referenceConfig(bad)); } catch (const std::invalid_argument&) { oldThrew = true; }
    });
    equalBoundary(boundary, operation([&] {
        try { current.prepare(bad); } catch (const std::invalid_argument&) { newThrew = true; }
    }), "invalid.prepare");
    require(oldThrew && newThrew, "invalid.prepare.control"); unchanged(); ++counts.failureControls;
    bad = config; bad.maxHistorySamples = 4; oldThrew = newThrew = false;
    boundary = operation([&] {
        try { reference.prepare(referenceConfig(bad)); } catch (const std::length_error&) { oldThrew = true; }
    });
    equalBoundary(boundary, operation([&] {
        try { current.prepare(bad); } catch (const std::length_error&) { newThrew = true; }
    }), "length.prepare");
    require(oldThrew && newThrew, "length.prepare.control"); unchanged(); ++counts.failureControls;
    oldThrew = newThrew = false; failedAllocationCalls = 0;
    failNextAllocation = true;
    boundary = operation([&] {
        try { reference.prepare(referenceConfig(config)); } catch (const std::bad_alloc&) { oldThrew = true; }
    });
    require(!failNextAllocation, "reference.badalloc.hook.consumed");
    failNextAllocation = true;
    equalBoundary(boundary, operation([&] {
        try { current.prepare(config); } catch (const std::bad_alloc&) { newThrew = true; }
    }), "badalloc.prepare");
    require(!failNextAllocation && failedAllocationCalls == 2 && oldThrew && newThrew, "replacement.badalloc.control");
    unchanged(); ++counts.failureControls;
    std::vector<now::CrossingVerificationPair> scratchStorage(config.maxComparisonPairs);
    const now::CrossingVerificationScratch scratch{scratchStorage.data(), scratchStorage.size()};
    beginProcessing();
    bool sawReady = false;
    for (std::size_t n = 0; n < 256; ++n) {
        activeSample = n + 16; const double x = n % 64 < 32 ? -.2 : .2;
        const auto boundary = operation([&] { (void) reference.push(x); });
        equalBoundary(boundary, operation([&] { (void) control.push(x); }), "rollback.control.continue");
        equalBoundary(boundary, operation([&] { (void) current.pushWithVerificationScratch(x, scratch); }), "rollback.cached.continue");
        counts.pushCalls += 3; unchanged();
        for (std::size_t i = 0; i < reference.result().candidateCount; ++i)
            sawReady = sawReady || reference.result().candidates[i].waveformReady;
    }
    endProcessing();
    require(reference.result().candidateCount > 0 && sawReady, "rollback.continuation.reaches.waveform.verification");
}
void allocationHookControl() {
    activeCase = "allocation-positive-control";
    void* (*volatile allocate)(std::size_t) = &::operator new;
    void (*volatile deallocate)(void*) = &::operator delete;
    allocationCalls = deallocationCalls = 0; trackMemory = true;
    void* allocation = allocate(8); deallocate(allocation); trackMemory = false;
    require(allocationCalls == 1 && deallocationCalls == 1, "allocation.and.free.hooks.positive.control");
    ++counts.allocationPositiveControls;
}
} // namespace

CROSSING_NOINLINE void* operator new(std::size_t size) {
    if (trackMemory) ++allocationCalls;
    if (failNextAllocation) { failNextAllocation = false; ++failedAllocationCalls; throw std::bad_alloc(); }
    if (void* p = std::malloc(size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
CROSSING_NOINLINE void* operator new[](std::size_t size) { return ::operator new(size); }
CROSSING_NOINLINE void operator delete(void* p) noexcept { if (trackMemory && p) ++deallocationCalls; std::free(p); }
CROSSING_NOINLINE void operator delete[](void* p) noexcept { ::operator delete(p); }
CROSSING_NOINLINE void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
CROSSING_NOINLINE void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

int main() {
#if defined(__aarch64__)
    savedControl = readControl(); savedStatus = readStatus(); environmentSaved = true;
    constexpr unsigned passes = 2;
#else
    if (std::feholdexcept(&savedEnvironment) != 0) return 2;
    environmentSaved = true;
    constexpr unsigned passes = 1;
#endif
    for (unsigned fz = 0; fz < passes; ++fz) {
#if defined(__aarch64__)
        // Exception traps are masked for deliberate sNaN/failure controls;
        // preserve and restore the caller's complete original environment.
        selectedControl = (savedControl & ~((UINT64_C(3) << 22) | (UINT64_C(1) << 24) |
                                             (UINT64_C(31) << 8) | (UINT64_C(1) << 15))) |
                          (static_cast<std::uint64_t>(fz) << 24);
        writeControl(selectedControl); writeStatus(0);
#else
        (void) fz;
        if (std::fesetround(FE_TONEAREST) != 0) fail("RNE.unavailable");
        selectedControl = static_cast<std::uint64_t>(FE_TONEAREST);
#endif
        ++counts.fzPasses;
        allocationHookControl(); chronology(); tinyAndEntryControls(); verifierBoundaries(); failureControls();
    }
    restoreEnvironment(); environmentSaved = false;
    std::printf("{\"schema\":\"dsp-lab-crossing-cache31-kernel-v1\",\"passed\":true,\"timed\":false,"
                "\"verification_backend\":\"%s\",\"verification_uses_scratch\":%s,"
                "\"fz_passes\":%zu,\"push_calls\":%zu,\"state_checks\":%zu,\"candidate_checks\":%zu,"
                "\"double_bit_checks\":%zu,\"fp_boundary_checks\":%zu,\"crossing_events\":%zu,"
                "\"ready_candidates\":%zu,\"multiple_candidates\":%zu,\"ring_wraps\":%zu,\"expirations\":%zu,"
                "\"scratch_positive_cases\":%zu,\"mixed_scratch_positive_cases\":%zu,\"short_view_fits_candidates\":%zu,"
                "\"fallback_record_checks\":%zu,\"verifier_cases\":%zu,"
                "\"prepare_failure_controls\":%zu,\"allocation_hook_controls\":%zu,"
                "\"processing_allocations\":%zu,\"processing_frees\":%zu,\"class_size\":%zu,\"class_alignment\":%zu,"
                "\"limits\":\"synthetic compiled kernel only; no timing, consumer, device or quality admission\"}\n",
                verificationBackend, verificationUsesScratch ? "true" : "false",
                counts.fzPasses, counts.pushCalls, counts.stateChecks, counts.candidateChecks, counts.doubleChecks,
                counts.fpChecks, counts.crossingEvents, counts.readyCandidates, counts.multipleCandidates, counts.wraps,
                counts.expirations, counts.scratchPositiveCases, counts.mixedScratchPositiveCases, counts.shortFitsCandidates,
                counts.fallbackChecks, counts.verifierCases,
                counts.failureControls, counts.allocationPositiveControls, counts.processingAllocationCalls,
                counts.processingDeallocationCalls, sizeof(now::CrossingPeriodHints), alignof(now::CrossingPeriodHints));
}

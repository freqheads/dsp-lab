// SPDX-License-Identifier: MIT
// Synthetic, past-only crossing evidence contracts. No plugins or audio I/O.
#include <dsp_lab/runtime_period_hints.hpp>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <vector>

namespace {
using namespace dsp_lab::runtime;
constexpr double pi = 3.1415926535897932384626433832795;
bool trackAllocations = false;
std::size_t allocations = 0;
void check(bool condition, const char* message) {
    if (!condition) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
void near(double actual, double expected, double tolerance, const char* message) {
    if (!std::isfinite(actual) || std::fabs(actual - expected) > tolerance) {
        std::fprintf(stderr, "FAIL: %s: %.17g != %.17g (tol %.5g)\n", message, actual, expected, tolerance);
        std::exit(1);
    }
}
const CrossingPeriodCandidate* candidate(const CrossingPeriodResult& r, std::size_t multiple) {
    for (std::size_t i = 0; i < r.candidateCount; ++i)
        if (r.candidates[i].periodMultiple == multiple) return &r.candidates[i];
    return nullptr;
}
bool equalNumber(double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); }
bool same(const CrossingPeriodResult& a, const CrossingPeriodResult& b) {
    if (a.updated != b.updated || a.crossingDetected != b.crossingDetected || a.samplesSeen != b.samplesSeen ||
        a.crossingEndingSample != b.crossingEndingSample || a.crossingFraction != b.crossingFraction ||
        a.lastIntervalSamples != b.lastIntervalSamples || a.meanIntervalSamples != b.meanIntervalSamples ||
        a.relativeIntervalSpread != b.relativeIntervalSpread || a.intervalCount != b.intervalCount ||
        a.candidateCount != b.candidateCount) return false;
    for (std::size_t i = 0; i < a.candidateCount; ++i) {
        const auto& x = a.candidates[i]; const auto& y = b.candidates[i];
        if (x.periodSamples != y.periodSamples || x.frequencyHz != y.frequencyHz ||
            x.periodMultiple != y.periodMultiple || x.supportingIntervals != y.supportingIntervals ||
            x.crossingSupported != y.crossingSupported || x.crossingConfidence != y.crossingConfidence ||
            x.requiredComparisonPairs != y.requiredComparisonPairs || x.comparedPairs != y.comparedPairs ||
            x.requiredHistorySamples != y.requiredHistorySamples || x.waveformReady != y.waveformReady ||
            !equalNumber(x.normalizedDifference, y.normalizedDifference) || x.waveformConfidence != y.waveformConfidence)
            return false;
    }
    return true;
}

void configuration() {
    CrossingPeriodHints hints;
    check(!hints.prepared() && hints.historyCapacity() == 0, "default instance owns no history");
    check(hints.push(.1).samplesSeen == 0, "unprepared push is a no-op");
    CrossingPeriodConfig config;
    hints.prepare(config);
    check(hints.historyCapacity() == 1763, "history bound is ceil(max period) plus comparison cap");
    hints.push(.5);
    const auto before = hints.result();
    const auto invalid = [&](CrossingPeriodConfig bad) {
        bool threw = false;
        try { hints.prepare(bad); } catch (const std::invalid_argument&) { threw = true; }
        check(threw && same(hints.result(), before), "invalid prepare preserves prior stream state");
    };
    auto bad = config; bad.sampleRate = 0.; invalid(bad);
    bad = config; bad.minHz = 0.; invalid(bad);
    bad = config; bad.maxHz = 24001.; invalid(bad);
    bad = config; bad.maxCrossingHz = 999.; invalid(bad);
    bad = config; bad.center = std::numeric_limits<double>::infinity(); invalid(bad);
    bad = config; bad.hysteresis = 0.; invalid(bad);
    bad = config; bad.polarity = static_cast<CrossingPolarity>(99); invalid(bad);
    bad = config; bad.intervalHistory = 65; invalid(bad);
    bad = config; bad.requiredIntervals = 4; invalid(bad);
    bad = config; bad.relativeIntervalTolerance = 0.; invalid(bad);
    bad = config; bad.periodBoundToleranceSamples = -1.; invalid(bad);
    bad = config; bad.maxPeriodMultiple = 9; invalid(bad);
    bad = config; bad.comparisonPeriods = std::numeric_limits<double>::quiet_NaN(); invalid(bad);
    bad = config; bad.minComparisonPairs = 1; invalid(bad);
    bad = config; bad.maxComparisonPairs = 4097; invalid(bad);
    bool length = false;
    bad = config; bad.maxHistorySamples = 100;
    try { hints.prepare(bad); } catch (const std::length_error&) { length = true; }
    check(length && same(hints.result(), before), "storage cap is enforced before replacing state");
    bad = config; bad.minHz = std::numeric_limits<double>::min(); length = false;
    try { hints.prepare(bad); } catch (const std::length_error&) { length = true; }
    check(length, "unrepresentable required history is rejected");
    config.verifyWaveform = false; hints.prepare(config);
    check(hints.historyCapacity() == 0, "crossing-only mode needs no waveform storage");
    for (int n = 0; n < 2000; ++n) hints.push(.2 * std::sin(2 * pi * 400 * n / 48000.));
    const auto* c = candidate(hints.result(), 1);
    check(c && c->crossingSupported && !c->waveformReady && c->requiredHistorySamples == 0 &&
          std::isnan(c->normalizedDifference), "disabled verification remains explicitly unavailable");
}

void timing() {
    CrossingPeriodConfig config;
    config.hysteresis = .14;
    config.requiredIntervals = 1;
    config.minComparisonPairs = config.maxComparisonPairs = 400;
    config.maxPeriodMultiple = 1;
    CrossingPeriodHints hints; hints.prepare(config);
    double previous = .2 * std::sin(-.7);
    hints.push(previous);
    std::uint64_t expectedEnding = 0;
    double expectedFraction = 0.;
    std::size_t events = 0, unreadyCandidates = 0;
    for (int n = 1; n < 4000; ++n) {
        const double sample = .2 * std::sin(2 * pi * 887. * n / 48000. - .7);
        if (previous < 0. && sample >= 0.) {
            expectedEnding = static_cast<std::uint64_t>(n + 1);
            expectedFraction = -previous / (sample - previous);
        }
        const auto& r = hints.push(sample);
        if (r.crossingDetected) {
            ++events;
            check(r.crossingEndingSample == expectedEnding, "hysteresis confirmation retains original crossing sample");
            near(r.crossingFraction, expectedFraction, 4e-15, "fractional center crossing matches independent interpolation");
            check(r.samplesSeen > r.crossingEndingSample, "confirmation can occur after fractional center crossing");
            if (const auto* c = candidate(r, 1)) {
                check(c->requiredHistorySamples == 400 + static_cast<std::size_t>(std::ceil(c->periodSamples)),
                      "required history is full observed comparison support plus fractional lag");
                if (r.samplesSeen < c->requiredHistorySamples) {
                    ++unreadyCandidates;
                    check(!c->waveformReady && c->comparedPairs == 0 && std::isnan(c->normalizedDifference),
                          "unwritten waveform samples never become evidence");
                } else check(c->waveformReady && c->comparedPairs == 400, "past-only support becomes available");
            }
        }
        previous = sample;
    }
    check(events > 50 && unreadyCandidates > 2, "timing test exercises fractional events and partial history");
}

void signals() {
    for (double hz : {65., 80., 110., 220., 400., 800., 1000.}) {
        std::uint64_t earliest = 0, latest = 0;
        for (double phase : {-.9, .0, .7, 2.4}) for (double dc : {-.3, 0., .2})
        for (double amplitude : {1e-8, .03, .6}) for (auto polarity : {CrossingPolarity::rising, CrossingPolarity::falling}) {
            CrossingPeriodConfig config;
            config.center = dc; config.hysteresis = amplitude * .1; config.polarity = polarity;
            CrossingPeriodHints hints; hints.prepare(config);
            std::uint64_t first = 0;
            const int count = static_cast<int>(std::ceil(7. * config.sampleRate / hz));
            for (int n = 0; n < count; ++n) {
                const auto& r = hints.push(dc + amplitude * std::sin(2 * pi * hz * n / config.sampleRate + phase));
                if (const auto* c = candidate(r, 1)) if (c->crossingSupported && c->waveformReady) {
                    if (!first) first = r.samplesSeen;
                    near(c->frequencyHz, hz, hz * 2e-4, "sine candidate frequency survives phase/DC/level/polarity");
                    check(c->crossingConfidence > .99 && c->waveformConfidence > .99999,
                          "stationary sine supports repeated crossings and raw waveform agreement");
                    check(c->requiredComparisonPairs >= config.minComparisonPairs &&
                          c->requiredComparisonPairs <= config.maxComparisonPairs, "verification work stays capped");
                }
            }
            if (!first) std::fprintf(stderr, "no sine candidate: hz %.0f phase %.3f dc %.3f amplitude %.9g polarity %d, mean %.12g, intervals %zu, candidates %zu\n",
                hz, phase, dc, amplitude, static_cast<int>(polarity), hints.result().meanIntervalSamples,
                hints.result().intervalCount, hints.result().candidateCount);
            check(first > 0 && first <= static_cast<std::uint64_t>(std::ceil(4. * config.sampleRate / hz)) + 4,
                  "candidate acquisition follows observed period rather than fixed lowest-lag history");
            earliest = earliest == 0 ? first : std::min(earliest, first); latest = std::max(latest, first);
        }
        std::printf("sine %.0f Hz supported observed-sample range %llu..%llu\n", hz,
                    static_cast<unsigned long long>(earliest), static_cast<unsigned long long>(latest));
        if (hz >= 800.) check(latest < 220, "high-note evidence precedes 1251-sample fixed full-range readiness");
        if (hz == 65.) check(earliest > 1400, "low-note evidence does not invent unobserved cycles");
    }
    // Input below the configured excursion never creates accepted crossings.
    CrossingPeriodConfig config; config.hysteresis = .1;
    CrossingPeriodHints quiet; quiet.prepare(config);
    for (int n = 0; n < 5000; ++n) quiet.push(.01 * std::sin(2 * pi * 400 * n / 48000.));
    check(quiet.result().candidateCount == 0, "hysteresis is an explicit absolute input threshold");
    // A high raw crossing rate is not silently divided into the allowed range.
    config.hysteresis = .01; config.maxCrossingHz = 1200.;
    CrossingPeriodHints rate; rate.prepare(config);
    for (int n = 0; n < 5000; ++n) rate.push(.2 * std::sin(2 * pi * 2000 * n / 48000.));
    check(rate.result().candidateCount == 0, "excessive crossing rate clears support instead of accepting every Nth crossing");
}

std::uint32_t randomBits(std::uint32_t& state) { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
void oracle() {
    CrossingPeriodConfig config; config.center = .11; config.hysteresis = .02;
    config.minComparisonPairs = 7; config.maxComparisonPairs = 97; config.comparisonPeriods = .47;
    CrossingPeriodHints hints; hints.prepare(config);
    std::vector<double> history; history.reserve(16000);
    std::uint32_t state = 0x9834702u;
    std::size_t compared = 0;
    for (std::size_t n = 0; n < 16000; ++n) {
        const double noise = static_cast<double>(randomBits(state)) / 4294967296. - .5;
        const double sample = .15 + .25 * std::sin(2 * pi * 311.7 * n / 48000.) + .03 * noise;
        history.push_back(sample - config.center);
        const auto& r = hints.push(sample);
        if (!r.crossingDetected) continue;
        for (std::size_t k = 0; k < r.candidateCount; ++k) {
            const auto& c = r.candidates[k];
            if (!c.waveformReady) continue;
            const auto lag = static_cast<std::size_t>(std::floor(c.periodSamples));
            const long double fraction = static_cast<long double>(c.periodSamples) - lag;
            const auto old = [&](std::size_t j) {
                const long double a = history[n - j - lag];
                return fraction == 0. ? a : a + fraction * (static_cast<long double>(history[n - j - lag - 1]) - a);
            };
            long double mean = 0.;
            for (std::size_t j = 0; j < c.comparedPairs; ++j)
                mean += (static_cast<long double>(history[n - j]) + old(j)) / (2 * c.comparedPairs);
            long double difference = 0., energy = 0.;
            for (std::size_t j = 0; j < c.comparedPairs; ++j) {
                const long double a = static_cast<long double>(history[n - j]) - mean, b = old(j) - mean;
                difference += (a - b) * (a - b); energy += a * a + b * b;
            }
            near(c.normalizedDifference, static_cast<double>(difference / energy), 3e-13,
                 "wrapped waveform evidence matches independent full-history long-double oracle");
            ++compared;
        }
    }
    check(compared > 300, "oracle covers many ring wraps and fractional multiple candidates");
}

void ambiguity() {
    CrossingPeriodConfig config; config.hysteresis = .01; config.maxPeriodMultiple = 8;
    CrossingPeriodHints pure; pure.prepare(config);
    for (int n = 0; n < 15000; ++n) pure.push(.2 * std::sin(2 * pi * 400 * n / 48000.));
    const auto* fundamental = candidate(pure.result(), 1);
    const auto* twice = candidate(pure.result(), 2);
    check(fundamental && twice && fundamental->waveformConfidence > .99999 && twice->waveformConfidence > .99999,
          "pure sine retains equally periodic integer-multiple ambiguity");

    // Missing 100-Hz component: 200/300 Hz mixture has a 100-Hz repeat. Crossing
    // count can propose a higher family; past waveform evidence must stay separate.
    CrossingPeriodHints missing; missing.prepare(config);
    for (int n = 0; n < 16000; ++n) missing.push(.24 * std::sin(2 * pi * 200 * n / 48000.) +
                                              .06 * std::sin(2 * pi * 300 * n / 48000.));
    const auto* high = candidate(missing.result(), 1);
    const auto* lower = candidate(missing.result(), 2);
    check(high && lower && high->crossingSupported && lower->crossingSupported,
          "missing fundamental does not turn crossing support into octave certainty");
    check(high->waveformReady && lower->waveformReady && high->normalizedDifference > .02 &&
          lower->normalizedDifference < high->normalizedDifference * .02,
          "past waveform verification distinguishes alternate repeat periods without choosing F0");
    std::printf("missing-fundamental base %.3f Hz error %.8f, multiple2 %.3f Hz error %.8f\n",
                high->frequencyHz, high->normalizedDifference, lower->frequencyHz, lower->normalizedDifference);

    CrossingPeriodHints noisy; noisy.prepare(config);
    std::uint32_t state = 0x8719023u;
    std::size_t proposals = 0, inconsistent = 0, poorWaveforms = 0;
    for (int n = 0; n < 30000; ++n) {
        const double noise = (static_cast<double>(randomBits(state)) / 4294967296. - .5) * .4;
        const auto& r = noisy.push(noise);
        if (r.updated) for (std::size_t k = 0; k < r.candidateCount; ++k) {
            ++proposals;
            if (!r.candidates[k].crossingSupported) ++inconsistent;
            if (r.candidates[k].waveformReady && r.candidates[k].waveformConfidence < .5) ++poorWaveforms;
        }
    }
    check(proposals > 10 && inconsistent > proposals / 2 && poorWaveforms > proposals / 3,
          "noise exposes weak/inconsistent support rather than asserting voicing");
    std::printf("noise proposals %zu, inconsistent %zu, weak-waveform %zu\n", proposals, inconsistent, poorWaveforms);
}

void resets() {
    CrossingPeriodConfig config;
    CrossingPeriodHints hints, fresh; hints.prepare(config); fresh.prepare(config);
    for (int n = 0; n < 3000; ++n) hints.push(.2 * std::sin(2 * pi * 400 * n / 48000.));
    check(hints.result().candidateCount > 0, "reset test starts with evidence");
    const auto capacity = hints.historyCapacity();
    hints.reset();
    check(hints.prepared() && hints.historyCapacity() == capacity && same(hints.result(), fresh.result()),
          "reset clears all evidence and retains prepared storage");
    for (double invalid : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                           -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::max()}) {
        for (int n = 0; n < 400; ++n) hints.push(.2 * std::sin(2 * pi * 800 * n / 48000.));
        check(same(hints.push(invalid), fresh.result()) && hints.historyCapacity() == capacity,
              "exceptional input resets/discards and retains storage");
    }
    for (int n = 0; n < 3000; ++n) {
        const double x = .2 * std::sin(2 * pi * 220 * n / 48000.);
        check(same(hints.push(x), fresh.push(x)), "reset reacquisition equals a fresh prepared instance");
    }
    for (int n = 0; n < 1000; ++n) hints.push(0.);
    check(hints.result().candidateCount == 0 && hints.result().intervalCount == 0,
          "absence of accepted crossings expires cached evidence");
    config.sampleRate = 8000.; config.maxCrossingHz = 4000.; hints.prepare(config);
    for (int n = 0; n < 3000; ++n) hints.push(.2 * std::sin(2 * pi * 220 * n / 8000.));
    const auto* c = candidate(hints.result(), 1);
    check(c && c->waveformReady, "prepare at another rate acquires new history");
    near(c->frequencyHz, 220., .05, "rate comes from explicit configuration");
}

void callbacks() {
    CrossingPeriodConfig config;
    std::vector<double> input(12000);
    for (std::size_t n = 0; n < input.size(); ++n)
        input[n] = n < 1000 ? 0. : .2 * std::sin(2 * pi * (n < 6500 ? 800. : 80.) * n / 48000.);
    input[8000] = std::numeric_limits<double>::quiet_NaN();
    CrossingPeriodHints reference; reference.prepare(config);
    std::vector<CrossingPeriodResult> expected; expected.reserve(input.size());
    for (double sample : input) expected.push_back(reference.push(sample));
    for (std::size_t block : {std::size_t(1), std::size_t(37), std::size_t(128), std::size_t(511)}) {
        CrossingPeriodHints partitioned; partitioned.prepare(config);
        for (std::size_t start = 0; start < input.size(); start += block)
            for (std::size_t n = start; n < std::min(start + block, input.size()); ++n)
                check(same(partitioned.push(input[n]), expected[n]), "callback partition leaves every sample's evidence identical");
    }
}

void allocation() {
    CrossingPeriodConfig config; config.maxPeriodMultiple = 8;
    CrossingPeriodHints hints; hints.prepare(config);
    const auto capacity = hints.historyCapacity();
    // Exercise the replacement hook through an observable call before using
    // its zero count as a processing contract.
    void* (*volatile allocate)(std::size_t) = &::operator new;
    allocations = 0; trackAllocations = true;
    void* positive = allocate(8);
    trackAllocations = false;
    ::operator delete(positive);
    check(allocations == 1, "allocation hook positive control");
    allocations = 0; trackAllocations = true;
    for (int n = 0; n < 15000; ++n) {
        hints.push(.2 * std::sin(2 * pi * (n < 6000 ? 1000. : 65.) * n / 48000.));
        if (n == 9000) hints.reset();
        if (n == 12000) hints.push(std::numeric_limits<double>::quiet_NaN());
        (void) hints.result(); (void) hints.historyCapacity();
    }
    trackAllocations = false;
    check(allocations == 0 && hints.historyCapacity() == capacity, "processing/query/reset/nonfinite path never allocates");
}
}

// GCC11 otherwise inlines the replacement free into std::vector's delete and
// diagnoses a spurious new/free mismatch. Keep the warning enabled and retain
// real, exercised replacement functions (as in the prepared-FFT/Burg tests).
#if defined(__GNUC__) || defined(__clang__)
#define PERIOD_HINTS_NOINLINE __attribute__((noinline))
#else
#define PERIOD_HINTS_NOINLINE
#endif
PERIOD_HINTS_NOINLINE void* operator new(std::size_t size) {
    if (trackAllocations) ++allocations;
    if (void* p = std::malloc(size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
PERIOD_HINTS_NOINLINE void* operator new[](std::size_t size) { return ::operator new(size); }
PERIOD_HINTS_NOINLINE void operator delete(void* p) noexcept { std::free(p); }
PERIOD_HINTS_NOINLINE void operator delete[](void* p) noexcept { std::free(p); }
PERIOD_HINTS_NOINLINE void operator delete(void* p, std::size_t) noexcept { std::free(p); }
PERIOD_HINTS_NOINLINE void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

int main(int argc, char** argv) {
    const char* name = argc > 1 ? argv[1] : "all";
    const auto run = [&](const char* selected, void (*function)()) {
        if (std::strcmp(name, "all") == 0 || std::strcmp(name, selected) == 0) {
            function(); std::printf("%s passed\n", selected);
        }
    };
    run("configuration", configuration); run("timing", timing); run("signals", signals); run("oracle", oracle);
    run("ambiguity", ambiguity); run("reset", resets); run("callbacks", callbacks); run("allocation", allocation);
}

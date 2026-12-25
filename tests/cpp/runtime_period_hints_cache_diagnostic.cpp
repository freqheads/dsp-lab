// SPDX-License-Identifier: MIT
// Reproduce the retained v1 failure and distinguish contracted recurrence trees.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
#include <cstdio>
#include <cstring>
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
namespace old = dsp_lab_crossing31_reference::runtime;
namespace now = dsp_lab::runtime;
std::uint64_t bits(double x) { std::uint64_t r; std::memcpy(&r, &x, 8); return r; }
[[gnu::noinline]] double roundedProduct(double a, double b) { return a * b; }
[[gnu::noinline]] double roundedSum(double a, double b) { return a + b; }
int main() {
    old::CrossingPeriodConfig a;
    now::CrossingPeriodConfig b;
    a.sampleRate = b.sampleRate = 44100.; a.hysteresis = b.hysteresis = .015;
    a.maxPeriodMultiple = b.maxPeriodMultiple = 8;
    a.periodBoundToleranceSamples = b.periodBoundToleranceSamples = .15;
    a.minComparisonPairs = b.minComparisonPairs = 7;
    a.maxComparisonPairs = b.maxComparisonPairs = 97;
    a.comparisonPeriods = b.comparisonPeriods = .47;
    old::CrossingPeriodHints reference; now::CrossingPeriodHints candidate;
    reference.prepare(a); candidate.prepare(b);
    std::vector<now::CrossingVerificationPair> scratch(b.maxComparisonPairs);
    constexpr double pi = 3.1415926535897932384626433832795;
    for (std::size_t n = 0; n <= 117; ++n) {
        const double x = .25 * std::sin(2. * pi * 800. * static_cast<double>(n) / a.sampleRate - .7);
        reference.push(x); candidate.pushWithVerificationScratch(x, {scratch.data(), scratch.size()});
    }
    old::CrossingPeriodCandidate ca;
    now::CrossingPeriodCandidate cb;
    ca.periodSamples = cb.periodSamples = reference.result().candidates[0].periodSamples;
    reference.verify(ca); candidate.verifyCached(cb, {scratch.data(), scratch.size()});
    const auto pairs = ca.requiredComparisonPairs;
    const auto lag = static_cast<std::size_t>(std::floor(ca.periodSamples));
    const double fraction = ca.periodSamples - lag;
    double scale = 0.;
    for (std::size_t j = 0; j < pairs; ++j)
        scale = std::max(scale, std::max(std::fabs(reference.atAge(j)), std::fabs(reference.delayed(j, lag, fraction))));
    double mean = 0.; std::size_t matchingQuotients = 0;
    for (std::size_t j = 0; j < pairs; ++j) {
        const double u = reference.atAge(j) / scale, v = reference.delayed(j, lag, fraction) / scale;
        matchingQuotients += bits(u) == bits(scratch[j].newest) ? 1 : 0;
        matchingQuotients += bits(v) == bits(scratch[j].delayed) ? 1 : 0;
        mean += (u + v) / (2. * pairs);
    }
    double fused = 0., separate = 0., energy = 0.;
    std::size_t first = pairs;
    std::uint64_t firstFused = 0, firstSeparate = 0;
    for (std::size_t j = 0; j < pairs; ++j) {
        const double u = scratch[j].newest - mean, v = scratch[j].delayed - mean;
        const double delta = u - v;
        fused = std::fma(delta, delta, fused);
        separate = roundedSum(separate, roundedProduct(delta, delta));
        energy = roundedSum(energy, std::fma(u, u, roundedProduct(v, v)));
        if (first == pairs && bits(fused) != bits(separate)) {
            first = j; firstFused = bits(fused); firstSeparate = bits(separate);
        }
    }
    std::printf("{\"pairs\":%zu,\"matching_normalized_quotients\":%zu,\"first_different_sum_j\":%zu,"
                "\"first_fused_bits\":\"%016llx\",\"first_separate_bits\":\"%016llx\","
                "\"old_result_bits\":\"%016llx\",\"cached_result_bits\":\"%016llx\","
                "\"predicted_fused_result_bits\":\"%016llx\",\"predicted_separate_result_bits\":\"%016llx\"}\n",
        pairs, matchingQuotients, first, static_cast<unsigned long long>(firstFused),
        static_cast<unsigned long long>(firstSeparate), static_cast<unsigned long long>(bits(ca.normalizedDifference)),
        static_cast<unsigned long long>(bits(cb.normalizedDifference)), static_cast<unsigned long long>(bits(fused / energy)),
        static_cast<unsigned long long>(bits(separate / energy)));
    return matchingQuotients == 2 * pairs && first < pairs ? 0 : 1;
}

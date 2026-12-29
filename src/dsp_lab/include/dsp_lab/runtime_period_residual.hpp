// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>

#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__)
#error period_residual_requires_no_fast_math_or_finite_only
#endif

namespace dsp_lab::runtime::experimental {

enum class PeriodResidualStatus {
    usable,
    invalidArguments,
    readFailure,
    nonfiniteSample,
    numericalFailure,
    zeroReferenceEnergy
};

struct PeriodResidualComparison {
    PeriodResidualStatus status = PeriodResidualStatus::invalidArguments;
    double referenceEnergy = std::numeric_limits<double>::quiet_NaN();
    double shortSquaredError = std::numeric_limits<double>::quiet_NaN();
    double longSquaredError = std::numeric_limits<double>::quiet_NaN();
    double normalizedShort = std::numeric_limits<double>::quiet_NaN();
    double normalizedLong = std::numeric_limits<double>::quiet_NaN();
    std::size_t completedPairs = 0;
    std::size_t readCalls = 0;
    bool usable() const noexcept { return status == PeriodResidualStatus::usable; }
};

// Compare two caller-supplied positive periods over IDENTICAL reference ages.
// Ages and periods are in samples, increasing into the past. Read must provide
// bool(double age,double& output) noexcept. It owns interpolation, actual
// written-history/support checks and its lifetime; a geometric age bound does
// not certify those properties. Keep the reader's source and referenceAges
// unchanged for this entire serialized call. Reads may update diagnostics.
//
// MaximumPairs is an explicit compile-time work cap. Validate every reference
// and delayed coordinate before calling Read, then read reference/short/long in
// that order for each pair. Count at most 3*pairCount calls; stop at first failure.
// No allocation, I/O, reset state, gain/time fitting, filtering or FP-mode change.
// Ordinary arithmetic may change FP exception flags and follows caller rounding
// and contraction. No ideal-waveform interpolation-error bound is supplied.
//
// Sequential double sums E=sum(x*x), Es=sum((x-xs)^2), El=sum((x-xl)^2).
// Both scores use the SAME denominator 2*E. There is no DC removal, symmetric
// energy renormalization, compensated sum, clamping or fundamental selection.
// All five numeric fields remain NaN on ANY failure, including zero/underflowed
// reference energy. Only work counters survive failure; never use failed scores.
template<std::size_t MaximumPairs, class Read>
PeriodResidualComparison comparePeriodResiduals(Read& read,
        const double* referenceAges, std::size_t pairCount,
        double shortPeriodSamples, double longPeriodSamples,
        double maximumReadableAge) noexcept {
    static_assert(MaximumPairs > 0 && MaximumPairs <= std::numeric_limits<std::size_t>::max() / 3,
                  "Positive bounded pair capacity required");
    static_assert(noexcept(std::declval<Read&>()(std::declval<double>(), std::declval<double&>())),
                  "Period residual reader must be noexcept");
    static_assert(std::is_same_v<decltype(std::declval<Read&>()(
                      std::declval<double>(), std::declval<double&>())), bool>,
                  "Period residual reader must return bool");
    PeriodResidualComparison result;
    if (!referenceAges || pairCount == 0 || pairCount > MaximumPairs ||
        !std::isfinite(shortPeriodSamples) || !(shortPeriodSamples > 0.) ||
        !std::isfinite(longPeriodSamples) || !(longPeriodSamples > 0.) ||
        !std::isfinite(maximumReadableAge) || maximumReadableAge < 0.) return result;
    for (std::size_t i = 0; i < pairCount; ++i) {
        const double age = referenceAges[i];
        const double shortAge = age + shortPeriodSamples;
        const double longAge = age + longPeriodSamples;
        if (!std::isfinite(age) || age < 0. || age > maximumReadableAge ||
            !std::isfinite(shortAge) || !(shortAge > age) || shortAge > maximumReadableAge ||
            !std::isfinite(longAge) || !(longAge > age) || longAge > maximumReadableAge) return result;
    }
    double energy = 0., shortError = 0., longError = 0.;
    for (std::size_t i = 0; i < pairCount; ++i) {
        const double age = referenceAges[i];
        double reference = std::numeric_limits<double>::quiet_NaN();
        double shortValue = reference, longValue = reference;
        ++result.readCalls;
        if (!read(age, reference)) { result.status = PeriodResidualStatus::readFailure; return result; }
        if (!std::isfinite(reference)) { result.status = PeriodResidualStatus::nonfiniteSample; return result; }
        ++result.readCalls;
        if (!read(age + shortPeriodSamples, shortValue)) { result.status = PeriodResidualStatus::readFailure; return result; }
        if (!std::isfinite(shortValue)) { result.status = PeriodResidualStatus::nonfiniteSample; return result; }
        ++result.readCalls;
        if (!read(age + longPeriodSamples, longValue)) { result.status = PeriodResidualStatus::readFailure; return result; }
        if (!std::isfinite(longValue)) { result.status = PeriodResidualStatus::nonfiniteSample; return result; }
        const double shortDifference = reference - shortValue;
        const double longDifference = reference - longValue;
        energy += reference * reference;
        shortError += shortDifference * shortDifference;
        longError += longDifference * longDifference;
        if (!std::isfinite(energy) || !std::isfinite(shortError) || !std::isfinite(longError)) {
            result.status = PeriodResidualStatus::numericalFailure;
            return result;
        }
        ++result.completedPairs;
    }
    if (!(energy > 0.)) { result.status = PeriodResidualStatus::zeroReferenceEnergy; return result; }
    const double denominator = 2. * energy;
    const double shortScore = shortError / denominator;
    const double longScore = longError / denominator;
    if (!std::isfinite(denominator) || !std::isfinite(shortScore) || !std::isfinite(longScore)) {
        result.status = PeriodResidualStatus::numericalFailure;
        return result;
    }
    result.referenceEnergy = energy;
    result.shortSquaredError = shortError;
    result.longSquaredError = longError;
    result.normalizedShort = shortScore;
    result.normalizedLong = longScore;
    result.status = PeriodResidualStatus::usable;
    return result;
}

} // namespace dsp_lab::runtime::experimental

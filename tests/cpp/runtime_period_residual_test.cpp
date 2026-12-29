// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_period_residual.hpp>
#include <array>
#include <cfenv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <new>

namespace {
namespace ex = dsp_lab::runtime::experimental;
bool trackAllocations = false;
std::size_t allocations = 0;
void check(bool ok, const char* message) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
void near(double actual, double expected, double tolerance, const char* message) {
    check(std::isfinite(actual) && std::abs(actual - expected) <= tolerance, message);
}
void failed(const ex::PeriodResidualComparison& result, ex::PeriodResidualStatus status) {
    check(!result.usable() && result.status == status, "failure classification");
    check(std::isnan(result.referenceEnergy) && std::isnan(result.shortSquaredError) &&
          std::isnan(result.longSquaredError) && std::isnan(result.normalizedShort) &&
          std::isnan(result.normalizedLong), "failed scores remain unavailable, never zero");
}
struct LinearReader {
    std::size_t calls = 0;
    double scale = 1.;
    bool operator()(double age, double& value) noexcept {
        ++calls; value = scale * (2. - .5 * age); return true;
    }
};
void exactArithmetic() {
    const std::array<double, 3> ages{{2., 4., 6.}};
    LinearReader read;
    const auto result = ex::comparePeriodResiduals<3>(read, ages.data(), ages.size(), 1., 2., 8.);
    check(result.usable() && result.completedPairs == 3 && result.readCalls == 9 && read.calls == 9,
          "exact work bound and usable status");
    near(result.referenceEnergy, 2., 0., "literal reference energy");
    near(result.shortSquaredError, .75, 0., "literal short residual");
    near(result.longSquaredError, 3., 0., "literal long residual");
    near(result.normalizedShort, .1875, 0., "shared denominator short");
    near(result.normalizedLong, .75, 0., "shared denominator long");
    LinearReader scaled; scaled.scale = 8.;
    const auto loud = ex::comparePeriodResiduals<3>(scaled, ages.data(), ages.size(), 1., 2., 8.);
    check(loud.usable(), "scaled input is usable");
    near(loud.referenceEnergy, 128., 0., "raw level is retained");
    near(loud.shortSquaredError, 48., 0., "raw squared residual scales");
    near(loud.normalizedShort, result.normalizedShort, 0., "common amplitude covariance");
    near(loud.normalizedLong, result.normalizedLong, 0., "common long amplitude covariance");
    // The two positive periods are independent arguments; no hidden sorting.
    const auto reverse = ex::comparePeriodResiduals<3>(read, ages.data(), ages.size(), 2., 1., 8.);
    check(reverse.usable() && reverse.normalizedShort == result.normalizedLong &&
          reverse.normalizedLong == result.normalizedShort, "period order is explicit");
    auto exponential = [](double age, double& value) noexcept {
        value = std::exp2(age); return true;
    };
    const std::array<double, 3> origin{{0., 1., 2.}};
    const auto gain = ex::comparePeriodResiduals<3>(exponential, origin.data(), 3, 1., 2., 4.);
    check(gain.usable(), "nonperiodic geometric signal remains measurable");
    near(gain.referenceEnergy, 21., 0., "geometric source energy");
    near(gain.normalizedShort, .5, 0., "delayed gain is not fitted away");
    near(gain.normalizedLong, 4.5, 0., "scores are not silently clamped");
    const auto repeated = ex::comparePeriodResiduals<3>(read, ages.data(), 3, 1., 2., 8.);
    check(repeated.referenceEnergy == result.referenceEnergy &&
          repeated.normalizedShort == result.normalizedShort &&
          repeated.normalizedLong == result.normalizedLong, "no retained scorer state");
}
void analyticPeriods() {
    constexpr double tau = 6.283185307179586476925286766559;
    std::array<double, 32> ages{};
    for (std::size_t i = 0; i < ages.size(); ++i) ages[i] = .17 + double(i) * .73;
    for (double period : {8., 8.25, 17.37}) {
        auto reader = [period](double age, double& value) noexcept {
            value = .2 * std::sin(tau * age / period + .31); return true;
        };
        const auto result = ex::comparePeriodResiduals<32>(reader, ages.data(), ages.size(), period / 2., period, 100.);
        check(result.usable(), "analytic fractional-period source is usable");
        near(result.normalizedShort, 2., 2.e-14, "half-period inversion has analytic residual two");
        check(result.normalizedLong < 2.e-27, "true fractional period reproduces source");
        const auto multiple = ex::comparePeriodResiduals<32>(reader, ages.data(), ages.size(), period, period * 3., 100.);
        check(multiple.usable() && multiple.normalizedShort < 2.e-27 && multiple.normalizedLong < 2.e-27,
              "a true period and its multiple can both agree; no fundamental proof");
    }
}
void geometry() {
    LinearReader read;
    const std::array<double, 3> ages{{0., 2., 4.}};
    const auto invalid = [&](const double* span, std::size_t count, double a, double b, double maximum) {
        const auto before = read.calls;
        const auto result = ex::comparePeriodResiduals<3>(read, span, count, a, b, maximum);
        failed(result, ex::PeriodResidualStatus::invalidArguments);
        check(result.readCalls == 0 && result.completedPairs == 0 && read.calls == before,
              "invalid geometry is completely checked before any source read");
    };
    invalid(nullptr, 1, 1., 2., 10.);
    invalid(ages.data(), 0, 1., 2., 10.);
    invalid(ages.data(), 4, 1., 2., 10.);
    for (double bad : {0., -1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        invalid(ages.data(), 3, bad, 2., 10.);
        invalid(ages.data(), 3, 1., bad, 10.);
    }
    for (double bad : {-1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
        invalid(ages.data(), 3, 1., 2., bad);
    invalid(ages.data(), 3, 1., 2., 5.999);
    for (double bad : {-1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        const std::array<double, 3> lateInvalid{{0., 2., bad}};
        invalid(lateInvalid.data(), 3, 1., 2., 10.);
    }
    const double large = std::numeric_limits<double>::max();
    const std::array<double, 1> overflow{{large}};
    invalid(overflow.data(), 1, large, large, large);
    invalid(overflow.data(), 1, 1., 2., large); // Positive additions no longer advance.
    const auto boundary = ex::comparePeriodResiduals<3>(read, ages.data(), 3, 1., 2., 6.);
    check(boundary.usable() && boundary.readCalls == 9, "maximum readable age is inclusive");
}
void failuresAndCallOrder() {
    const std::array<double, 2> ages{{.25, 2.5}};
    std::array<double, 6> observed{};
    std::size_t calls = 0;
    auto recording = [&](double age, double& value) noexcept {
        observed[calls++] = age; value = 1.; return true;
    };
    const auto result = ex::comparePeriodResiduals<2>(recording, ages.data(), 2, 1., 3., 6.);
    const std::array<double, 6> expected{{.25, 1.25, 3.25, 2.5, 3.5, 5.5}};
    check(result.usable() && observed == expected, "all candidates use identical source ages in declared order");
    calls = 0;
    auto refusal = [&](double, double& value) noexcept {
        ++calls; if (calls == 5) return false; value = 1.; return true;
    };
    const auto refused = ex::comparePeriodResiduals<2>(refusal, ages.data(), 2, 1., 3., 6.);
    failed(refused, ex::PeriodResidualStatus::readFailure);
    check(calls == 5 && refused.readCalls == 5 && refused.completedPairs == 1,
          "source refusal stops at exactly the refused call");
    calls = 0;
    auto unwritten = [&](double age, double& value) noexcept {
        ++calls; if (age > 3.) return false; value = .5; return true;
    };
    const auto missing = ex::comparePeriodResiduals<2>(unwritten, ages.data(), 2, 1., 3., 100.);
    failed(missing, ex::PeriodResidualStatus::readFailure);
    check(calls == 3 && missing.completedPairs == 0,
          "declared geometric maximum does not invent written interpolation support");
    for (double bad : {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        auto nonfinite = [bad](double, double& value) noexcept { value = bad; return true; };
        const auto invalid = ex::comparePeriodResiduals<2>(nonfinite, ages.data(), 2, 1., 3., 6.);
        failed(invalid, ex::PeriodResidualStatus::nonfiniteSample);
        check(invalid.readCalls == 1 && invalid.completedPairs == 0, "nonfinite sample stops immediately");
    }
    auto untouched = [](double, double&) noexcept { return true; };
    failed(ex::comparePeriodResiduals<2>(untouched, ages.data(), 2, 1., 3., 6.),
           ex::PeriodResidualStatus::nonfiniteSample);
    auto zero = [](double, double& value) noexcept { value = 0.; return true; };
    failed(ex::comparePeriodResiduals<2>(zero, ages.data(), 2, 1., 3., 6.),
           ex::PeriodResidualStatus::zeroReferenceEnergy);
    auto underflow = [](double, double& value) noexcept { value = 1.e-200; return true; };
    failed(ex::comparePeriodResiduals<2>(underflow, ages.data(), 2, 1., 3., 6.),
           ex::PeriodResidualStatus::zeroReferenceEnergy);
    auto huge = [](double, double& value) noexcept { value = std::numeric_limits<double>::max(); return true; };
    failed(ex::comparePeriodResiduals<2>(huge, ages.data(), 2, 1., 3., 6.),
           ex::PeriodResidualStatus::numericalFailure);
    const std::array<double, 1> origin{{0.}};
    auto denominator = [](double, double& value) noexcept { value = 1.e154; return true; };
    failed(ex::comparePeriodResiduals<1>(denominator, origin.data(), 1, 1., 2., 2.),
           ex::PeriodResidualStatus::numericalFailure);
}
void allocationAndEnvironment() {
    const std::array<double, 3> ages{{2., 4., 6.}};
    LinearReader reader;
    const int before = std::fegetround();
    allocations = 0; trackAllocations = true;
    const auto result = ex::comparePeriodResiduals<3>(reader, ages.data(), 3, 1., 2., 8.);
    trackAllocations = false;
    check(result.usable() && allocations == 0, "scorer and bounded reader perform no operator-new calls");
    check(std::fegetround() == before, "scorer leaves rounding mode unchanged");
    check(ages == std::array<double, 3>{{2., 4., 6.}}, "caller reference ages remain unchanged");
}
} // namespace

void* operator new(std::size_t size) {
    if (trackAllocations) ++allocations;
    if (void* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

int main() {
    exactArithmetic(); analyticPeriods(); geometry(); failuresAndCallOrder(); allocationAndEnvironment();
    std::puts("Period residual contracts passed");
}

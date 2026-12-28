// SPDX-License-Identifier: MIT
// These numerical limits diagnose this arithmetic fixture; they are NOT
// VoxShift consumer thresholds. See docs/api/fft-yin-provenance.json for arithmetic source provenance.
#include <dsp_lab/runtime_fft_yin_curve.hpp>
#include <dsp_lab/runtime_compensated_sum.hpp>
#include "runtime_fft_yin_reference.hpp"
#include <cfenv>
#include <cstdio>
#include <memory>
#include <vector>

namespace p = dsp_lab::runtime::experimental;
using Small = p::CausalFftDifferenceCurve<16, 16, 8, p::DoubleNeumaierSum>;
using Target = p::CausalFftDifferenceCurve<2048, 1383, 679, p::DoubleNeumaierSum>;
static unsigned checks = 0, failures = 0;
static long double largestAbsoluteDifference = 0.L;
static void check(bool value, const char* control) {
    ++checks;
    if (!value) { ++failures; std::printf("FAIL %s\n", control); }
}
struct Environment {
    std::fenv_t saved{};
#if defined(__aarch64__)
    std::uint64_t fpcr = 0, fpsr = 0, selected = 0;
#endif
    explicit Environment(int fz) {
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr" : "=r"(fpcr));
        __asm__ volatile("mrs %0,fpsr" : "=r"(fpsr));
#else
        (void)fz;
#endif
        check(std::feholdexcept(&saved) == 0, "save environment and mask traps");
        check(std::fesetround(FE_TONEAREST) == 0, "set explicit RNE");
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr" : "=r"(selected));
        selected &= ~((std::uint64_t(3) << 22) | (std::uint64_t(31) << 8) | (std::uint64_t(1) << 15) | (std::uint64_t(1) << 24));
        selected |= std::uint64_t(fz) << 24;
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(selected) : "memory");
        std::uint64_t actual = 0;
        __asm__ volatile("mrs %0,fpcr" : "=r"(actual));
        check(actual == selected, "explicit FZ and masked traps read back");
#endif
        check(std::fegetround() == FE_TONEAREST, "RNE read back");
    }
    ~Environment() {
        std::fesetenv(&saved);
#if defined(__aarch64__)
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(fpcr) : "memory");
        __asm__ volatile("msr fpsr,%0" :: "r"(fpsr) : "memory");
#endif
    }
};
static p::FftYinCurveConfig config(std::size_t w, std::size_t l, std::size_t n) {
    p::FftYinCurveConfig c; c.window = w; c.lastLag = l; c.fftSize = n; c.queryCadence = 1;
    c.inputMagnitudeBound = 64.; c.pairedMagnitudeRatio = 1.e8;
    c.pairDecline = p::FftYinPairDeclineAction::independentTransforms; return c;
}
template<class Curve> static void feed(Curve& curve, const std::vector<double>& source) {
    for (const auto value : source) curve.push(value);
}
template<class Curve> static void compareDirect(const Curve& curve,
        const std::vector<double>& source, bool rounded, long double absolute, long double relative) {
    const auto reference = independent_fixture::directWindow(source, curve.config().window, curve.config().lastLag, rounded);
    check(curve.observation().query.computed, "curve actually computed");
    for (std::size_t lag = 0; lag < reference.size(); ++lag) {
        const long double value = curve.lastQueryDifference(lag);
        const auto difference = std::abs(value - reference[lag]);
        largestAbsoluteDifference = std::max(largestAbsoluteDifference, difference);
        const bool pass = std::isfinite(value) && difference <= absolute + relative * std::abs(reference[lag]);
        if (!pass) std::printf("DIAGNOSTIC lag=%zu value=%.21Lg reference=%.21Lg difference=%.21Lg bound=%.21Lg\n",
                              lag, value, reference[lag], difference, absolute + relative * std::abs(reference[lag]));
        check(pass, "independent direct-window diagnostic");
    }
}

static void partialPaddingAndOrientation() {
    const std::vector<double> z{1., 3., -2., 4., .5, -1., 2., -3.};
    bool wrongOrientationDetected = false;
    for (std::size_t lag = 0; lag <= 2; ++lag) {
        long double direct = 0.L;
        for (std::size_t j = 0; j < 6; ++j) direct += static_cast<long double>(z[j]) * z[j + lag];
        check(independent_fixture::circularCorrelation(z, 6, 8, lag, true) == direct, "N=H partial positive-lag identity");
        if (independent_fixture::circularCorrelation(z, 6, 8, lag, false) != direct) wrongOrientationDetected = true;
    }
    check(wrongOrientationDetected, "wrong conjugation/orientation fftYinNegative control detected");
    auto curve = std::make_unique<Small>(); auto c = config(6, 2, 8);
    check(curve->prepare(c), "N8 accepts W6+L2 though full-linear length13");
    const std::vector<double> ramp{1.,2.,3.,4.,5.,6.,7.,8.}; feed(*curve, ramp);
    compareDirect(*curve, ramp, false, 5.e-10L, 5.e-12L);
    check(std::abs(curve->lastQueryDifference(2) - 24.) < 5.e-10, "highest required lag orientation/support");
    c.fftSize = 4; check(!curve->prepare(c), "N<H fftYinNegative control rejected");
    check(curve->config().fftSize == 8 && curve->observation().query.computed, "failed prepare preserves prior state");
}

static void exactConstantAndCentering() {
    for (const auto centering : {p::FftYinCentering::none, p::FftYinCentering::newestSample}) {
        for (const double dc : {0., 3.25}) {
            auto curve = std::make_unique<Small>(); auto c = config(4, 4, 8); c.centering = centering;
            check(curve->prepare(c), "constant prepare"); feed(*curve, std::vector<double>(8, dc));
            const auto& q = curve->observation().query;
            check(q.constantHistory && q.computed && q.numericallyAvailable, "exact constant-history identity");
            check(curve->observation().status == p::FftYinCurveStatus::constantExact && q.work.pairedAttempts == 0, "constant path needs no FFT or epsilon");
            check(q.originalWindowRms == dc && q.originalWindowEnergy == 4. * dc * dc, "RMS remains original uncentered source");
            if (centering == p::FftYinCentering::newestSample) check(q.centeredWindowEnergy == 0., "centering is not RMS normalization");
            for (std::size_t lag = 0; lag <= 4; ++lag) check(curve->lastQueryDifference(lag) == 0., "exact constant differences zero");
        }
    }
}

static void ratioDomainControls() {
    const std::vector<double> source{1.,-.5,.75,-1.,1.e-9,2.e-9,-1.e-9,3.e-9};
    auto c = config(4, 4, 8); c.pairedMagnitudeRatio = 1.;
    auto independent = std::make_unique<Small>(); check(independent->prepare(c), "ratio fallback prepare"); feed(*independent, source);
    const auto& q = independent->observation().query;
    check(q.work.pairedAttempts == 1 && q.work.pairedSuccesses == 0 && q.work.independentForwards == 2, "ratio decline uses original two prepared forwards");
    check(q.work.inverseTransforms == 1 && independent->observation().historyReady, "ratio fallback preserves history and inverse scale");
    compareDirect(*independent, source, false, 5.e-10L, 5.e-12L);
    c.pairDecline = p::FftYinPairDeclineAction::declineCurve;
    auto declined = std::make_unique<Small>(); check(declined->prepare(c), "ratio decline prepare"); feed(*declined, source);
    check(declined->observation().historyReady && declined->observation().updated && !declined->observation().query.computed, "history-ready differs from unavailable curve");
    check(declined->observation().status == p::FftYinCurveStatus::pairedDomainDeclined && std::isnan(declined->lastQueryDifference(1)), "unsupported domain never returns stale or zero curve");
}

static void guardsAndLiteralBudget() {
    const double raw = -1.e-20;
    check((p::fftYinDiagnosticLagFlags(raw, 1., 4., 0., 0., 0.) & p::fftYinNegative) != 0 && raw < 0., "fftYinNegative residual tagged without clamp");
    check((p::fftYinDiagnosticLagFlags(1.e-20, 1., 4., 0., 0., 1.e-12) & p::fftYinNearZeroDiagnostic) != 0, "small positive cancellation control tagged");
    check((p::fftYinDiagnosticLagFlags(std::numeric_limits<double>::quiet_NaN(), 1., 4., 0., 0., 0.) & p::fftYinNonfinite) != 0, "fftYinNonfinite guard control");
    check(p::fftYinDiagnosticLagFlags(2., 1., 4., 0., 0., 0.) == p::fftYinNoFlag, "ordinary positive control not tagged");
    const std::vector<double> source{.125,.25,.5,-.5,.75,.0625,-.25};
    auto c = config(4, 3, 8); c.nearZeroAbsolute = 1.e6;
    c.literalPolicy = p::FftYinLiteralPolicy::allLagsOnAmbiguity; c.literalPairBudget = 11;
    auto limited = std::make_unique<Small>(); check(limited->prepare(c), "budget decline prepare"); feed(*limited, source);
    check(limited->observation().status == p::FftYinCurveStatus::literalBudgetDeclined && limited->observation().query.computed, "budget decline preserves diagnostic FFT curve");
    check(limited->observation().query.work.literalPairs == 0 && limited->observation().query.work.literalBudgetDeclines == 1, "whole repair work preflight before first literal pair");
    check(!limited->observation().query.numericallyAvailable && limited->observation().query.unresolvedLags == 3, "budget failure retains ambiguity");
    c.literalPairBudget = 12;
    auto repaired = std::make_unique<Small>(); check(repaired->prepare(c), "literal repair prepare"); feed(*repaired, source);
    check(repaired->observation().status == p::FftYinCurveStatus::literalRepaired && repaired->observation().query.work.literalPairs == 12, "literal full-curve bounded work");
    compareDirect(*repaired, source, true, 0.L, 0.L); // Dyadic, short exact positive sums.
    for (std::size_t lag = 1; lag <= 3; ++lag) {
        check((repaired->lastQueryFlags(lag) & (p::fftYinNearZeroDiagnostic | p::fftYinLiteralResolved)) == (p::fftYinNearZeroDiagnostic | p::fftYinLiteralResolved), "raw flags retained after repair");
        check(repaired->lastQueryFftDifference(lag) == limited->lastQueryFftDifference(lag), "unfitted raw FFT evidence retained");
    }
}

static void quietDcAndOriginalRms() {
    std::vector<double> source(12);
    for (std::size_t i = 0; i < source.size(); ++i) source[i] = 2. + double(i % 3) * 1.e-12;
    for (const auto centering : {p::FftYinCentering::none, p::FftYinCentering::newestSample}) {
        auto c = config(8, 4, 16); c.centering = centering; c.nearZeroAbsolute = 1.e6;
        c.literalPolicy = p::FftYinLiteralPolicy::allLagsOnAmbiguity; c.literalPairBudget = 32;
        auto curve = std::make_unique<Small>(); check(curve->prepare(c), "quiet/DC prepare"); feed(*curve, source);
        check(curve->observation().query.work.literalPairs == 32, "quiet/DC fallback work retained");
        compareDirect(*curve, source, true, 0.L, 3.e-15L); // No large absolute floor hiding quiet AC.
        const auto energy = independent_fixture::uncenteredWindowEnergy(source, 8);
        check(std::abs(static_cast<long double>(curve->observation().query.originalWindowEnergy) - energy) < 1.e-13L, "uncentered energy independent of analysis centering");
        check(curve->observation().query.originalWindowRms > 1.9, "centering does not suppress DC RMS eligibility");
    }
}

static void targetClockAndInvalidInput() {
    auto curve = std::make_unique<Target>(); auto c = config(704, 679, 2048); c.queryCadence = 29;
    check(curve->prepare(c) && curve->requiredHistorySamples() == 1383, "actual44.1k history/interpolation geometry");
    std::vector<double> chronological; std::vector<std::uint64_t> queries;
    for (std::size_t i = 0; i < 1383 + 2 * 29 + 10; ++i) {
        const double input = .01 * double((i * 17) % 53) - .26; chronological.push_back(input);
        const auto& state = curve->push(input);
        check(state.historyReady == (i + 1 >= 1383), "no fabricated startup history");
        if (state.updated) {
            queries.push_back(state.query.sample);
            compareDirect(*curve, chronological, false, 2.e-8L, 2.e-11L);
        }
    }
    check(queries == std::vector<std::uint64_t>({1383,1412,1441}), "first query and exact29-sample cadence");
    check(curve->observation().query.sample == 1441 && curve->observation().samplesSeen == 1451, "last-query API explicitly differs from current sample");
    const auto& invalid = curve->push(std::numeric_limits<double>::quiet_NaN());
    check(invalid.rejectedInput && !invalid.historyReady && invalid.samplesSeen == 0 && !invalid.query.computed, "invalid source resets and discards without stale curve");
    check(std::isnan(curve->lastQueryDifference(1)) && curve->prepared(), "invalid reset keeps plan but exposes no curve");
    auto overflow = c; overflow.inputMagnitudeBound = std::numeric_limits<double>::max();
    check(!curve->prepare(overflow), "square/spectral-unsafe configuration rejected");
}

static void underflowDiagnostic() {
    // Normal source samples with subnormal squares: explicit FZ0/FZ1 exercise.
    // Each scope compares its own literal rounded terms, without an audio gate.
    const double a = 0x1p-520;
    const std::vector<double> source{a,-a,2*a,0.,3*a,-2*a,a,4*a};
    auto c = config(4, 4, 8); c.nearZeroAbsolute = 1.;
    c.literalPolicy = p::FftYinLiteralPolicy::allLagsOnAmbiguity; c.literalPairBudget = 16;
    auto curve = std::make_unique<Small>(); check(curve->prepare(c), "underflow diagnostic prepare"); feed(*curve, source);
    check(curve->observation().query.work.literalPairs == 16, "underflow literal work explicit");
    compareDirect(*curve, source, true, 0.L, 0.L);
}

int main() {
    const int originalRound = std::fegetround(), originalExceptions = std::fetestexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
    std::uint64_t originalFpcr = 0, originalFpsr = 0;
    __asm__ volatile("mrs %0,fpcr" : "=r"(originalFpcr));
    __asm__ volatile("mrs %0,fpsr" : "=r"(originalFpsr));
    constexpr int scopes = 2;
#else
    constexpr int scopes = 1;
#endif
    for (int fz = 0; fz < scopes; ++fz) {
        {
            Environment environment(fz);
            const auto before = checks, failedBefore = failures;
            partialPaddingAndOrientation(); exactConstantAndCentering(); ratioDomainControls();
            guardsAndLiteralBudget(); quietDcAndOriginalRms(); targetClockAndInvalidInput();
            underflowDiagnostic();
            check(std::fegetround() == FE_TONEAREST, "processing retains RNE");
#if defined(__aarch64__)
            std::uint64_t actual = 0; __asm__ volatile("mrs %0,fpcr" : "=r"(actual));
            check(actual == environment.selected, "processing retains selected FPCR");
#endif
            std::printf("{\"scope\":\"RNE\",\"fz\":%d,\"checks\":%u,\"failures\":%u}\n", fz, checks-before, failures-failedBefore);
        }
        check(std::fegetround() == originalRound && std::fetestexcept(FE_ALL_EXCEPT) == originalExceptions, "restore standard environment after scope");
#if defined(__aarch64__)
        std::uint64_t fpcr = 0, fpsr = 0;
        __asm__ volatile("mrs %0,fpcr" : "=r"(fpcr)); __asm__ volatile("mrs %0,fpsr" : "=r"(fpsr));
        check(fpcr == originalFpcr && fpsr == originalFpsr, "restore original FPCR/FPSR after scope");
#endif
    }
    std::printf("{\"scope\":\"arithmetic-diagnostics-not-consumer-admission\",\"fp_scopes\":%d,\"checks\":%u,\"failures\":%u,\"largest_absolute_difference\":%.21Lg}\n",
                scopes, checks, failures, largestAbsoluteDifference);
    return failures ? 1 : 0;
}

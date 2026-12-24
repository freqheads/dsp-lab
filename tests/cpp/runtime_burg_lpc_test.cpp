// SPDX-License-Identifier: MIT
// Direct polynomial-error oracle; deliberately does not reuse residual updates.
#include <dsp_lab/runtime_burg_lpc.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <vector>

namespace {
using namespace dsp_lab::runtime;
bool track = false;
std::size_t allocations = 0;
void check(bool value, const char* message) {
    if (!value) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
void near(double value, long double expected, long double tolerance, const char* message) {
    if (!std::isfinite(value) || std::abs(value - expected) > tolerance) {
        std::fprintf(stderr, "FAIL: %s actual %.17g expected %.21Lg\n", message, value, expected);
        std::exit(1);
    }
}
bool same(const LpcModel& a, const LpcModel& b) {
    return a.order == b.order && a.a == b.a && a.predictionError == b.predictionError && a.valid == b.valid;
}
bool same(const BurgLpcDiagnostics& a, const BurgLpcDiagnostics& b) {
    return a.initialMeanSquare == b.initialMeanSquare && a.reflection == b.reflection &&
        a.maximumAbsoluteRawReflection == b.maximumAbsoluteRawReflection && a.clippedStages == b.clippedStages;
}
struct Oracle {
    std::array<long double, 25> a{1.L}, reflection{};
    long double energy = 0.;
};
Oracle directOracle(const std::vector<double>& x, std::size_t order, double limit) {
    Oracle result;
    for (double value : x) result.energy += static_cast<long double>(value) * value;
    result.energy /= x.size();
    for (std::size_t stage = 1; stage <= order; ++stage) {
        long double cross = 0., denominator = 0.;
        // Reevaluate both errors from the ORIGINAL samples and polynomial.
        for (std::size_t i = stage; i < x.size(); ++i) {
            long double forward = 0., backward = 0.;
            for (std::size_t j = 0; j < stage; ++j) {
                forward += result.a[j] * x[i - j];
                backward += result.a[j] * x[i - stage + j];
            }
            cross += forward * backward;
            denominator += forward * forward + backward * backward;
        }
        const auto k = std::clamp(-2 * cross / denominator,
            -static_cast<long double>(limit), static_cast<long double>(limit));
        result.reflection[stage] = k;
        const auto old = result.a;
        for (std::size_t j = 1; j < stage; ++j) result.a[j] = old[j] + k * old[stage - j];
        result.a[stage] = k;
        result.energy *= 1 - k * k;
    }
    return result;
}
std::vector<double> noise(std::size_t count) {
    std::vector<double> values(count);
    unsigned state = 937;
    for (auto& value : values) {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        value = double(state) / 4294967296. - .5;
    }
    return values;
}
void oracle() {
    BurgLpcScratch<1024> scratch;
    const std::vector<double> exact{1, 2, 3, 4};
    LpcModel model;
    BurgLpcDiagnostics diagnostics;
    check(analyzeBurgLpc(exact.data(), exact.size(), 2, .999, scratch, model, &diagnostics), "exact rational case");
    near(model.a[1], -59168.L / 32809, 1e-15L, "exact rational a1");
    near(model.a[2], 3581.L / 3815, 1e-15L, "exact rational a2");
    near(model.predictionError, (15.L / 2) * (249.L / 1849) * (1730664.L / 14554225), 1e-15L, "exact rational error");
    check(analyzeBurgLpc(exact.data(), exact.size(), 2, .5, scratch, model, &diagnostics), "binding clipping case");
    near(model.a[1], -8.L / 21, 1e-15L, "clipped errors feed subsequent a1");
    near(model.a[2], -5.L / 21, 1e-15L, "clipped errors feed subsequent a2");
    near(model.predictionError, 260.L / 49, 1e-14L, "clipped recursion error");
    check(diagnostics.clippedStages == 1 && diagnostics.reflection[1] == -.5, "clip diagnostics");
    near(diagnostics.maximumAbsoluteRawReflection, 40.L / 43, 1e-15L, "raw reflection diagnostic");
    for (const auto count : {25U, 64U, 513U, 1024U}) {
        auto x = noise(count);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] += .5 * std::sin(.19 * i);
        const auto before = x;
        for (const auto order : {1U, 2U, 8U, 24U}) for (double limit : {.2, .999}) {
            const auto expected = directOracle(x, order, limit);
            check(analyzeBurgLpc(x.data(), x.size(), order, limit, scratch, model, &diagnostics), "direct polynomial oracle case");
            for (std::size_t j = 0; j <= order; ++j) {
                near(model.a[j], expected.a[j], 2e-11L, "direct polynomial coefficient oracle");
                near(diagnostics.reflection[j], expected.reflection[j], 2e-12L, "direct polynomial reflection oracle");
            }
            near(model.predictionError, expected.energy, 2e-12L, "direct polynomial energy oracle");
            for (std::size_t j = order + 1; j <= LpcModel::maxOrder; ++j)
                check(model.a[j] == 0. && diagnostics.reflection[j] == 0., "unused entries cleared");
        }
        check(x == before, "input samples unchanged");
    }
}
void properties() {
    const auto x = noise(1024);
    BurgLpcScratch<1024> scratch;
    LpcModel reference, model;
    BurgLpcDiagnostics a, b;
    check(analyzeBurgLpc(x.data(), x.size(), 24, .995, scratch, reference, &a), "maximum order fit");
    for (double scale : {-8., -.125, .5, 1e-40, 1e40}) {
        auto scaled = x;
        for (auto& value : scaled) value *= scale;
        check(analyzeBurgLpc(scaled.data(), scaled.size(), 24, .995, scratch, model, &b), "scaled fit");
        for (std::size_t j = 0; j <= 24; ++j) {
            near(model.a[j], reference.a[j], 2e-13L, "coefficient scale and polarity invariance");
            near(b.reflection[j], a.reflection[j], 2e-13L, "reflection scale and polarity invariance");
        }
        const long double expected = static_cast<long double>(reference.predictionError) * scale * scale;
        near(model.predictionError, expected, expected * 2e-13L, "energy scales by amplitude squared");
    }
    auto reversed = x;
    std::reverse(reversed.begin(), reversed.end());
    check(analyzeBurgLpc(reversed.data(), reversed.size(), 24, .995, scratch, model), "time reversal fit");
    for (std::size_t j = 0; j <= 24; ++j) near(model.a[j], reference.a[j], 2e-13L, "time reversal invariance");
    // Independent Schur step-down verifies strict stability of this well-conditioned model.
    std::array<long double, 25> reduced{};
    for (std::size_t j = 0; j <= 24; ++j) reduced[j] = reference.a[j];
    for (std::size_t stage = 24; stage > 0; --stage) {
        const auto reflection = reduced[stage];
        check(std::abs(reflection) < .995L, "independent step-down stable");
        near(a.reflection[stage], reflection, 2e-12L, "independent step-down agrees with diagnostics");
        const auto old = reduced;
        for (std::size_t j = 1; j < stage; ++j)
            reduced[j] = (old[j] - reflection * old[stage - j]) / (1 - reflection * reflection);
    }
    std::array<double, 32> constant{};
    constant.fill(2.);
    check(analyzeBurgLpc(constant.data(), constant.size(), 3, .5, scratch, model, &b), "constant input not mean-subtracted");
    check(b.clippedStages == 3 && b.initialMeanSquare == 4., "constant clipping and physical energy");
    near(model.predictionError, 4.L * .75L * .75L * .75L, 0., "constant clipped recursion energy");
    auto windowed = x;
    for (std::size_t i = 0; i < windowed.size(); ++i)
        windowed[i] *= .5 - .5 * std::cos(6.283185307179586 * i / (windowed.size() - 1));
    const auto expected = directOracle(windowed, 8, .995);
    check(analyzeBurgLpc(windowed.data(), windowed.size(), 8, .995, scratch, model), "caller prewindowed samples accepted");
    for (std::size_t j = 0; j <= 8; ++j) near(model.a[j], expected.a[j], 2e-12L, "prewindowed oracle agreement");
}
void signals() {
    constexpr std::size_t count = 16384;
    auto x = noise(count);
    BurgLpcScratch<count> scratch;
    LpcModel model;
    check(analyzeBurgLpc(x.data(), x.size(), 12, .999, scratch, model), "white noise fit");
    for (std::size_t j = 1; j <= model.order; ++j) check(std::abs(model.a[j]) < .04, "white noise coefficients near zero");
    near(model.predictionError, 1.L / 12, .003L, "white noise variance");
    // Stable AR(2), known denominator 1-1.4 z^-1+.65 z^-2, synthetic excitation.
    for (std::size_t i = 2; i < x.size(); ++i) x[i] += 1.4 * x[i - 1] - .65 * x[i - 2];
    check(analyzeBurgLpc(x.data(), x.size(), 2, .999, scratch, model), "known AR2 fit");
    near(model.a[1], -1.4L, .025L, "AR2 a1 sign and magnitude");
    near(model.a[2], .65L, .025L, "AR2 a2 sign and magnitude");
    long double sourceCross = 0., sourceEnergy = 0., residualCross = 0., residualEnergy = 0., previous = 0.;
    for (std::size_t i = 3; i < x.size(); ++i) {
        const long double residual = x[i] + model.a[1] * x[i - 1] + model.a[2] * x[i - 2];
        sourceCross += static_cast<long double>(x[i]) * x[i - 1]; sourceEnergy += static_cast<long double>(x[i]) * x[i];
        residualCross += residual * previous; residualEnergy += residual * residual; previous = residual;
    }
    check(std::abs(sourceCross / sourceEnergy) > .7L && std::abs(residualCross / residualEnergy) < .025L,
        "AR inverse residual removes lag-one correlation");
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = .2 * std::sin(.31 * i + .73);
    check(analyzeBurgLpc(x.data(), x.size(), 2, .99999999, scratch, model), "finite sine fit");
    const auto finiteSine = directOracle(x, 2, .99999999);
    near(model.a[1], finiteSine.a[1], 2e-11L, "finite sine independent polynomial a1");
    near(model.a[2], finiteSine.a[2], 2e-11L, "finite sine independent polynomial a2");
    // Finite-window Burg does not exactly recover the infinite-sine polynomial.
    near(model.a[1], -2.L * std::cos(.31L), 4.L / count, "long sine approximate a1");
    near(model.a[2], 1.L, 4.L / count, "long sine approximate a2");
}
void failures() {
    BurgLpcScratch<32> scratch;
    std::array<double, 32> x{}; x.fill(.2);
    LpcModel output; output.order = 1; output.a[1] = -.7; output.predictionError = 3.; output.valid = true;
    const auto saved = output;
    BurgLpcDiagnostics diagnostics; diagnostics.initialMeanSquare = 17.; diagnostics.reflection.fill(.2);
    diagnostics.maximumAbsoluteRawReflection = .8; diagnostics.clippedStages = 9;
    const auto savedDiagnostics = diagnostics;
    auto rejects = [&](const double* data, std::size_t count, std::size_t order, double limit) {
        check(!analyzeBurgLpc(data, count, order, limit, scratch, output, &diagnostics), "invalid Burg fit rejected");
        check(same(output, saved) && same(diagnostics, savedDiagnostics), "model and diagnostics transactional");
    };
    rejects(nullptr, 32, 2, .99);
    rejects(x.data(), 32, 0, .99); rejects(x.data(), 32, 25, .99);
    rejects(x.data(), 0, 1, .99); rejects(x.data(), 2, 2, .99);
    // Invalid counts must be rejected before reading the supplied short span.
    double single = 1.;
    rejects(&single, 33, 2, .99); rejects(&single, std::numeric_limits<std::size_t>::max(), 2, .99);
    for (double limit : {0., -1., 1., 2., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
        rejects(x.data(), x.size(), 2, limit);
    for (double value : {0., 1e-300, 1e300, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        auto bad = x; bad.fill(value); rejects(bad.data(), bad.size(), 2, .99);
    }
    auto bad = x; bad.back() = std::numeric_limits<double>::quiet_NaN(); rejects(bad.data(), bad.size(), 2, .99);
    // Input variance is a representable subnormal; later error is not. This
    // checks failure after several valid stages, rather than only input range.
    bad.fill(1e-160); rejects(bad.data(), bad.size(), 24, .999);
    const std::array<double, 3> undefinedStage{0., 1., 0.};
    rejects(undefinedStage.data(), undefinedStage.size(), 2, .99);
    check(analyzeBurgLpc(undefinedStage.data(), undefinedStage.size(), 1, .99, scratch, output), "undefined higher stage does not invalidate requested lower stage");
    const std::array<double, 2> minimum{1., 2.};
    check(analyzeBurgLpc(minimum.data(), minimum.size(), 1, .99, scratch, output), "minimal count order+1 succeeds");
    BurgLpcScratch<0> empty;
    check(!analyzeBurgLpc(&single, 1, 1, .99, empty, output), "zero capacity usable as rejected configuration");
    LpcModel withDiagnostics, withoutDiagnostics;
    check(analyzeBurgLpc(x.data(), x.size(), 24, .99, scratch, withDiagnostics, &diagnostics) &&
          analyzeBurgLpc(x.data(), x.size(), 24, .99, scratch, withoutDiagnostics) && same(withDiagnostics, withoutDiagnostics),
          "reused scratch and optional diagnostics do not change model");
}
void allocation() {
    const auto x = noise(512);
    BurgLpcScratch<512> scratch;
    LpcModel output; BurgLpcDiagnostics diagnostics;
    track = true;
    bool accepted = true;
    for (int i = 0; i < 16; ++i) {
        accepted = analyzeBurgLpc(x.data(), x.size(), 24, .999, scratch, output, &diagnostics) && accepted;
        accepted = !analyzeBurgLpc(nullptr, x.size(), 24, .999, scratch, output, &diagnostics) && accepted;
    }
    track = false;
    check(accepted && allocations == 0, "successful and failed analysis allocate no C++ memory");
}
int fitFromInput() {
    std::size_t count = 0, order = 0; double limit = 0.;
    if (std::scanf("%zu %zu %lf", &count, &order, &limit) != 3 || count > 1024) return 2;
    std::array<double, 1024> x{};
    for (std::size_t i = 0; i < count; ++i) if (std::scanf("%lf", &x[i]) != 1) return 2;
    BurgLpcScratch<1024> scratch; LpcModel model; BurgLpcDiagnostics diagnostics;
    if (!analyzeBurgLpc(x.data(), count, order, limit, scratch, model, &diagnostics)) return 3;
    for (std::size_t j = 0; j <= order; ++j) std::printf("%.17g ", model.a[j]);
    std::printf("%.17g\n", model.predictionError);
    return 0;
}
} // namespace

#if defined(__GNUC__) || defined(__clang__)
#define BURG_NOINLINE __attribute__((noinline))
#else
#define BURG_NOINLINE
#endif
BURG_NOINLINE void* operator new(std::size_t size) {
    if (track) ++allocations;
    if (void* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
BURG_NOINLINE void* operator new[](std::size_t size) { return ::operator new(size); }
BURG_NOINLINE void operator delete(void* p) noexcept { std::free(p); }
BURG_NOINLINE void operator delete[](void* p) noexcept { std::free(p); }
BURG_NOINLINE void operator delete(void* p, std::size_t) noexcept { std::free(p); }
BURG_NOINLINE void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
BURG_NOINLINE void* operator new(std::size_t size, std::align_val_t alignment) {
    if (track) ++allocations;
    void* p = nullptr;
    if (posix_memalign(&p, static_cast<std::size_t>(alignment), size ? size : 1) == 0) return p;
    throw std::bad_alloc();
}
BURG_NOINLINE void* operator new[](std::size_t size, std::align_val_t alignment) { return ::operator new(size, alignment); }
BURG_NOINLINE void operator delete(void* p, std::align_val_t) noexcept { std::free(p); }
BURG_NOINLINE void operator delete[](void* p, std::align_val_t) noexcept { std::free(p); }
BURG_NOINLINE void operator delete(void* p, std::size_t, std::align_val_t) noexcept { std::free(p); }
BURG_NOINLINE void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { std::free(p); }
int main(int argc, char**) {
    if (argc > 1) return fitFromInput();
    oracle(); properties(); signals(); failures(); allocation();
    std::puts("Burg LPC independent contracts passed");
}

// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_lpc_conditioning.hpp>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

namespace {
using namespace dsp_lab::runtime;
bool track = false;
std::size_t allocations = 0;
void check(bool value, const char* name) {
    if (!value) { std::fprintf(stderr, "FAIL: %s\n", name); std::exit(1); }
}
bool fieldsEqual(const LpcModel& a, const LpcModel& b) {
    return a.order == b.order && a.valid == b.valid &&
        std::memcmp(a.a.data(), b.a.data(), sizeof(a.a)) == 0 &&
        std::memcmp(&a.predictionError, &b.predictionError, sizeof(double)) == 0;
}
LpcModel fixture() {
    LpcModel a; a.order = 2; a.valid = true; a.predictionError = .125;
    a.a[1] = -1.4; a.a[2] = .65; a.a[9] = -0.; return a;
}
void contracts() {
    auto source = fixture();
    const auto saved = source;
    LpcModel result;
    check(expandLpcBandwidth(source, 1., result) && fieldsEqual(source, result), "scale1 exact field copy");
    check(expandLpcBandwidth(source, .5, result), "simple model accepted");
    check(result.a[0] == 1. && result.a[1] == -.7 && result.a[2] == .1625,
          "exact binary scale oracle");
    check(result.predictionError == source.predictionError && std::signbit(result.a[9]),
          "original fit error and inactive fields retained");
    check(fieldsEqual(source, saved), "separate source unchanged");
    auto inplace = source;
    check(expandLpcBandwidth(inplace, .5, inplace) && fieldsEqual(inplace, result), "inplace matches separate output");
    for (double radius : {.1, .7, .9999}) for (double angle : {.01, .3, 1.8, 3.1})
        for (double gamma : {.125, .8, .999}) {
            source = fixture(); source.a[1] = -2. * radius * std::cos(angle); source.a[2] = radius * radius;
            check(expandLpcBandwidth(source, gamma, result), "known conjugate model accepted");
            for (double omega : {0., .1, .3, 1., 2., 3.141592653589793}) {
                const auto z = std::polar(1., -omega);
                const auto actual = 1. + result.a[1] * z + result.a[2] * z * z;
                const auto expected = (1. - gamma * std::polar(radius, angle) * z) *
                                      (1. - gamma * std::polar(radius, -angle) * z);
                check(std::abs(actual - expected) < 2e-15, "independent factored transfer oracle");
            }
            const auto discriminant = std::complex<double>(result.a[1] * result.a[1] - 4. * result.a[2], 0.);
            const auto pole = (-result.a[1] + std::sqrt(discriminant)) * .5;
            check(std::abs(std::abs(pole) - radius * gamma) < 2e-12, "factored pole radial scale");
            check(std::abs(std::abs(std::arg(pole)) - angle) < 2e-10, "factored pole angle retained within numerical scale");
        }
    source = fixture(); source.order = 24;
    for (std::size_t k = 1; k <= 24; ++k) source.a[k] = (k % 2 ? -1. : 1.) * double(k);
    check(expandLpcBandwidth(source, .5, result), "maximum order");
    for (std::size_t k = 1; k <= 24; ++k)
        check(result.a[k] == std::ldexp(source.a[k], -int(k)), "maximum-order exact powers");
    source.a[24] = 1e300;
    check(expandLpcBandwidth(source, 1e-20, result) && result.a[24] > 0.,
          "large coefficient survives otherwise-underflowed shared power");
    source.a[24] = std::numeric_limits<double>::denorm_min();
    check(expandLpcBandwidth(source, .125, result) && result.a[24] == 0., "final coefficient underflow accepted");
}
void failures() {
    const auto source = fixture();
    auto output = source; output.a[1] = 17.; output.predictionError = -0.;
    const auto saved = output;
    auto rejects = [&](const LpcModel& input, double gamma) {
        check(!expandLpcBandwidth(input, gamma, output) && fieldsEqual(output, saved), "invalid input transactional");
        auto alias = input;
        const auto aliasSaved = alias;
        check(!expandLpcBandwidth(alias, gamma, alias) && fieldsEqual(alias, aliasSaved), "invalid inplace transactional");
    };
    for (double gamma : {0., -1., 1.01, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) rejects(source, gamma);
    for (std::size_t order : {0U, 25U}) { auto bad = source; bad.order = order; rejects(bad, .9); }
    auto bad = source; bad.valid = false; rejects(bad, .9);
    bad = source; bad.a[0] = .9; rejects(bad, .9);
    bad = source; bad.predictionError = -1.; rejects(bad, .9);
    for (double value : {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        bad = source; bad.predictionError = value; rejects(bad, .9);
        bad = source; bad.a[1] = value; rejects(bad, .9);
    }
}
void allocation() {
    auto input = fixture(); input.order = 24;
    LpcModel output;
    const auto initial = allocations;
    void* (*volatile allocate)(std::size_t) = &::operator new;
    track = true;
    void* positive = allocate(sizeof(double)); ::operator delete(positive);
    track = false;
    check(allocations > initial, "allocation hook positive control");
    const auto before = allocations;
    bool good = true; track = true;
    for (int i = 0; i < 100; ++i) {
        good = expandLpcBandwidth(input, .99, output) && good;
        good = expandLpcBandwidth(output, 1., output) && good;
        good = !expandLpcBandwidth(input, 0., output) && good;
    }
    track = false;
    check(good && allocations == before, "success/failure/inplace no C++ allocation");
}
int fromInput() {
    LpcModel input; double gamma = 0.;
    if (std::scanf("%zu %lf", &input.order, &gamma) != 2 || input.order > 24) return 2;
    input.valid = true; input.predictionError = .125;
    for (std::size_t k = 1; k <= input.order; ++k)
        if (std::scanf("%lf", &input.a[k]) != 1) return 2;
    LpcModel output;
    if (!expandLpcBandwidth(input, gamma, output)) return 3;
    for (std::size_t k = 0; k <= output.order; ++k) std::printf("%.17g ", output.a[k]);
    std::puts(""); return 0;
}
} // namespace
#if defined(__GNUC__) || defined(__clang__)
#define LPC_CONDITIONING_NOINLINE __attribute__((noinline))
#else
#define LPC_CONDITIONING_NOINLINE
#endif
LPC_CONDITIONING_NOINLINE void* operator new(std::size_t size) {
    if (track) ++allocations;
    if (void* pointer = std::malloc(size ? size : 1)) return pointer;
    throw std::bad_alloc();
}
LPC_CONDITIONING_NOINLINE void operator delete(void* pointer) noexcept { std::free(pointer); }
LPC_CONDITIONING_NOINLINE void* operator new[](std::size_t size) { return ::operator new(size); }
LPC_CONDITIONING_NOINLINE void operator delete[](void* pointer) noexcept { ::operator delete(pointer); }
#if defined(__cpp_sized_deallocation)
LPC_CONDITIONING_NOINLINE void operator delete(void* pointer, std::size_t) noexcept { ::operator delete(pointer); }
LPC_CONDITIONING_NOINLINE void operator delete[](void* pointer, std::size_t) noexcept { ::operator delete(pointer); }
#endif
int main(int argc, char**) {
    if (argc > 1) return fromInput();
    contracts(); failures(); allocation();
    std::puts("LPC bandwidth independent contracts passed"); return 0;
}

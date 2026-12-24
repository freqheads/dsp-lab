// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_spline.hpp>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

namespace {
bool tracking = false;
std::size_t allocations = 0, deallocations = 0;
int failures = 0;
#define CHECK(expression) do { if (!(expression)) { \
  std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expression); ++failures; } } while (false)
bool close(double a, double b, double tolerance = 2.e-12) {
    return std::abs(a - b) <= tolerance * std::max(1., std::max(std::abs(a), std::abs(b)));
}
}
void* operator new(std::size_t n) {
    if (tracking) ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { if (tracking) ++deallocations; std::free(p); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
#if defined(__cpp_sized_deallocation)
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }
#endif

int main(int argc, char** argv) {
    using Spline = dsp_lab::runtime::UniformNaturalCubicSpline<64>;
    if (argc == 2 && std::strcmp(argv[1], "--sample") == 0) {
        std::size_t count = 0, queries = 0; double origin = 0., spacing = 0.;
        if (std::scanf("%zu %zu %lf %lf", &count, &queries, &origin, &spacing) != 4 || count > 64)
            return 2;
        std::array<double, 64> values{};
        for (std::size_t i = 0; i < count; ++i) if (std::scanf("%lf", &values[i]) != 1) return 3;
        Spline spline;
        if (!spline.prepare(values.data(), count, origin, spacing)) return 4;
        for (std::size_t i = 0; i < queries; ++i) {
            double x = 0.; if (std::scanf("%lf", &x) != 1) return 5;
            for (unsigned derivative = 0; derivative < 3; ++derivative) {
                double value = 0.; if (!spline.evaluate(x, value, derivative)) return 6;
                std::printf("%.17g%c", value, derivative == 2 ? '\n' : ' ');
            }
        }
        return 0;
    }
    tracking = true;
    void* positive = ::operator new(24); ::operator delete(positive);
    tracking = false;
    CHECK(allocations > 0 && deallocations > 0);
    allocations = deallocations = 0;
    tracking = true;
    Spline spline;
    double output = 12345.;
    CHECK(!spline.valid() && spline.size() == 0);
    CHECK(!spline.evaluate(0., output) && output == 12345.);
    const double line[] = {4., 10.};
    CHECK(spline.prepare(line, 2, -3., 2.));
    CHECK(spline.valid() && spline.size() == 2 && spline.origin() == -3. &&
          spline.spacing() == 2. && spline.end() == -1.);
    CHECK(spline.evaluate(-2., output) && output == 7.);
    CHECK(spline.evaluate(-2., output, 1) && output == 3.);
    CHECK(spline.evaluate(-2., output, 2) && output == 0.);
    std::array<double, 64> values{};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = std::sin(.73 * double(i)) + .012 * double(i * i);
    const auto retained = values;
    CHECK(spline.prepare(values.data(), values.size(), -1.25, .125));
    CHECK(values == retained);
    for (std::size_t i = 0; i < values.size(); ++i) {
        const double x = -1.25 + .125 * double(i);
        CHECK(spline.evaluate(x, output) && output == values[i]);
        if (i && i + 1 < values.size()) {
            for (unsigned derivative = 0; derivative < 3; ++derivative) {
                double left = 0., right = 0.;
                CHECK(spline.evaluate(std::nextafter(x, -INFINITY), left, derivative));
                CHECK(spline.evaluate(std::nextafter(x, INFINITY), right, derivative));
                CHECK(close(left, right, 2.e-11));
            }
        }
    }
    CHECK(spline.evaluate(spline.origin(), output, 2) && output == 0.);
    CHECK(spline.evaluate(spline.end(), output, 2) && output == 0.);
    values[0] = 99.;
    CHECK(spline.evaluate(-1.25, output) && output == retained[0]);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const double huge = std::numeric_limits<double>::max();
    for (const double invalid : {nan, inf, -inf, -2., 9.}) {
        output = 12345.; CHECK(!spline.evaluate(invalid, output) && output == 12345.);
    }
    output = 12345.; CHECK(!spline.evaluate(0., output, 3) && output == 12345.);
    auto failed = [&](const double* data, std::size_t count, double origin, double spacing) {
        CHECK(spline.prepare(retained.data(), retained.size()));
        CHECK(!spline.prepare(data, count, origin, spacing));
        CHECK(!spline.valid() && spline.size() == 0);
        output = 12345.; CHECK(!spline.evaluate(0., output) && output == 12345.);
    };
    failed(nullptr, 2, 0., 1.); failed(line, 1, 0., 1.); failed(line, 65, 0., 1.);
    for (const double invalid : {nan, inf, -inf}) failed(line, 2, invalid, 1.);
    for (const double invalid : {nan, inf, -inf, 0., -1.}) failed(line, 2, 0., invalid);
    failed(retained.data(), 8, 1.e30, 1.);
    failed(retained.data(), 3, 1.e308, 1.e308);
    for (const double invalid : {nan, inf, -inf}) {
        const double bad[] = {0., invalid, 1.}; failed(bad, 3, 0., 1.);
    }
    const double overflow[] = {-huge, huge, -huge}; failed(overflow, 3, 0., 1.);
    const double extremeLine[] = {-huge, huge};
    CHECK(spline.prepare(extremeLine, 2));
    CHECK(spline.evaluate(.5, output) && output == 0.);
    output = 12345.; CHECK(!spline.evaluate(.5, output, 1) && output == 12345.);
    const double constant[] = {5.25, 5.25, 5.25, 5.25};
    CHECK(spline.prepare(constant, 4, 2., .25));
    for (int i = 0; i <= 60; ++i) {
        const double x = 2. + double(i) / 80.;
        CHECK(spline.evaluate(x, output) && close(output, 5.25));
        CHECK(spline.evaluate(x, output, 1) && output == 0.);
        CHECK(spline.evaluate(x, output, 2) && output == 0.);
    }
    spline.reset(); CHECK(!spline.valid() && spline.size() == 0);
    dsp_lab::runtime::UniformNaturalCubicSpline<2, float> floatSpline;
    const float floatLine[] = {-2.f, 2.f}; float f = 0;
    CHECK(floatSpline.prepare(floatLine, 2));
    CHECK(floatSpline.evaluate(.25f, f) && f == -1.f);
    CHECK(floatSpline.evaluate(.25f, f, 1) && f == 4.f);
    CHECK(floatSpline.evaluate(.25f, f, 2) && f == 0.f);
    // Exercise the production-sized bounded storage and maximum active prefix.
    dsp_lab::runtime::UniformNaturalCubicSpline<4096> large;
    std::array<double, 4096> largeValues{};
    for (std::size_t i = 0; i < largeValues.size(); ++i) largeValues[i] = .125 * double(i) - 200.;
    CHECK(large.prepare(largeValues.data(), largeValues.size(), 1., 1.));
    for (std::size_t i = 0; i + 1 < largeValues.size(); i += 3) {
        CHECK(large.evaluate(double(i) + 1.5, output) && output == .125 * (double(i) + .5) - 200.);
        CHECK(large.evaluate(double(i) + 1.5, output, 1) && output == .125);
        CHECK(large.evaluate(double(i) + 1.5, output, 2) && output == 0.);
    }
    largeValues.back() = nan;
    CHECK(!large.prepare(largeValues.data(), largeValues.size()) && !large.valid());
    largeValues.back() = .125 * double(largeValues.size() - 1) - 200.;
    CHECK(large.prepare(largeValues.data(), largeValues.size()));
    const double tiny = std::numeric_limits<double>::denorm_min();
    const double tinyValues[] = {0., tiny, 0.};
    CHECK(spline.prepare(tinyValues, 3));
    CHECK(spline.evaluate(1., output) && output == tiny);
    tracking = false;
    CHECK(allocations == 0 && deallocations == 0);
    if (failures) return 1;
    std::puts("Uniform natural spline independent contracts passed");
    return 0;
}

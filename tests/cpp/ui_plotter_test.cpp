// SPDX-License-Identifier: MIT
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dsp_lab/ui_plotter.hpp>
#include <limits>
#include <new>
#include <type_traits>

namespace {
bool trackAllocations = false;
std::size_t allocationCount = 0;
using namespace dsp_lab::ui;

void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

bool close(double a, double b) { return std::abs(a - b) < 1e-11; }

void expected(PlotterDirection direction, const std::array<double, 8>& values) {
    const auto g = scalarPlotterGeometry(.25, 0., 1., .5, 12., 100., direction);
    const std::array<double, 8> actual{{g.lineStart.x, g.lineStart.y, g.lineEnd.x,
        g.lineEnd.y, g.fillRect.x, g.fillRect.y, g.fillRect.width, g.fillRect.height}};
    check(g.valid, "known geometry is valid");
    for (std::size_t i = 0; i < values.size(); ++i)
        check(actual[i] == values[i], "direction and fill match hand-calculated coordinates");
}

void knownGeometry() {
    expected(PlotterDirection::Up,    {{0., 75., 12., 75., 0., 50., 12., 25.}});
    expected(PlotterDirection::Down,  {{0., 25., 12., 25., 0., 25., 12., 25.}});
    expected(PlotterDirection::Left,  {{9., 0., 9., 100., 6., 0., 3., 100.}});
    expected(PlotterDirection::Right, {{3., 0., 3., 100., 3., 0., 3., 100.}});
    const auto mapped = scalarPlotterGeometry(.375, .125, .875, .125,
                                              18., 90., PlotterDirection::Up);
    check(mapped.valid && close(mapped.lineStart.y, 60.) &&
          close(mapped.fillRect.y, 60.) && close(mapped.fillRect.height, 30.),
          "explicit data interval maps both current value and fill baseline");
    const auto endpoints = scalarPlotterGeometry(.875, .125, .875, .875,
                                                18., 90., PlotterDirection::Up);
    check(endpoints.valid && endpoints.lineStart.y == 0. &&
          endpoints.fillRect.height == 0., "equal value and zero give an empty fill");
    const double huge = std::numeric_limits<double>::max();
    const auto clamped = scalarPlotterGeometry(huge, -.5, .5, -huge,
                                              12., 100., PlotterDirection::Right);
    check(clamped.valid && clamped.lineStart.x == 12. && clamped.fillRect.x == 0. &&
          clamped.fillRect.width == 12., "large finite outliers clamp without subtract overflow");
    const auto reversed = scalarPlotterGeometry(-huge, -.5, .5, huge,
                                               12., 100., PlotterDirection::Down);
    check(reversed.valid && reversed.lineStart.y == 0. && reversed.fillRect.height == 100.,
          "both fill directions cover clamped endpoints");
    const auto tiny = scalarPlotterGeometry(std::numeric_limits<double>::denorm_min(),
        0., std::numeric_limits<double>::denorm_min(), 0., 1., 1., PlotterDirection::Up);
    check(tiny.valid && tiny.lineStart.y == 0. && tiny.fillRect.height == 1.,
          "finite positive subnormal data interval accepts exact endpoint");
}

void invalidInputs() {
    const auto invalid = [](const PlotterGeometry& g) {
        check(!g.valid && g.lineStart.x == 0. && g.lineStart.y == 0. &&
              g.lineEnd.x == 0. && g.lineEnd.y == 0. && g.fillRect.x == 0. &&
              g.fillRect.y == 0. && g.fillRect.width == 0. && g.fillRect.height == 0.,
              "invalid input returns a deterministic all-zero invalid aggregate");
    };
    const std::array<double, 3> bad{{std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()}};
    for (std::size_t i = 0; i < 6; ++i)
        for (double b : bad) {
            std::array<double, 6> args{{.5, 0., 1., 0., 12., 100.}};
            args[i] = b;
            invalid(scalarPlotterGeometry(args[0], args[1], args[2], args[3], args[4],
                                          args[5], PlotterDirection::Up));
        }
    invalid(scalarPlotterGeometry(.5, 1., 1., 0., 12., 100., PlotterDirection::Up));
    invalid(scalarPlotterGeometry(.5, 1., 0., 0., 12., 100., PlotterDirection::Up));
    invalid(scalarPlotterGeometry(.5, -std::numeric_limits<double>::max(),
        std::numeric_limits<double>::max(), 0., 12., 100., PlotterDirection::Up));
    for (double dimension : {0., -1.}) {
        invalid(scalarPlotterGeometry(.5, 0., 1., 0., dimension, 100., PlotterDirection::Up));
        invalid(scalarPlotterGeometry(.5, 0., 1., 0., 12., dimension, PlotterDirection::Up));
    }
    invalid(scalarPlotterGeometry(.5, 0., 1., 0., 12., 100.,
                                  static_cast<PlotterDirection>(999)));
}

void boundedAndSymmetric() {
    constexpr double w = 37.5, h = 91.25;
    for (int i = -100; i <= 200; ++i) {
        const double value = double(i) / 100.;
        const auto up = scalarPlotterGeometry(value, -.25, 1.25, .25, w, h, PlotterDirection::Up);
        const auto down = scalarPlotterGeometry(value, -.25, 1.25, .25, w, h, PlotterDirection::Down);
        const auto left = scalarPlotterGeometry(value, -.25, 1.25, .25, w, h, PlotterDirection::Left);
        const auto right = scalarPlotterGeometry(value, -.25, 1.25, .25, w, h, PlotterDirection::Right);
        check(close(up.lineStart.y + down.lineStart.y, h) &&
              close(left.lineStart.x + right.lineStart.x, w), "opposite directions mirror");
        check(close(up.fillRect.height, down.fillRect.height) &&
              close(left.fillRect.width, right.fillRect.width), "mirroring preserves fill extent");
        for (const auto& g : {up, down, left, right}) {
            check(g.valid, "finite ordered inputs remain valid");
            for (const auto& p : {g.lineStart, g.lineEnd})
                check(p.x >= 0. && p.x <= w && p.y >= 0. && p.y <= h,
                      "line endpoints lie inside inclusive local bounds");
            check(g.fillRect.x >= 0. && g.fillRect.y >= 0. && g.fillRect.width >= 0. &&
                  g.fillRect.height >= 0. && g.fillRect.x + g.fillRect.width <= w + 1e-12 &&
                  g.fillRect.y + g.fillRect.height <= h + 1e-12,
                  "fill rectangle is nonnegative and bounded");
        }
    }
}

void allocationContract() {
    trackAllocations = true;
    void* deliberate = ::operator new(8);
    trackAllocations = false;
    ::operator delete(deliberate);
    check(allocationCount == 1, "allocation probe observes deliberate allocation");
    allocationCount = 0;
    volatile double used = 0.;
    trackAllocations = true;
    for (int i = 0; i < 10000; ++i) {
        const auto g = scalarPlotterGeometry(double(i % 1001) / 1000., .1, .9, .5,
            37.5, 91.25, static_cast<PlotterDirection>(unsigned(i) % 4));
        used = used + g.lineStart.x + g.lineEnd.y + g.fillRect.width;
    }
    trackAllocations = false;
    check(used > 0. && allocationCount == 0, "geometry owns no dynamic allocations");
}
} // namespace

#if defined(__GNUC__) || defined(__clang__)
#define DSP_LAB_TEST_NOINLINE __attribute__((noinline))
#else
#define DSP_LAB_TEST_NOINLINE
#endif
DSP_LAB_TEST_NOINLINE void* operator new(std::size_t n) {
    if (trackAllocations)
        ++allocationCount;
    if (void* p = std::malloc(n ? n : 1))
        return p;
    throw std::bad_alloc();
}
DSP_LAB_TEST_NOINLINE void operator delete(void* p) noexcept { std::free(p); }
DSP_LAB_TEST_NOINLINE void* operator new[](std::size_t n) { return ::operator new(n); }
DSP_LAB_TEST_NOINLINE void operator delete[](void* p) noexcept { ::operator delete(p); }
DSP_LAB_TEST_NOINLINE void operator delete(void* p, std::size_t) noexcept { std::free(p); }
DSP_LAB_TEST_NOINLINE void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

int main() {
    static_assert(std::is_trivially_copyable<dsp_lab::ui::PlotterGeometry>::value,
                  "geometry result is a plain caller-owned value");
    static_assert(noexcept(dsp_lab::ui::scalarPlotterGeometry(0., 0., 1., 0., 1., 1.,
        dsp_lab::ui::PlotterDirection::Up)), "geometry does not throw");
    knownGeometry();
    invalidInputs();
    boundedAndSymmetric();
    allocationContract();
    std::puts("scalar Plotter geometry contracts passed");
}

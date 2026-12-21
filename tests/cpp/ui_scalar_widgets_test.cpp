// SPDX-License-Identifier: MIT
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dsp_lab/ui_scalar_widgets.hpp>
#include <limits>
#include <new>
#include <type_traits>

namespace {
using namespace dsp_lab::ui;
bool tracking = false;
std::size_t allocations = 0;
void check(bool value, const char* message) {
    if (!value) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
void rect(const ScalarGeometry& g, double x, double y, double w, double h) {
    check(g.valid && g.rect.x == x && g.rect.y == y &&
          g.rect.width == w && g.rect.height == h, "hand-calculated pixel rectangle");
}
void invalid(const ScalarGeometry& g) {
    check(!g.valid && g.rect.x == 0. && g.rect.y == 0. &&
          g.rect.width == 0. && g.rect.height == 0., "invalid aggregate is all zero");
}
void meter() {
    rect(scalarMeterCapGeometry(0., 0., 1., 5., 100., ScalarDirection::Up, 3.), 0., 99., 5., 3.);
    rect(scalarMeterCapGeometry(.5, 0., 1., 5., 100., ScalarDirection::Up, 3.), 0., 49., 5., 3.);
    rect(scalarMeterCapGeometry(1., 0., 1., 5., 100., ScalarDirection::Up, 3.), 0., -1., 5., 3.);
    rect(scalarMeterCapGeometry(.25, 0., 1., 5., 101., ScalarDirection::Up, 4.), 0., 73., 5., 4.);
    rect(scalarMeterCapGeometry(.25, 0., 1., 5., 101., ScalarDirection::Down, 4.), 0., 23., 5., 4.);
    rect(scalarMeterCapGeometry(.25, 0., 1., 101., 5., ScalarDirection::Left, 4.), 73., 0., 4., 5.);
    rect(scalarMeterCapGeometry(.25, 0., 1., 101., 5., ScalarDirection::Right, 4.), 23., 0., 4., 5.);
    rect(scalarMeterCapGeometry(5., -10., 10., 5., 100., ScalarDirection::Up, 3.), 0., 24., 5., 3.);
    rect(scalarMeterCapGeometry(.25, 0., 1., 5., 100., ScalarDirection::Up, 3., true), 0., 24., 5., 3.);
    const double huge = std::numeric_limits<double>::max();
    rect(scalarMeterCapGeometry(huge, -.5, .5, 5., 100., ScalarDirection::Up, 3.), 0., -1., 5., 3.);
    rect(scalarMeterCapGeometry(-huge, -.5, .5, 5., 100., ScalarDirection::Up, 3.), 0., 99., 5., 3.);
    // Rectangles deliberately overhang; clipping is a separate caller policy.
    rect(scalarMeterCapGeometry(.5, 0., 1., 5., 1., ScalarDirection::Up, 8.), 0., -4., 5., 8.);
}
void bars() {
    rect(scalarColourBarGeometry(0., 9., 104.), 2., 100., 5., 2.);
    rect(scalarColourBarGeometry(.25, 9., 104.), 2., 77., 5., 25.);
    rect(scalarColourBarGeometry(.5, 9., 104.), 2., 52., 5., 50.);
    rect(scalarColourBarGeometry(1., 9., 104.), 2., 2., 5., 100.);
    rect(scalarColourBarGeometry(.259, 9., 104.), 2., 77., 5., 25.);
    rect(scalarColourBarGeometry(-100., 9., 104.), 2., 100., 5., 2.);
    rect(scalarColourBarGeometry(100., 9., 104.), 2., 2., 5., 100.);
    rect(scalarColourBarGeometry(.5, 3., 3.), 2., 0., 0., 2.);
    rect(scalarColourBarGeometry(.5, 9., 3.), 2., 0., 5., 2.);
    rect(scalarColourBarGeometry(0., 5., 100., ScalarDirection::Up, 0., 0.), 0., 100., 5., 0.);
    rect(scalarColourBarGeometry(.5, 11., 103., ScalarDirection::Up, 1., 3.), 1., 52., 9., 50.);
}
void badInputs() {
    for (double bad : {std::numeric_limits<double>::quiet_NaN(),
                       std::numeric_limits<double>::infinity(),
                       -std::numeric_limits<double>::infinity()}) {
        for (std::size_t i = 0; i < 6; ++i) {
            std::array<double, 6> a{{.5, 0., 1., 5., 100., 3.}}; a[i] = bad;
            invalid(scalarMeterCapGeometry(a[0], a[1], a[2], a[3], a[4], ScalarDirection::Up, a[5]));
        }
        for (std::size_t i = 0; i < 5; ++i) {
            std::array<double, 5> a{{.5, 9., 104., 2., 2.}}; a[i] = bad;
            invalid(scalarColourBarGeometry(a[0], a[1], a[2], ScalarDirection::Up, a[3], a[4]));
        }
    }
    for (double bad : {0., -1.}) {
        invalid(scalarMeterCapGeometry(.5, 0., 1., bad, 100., ScalarDirection::Up, 3.));
        invalid(scalarMeterCapGeometry(.5, 0., 1., 5., bad, ScalarDirection::Up, 3.));
        invalid(scalarMeterCapGeometry(.5, 0., 1., 5., 100., ScalarDirection::Up, bad));
        invalid(scalarColourBarGeometry(.5, bad, 104.));
        invalid(scalarColourBarGeometry(.5, 9., bad));
    }
    invalid(scalarMeterCapGeometry(.5, 1., 1., 5., 100., ScalarDirection::Up, 3.));
    invalid(scalarMeterCapGeometry(.5, 1., 0., 5., 100., ScalarDirection::Up, 3.));
    invalid(scalarMeterCapGeometry(.5, -std::numeric_limits<double>::max(),
        std::numeric_limits<double>::max(), 5., 100., ScalarDirection::Up, 3.));
    invalid(scalarMeterCapGeometry(.5, 0., 1., 5., 100., static_cast<ScalarDirection>(99), 3.));
    invalid(scalarColourBarGeometry(.5, 9., 104., ScalarDirection::Up, -1., 2.));
    invalid(scalarColourBarGeometry(.5, 9., 104., ScalarDirection::Up, 2., -1.));
    invalid(scalarColourBarGeometry(.5, 9., 104., ScalarDirection::Down));
    invalid(scalarColourBarGeometry(.5, 9., 104., static_cast<ScalarDirection>(99)));
    invalid(scalarColourBarGeometry(.5, 9., 104., ScalarDirection::Up,
        std::numeric_limits<double>::max(), 2.));
}
void allocationContract() {
    tracking = true;
    void* deliberate = ::operator new(8);
    tracking = false; ::operator delete(deliberate);
    check(allocations == 1, "allocation counter observes its positive control");
    allocations = 0;
    volatile double used = 0.;
    tracking = true;
    for (int i = 0; i < 10000; ++i) {
        const auto cap = scalarMeterCapGeometry(double(i % 1001) / 1000., 0., 1.,
            5., 100., static_cast<ScalarDirection>(unsigned(i) % 4), 3.);
        const auto bar = scalarColourBarGeometry(double(i % 1001) / 1000., 9., 104.);
        used = used + cap.rect.width + bar.rect.height;
    }
    tracking = false;
    check(used > 0. && allocations == 0, "reference calls allocate no memory");
}
} // namespace
#if defined(__GNUC__) || defined(__clang__)
#define DSP_LAB_SCALAR_NOINLINE __attribute__((noinline))
#else
#define DSP_LAB_SCALAR_NOINLINE
#endif
DSP_LAB_SCALAR_NOINLINE void* operator new(std::size_t n) {
    if (tracking) ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
DSP_LAB_SCALAR_NOINLINE void operator delete(void* p) noexcept { std::free(p); }
DSP_LAB_SCALAR_NOINLINE void* operator new[](std::size_t n) { return ::operator new(n); }
DSP_LAB_SCALAR_NOINLINE void operator delete[](void* p) noexcept { ::operator delete(p); }
DSP_LAB_SCALAR_NOINLINE void operator delete(void* p, std::size_t) noexcept { std::free(p); }
DSP_LAB_SCALAR_NOINLINE void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
int main() {
    static_assert(std::is_trivially_copyable<dsp_lab::ui::ScalarGeometry>::value, "plain owned geometry");
    static_assert(noexcept(dsp_lab::ui::scalarColourBarGeometry(.5, 9., 104.)), "no exceptions");
    static_assert(noexcept(dsp_lab::ui::scalarMeterCapGeometry(.5, 0., 1., 5., 100.,
        dsp_lab::ui::ScalarDirection::Up, 3.)), "no exceptions");
    meter(); bars(); badInputs(); allocationContract();
    std::puts("scalar widget geometry contracts passed");
}

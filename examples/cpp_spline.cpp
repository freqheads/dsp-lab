// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_spline.hpp>
#include <cmath>
#include <cstdio>

int main() {
    dsp_lab::runtime::UniformNaturalCubicSpline<16> spline;
    const double knots[] = {0., 1., 0., 2., 1.};
    if (!spline.prepare(knots, 5, 10., .5)) return 1;
    double value = 0., slope = 0.;
    if (!spline.evaluate(10.75, value) || !spline.evaluate(10.75, slope, 1)) return 2;
    std::printf("Natural spline: %zu knots, value %.9g, slope %.9g\n", spline.size(), value, slope);
    if (!std::isfinite(value + slope)) return 3;
    const double sentinel = value;
    if (spline.evaluate(9.99, value) || value != sentinel) return 4;
    // prepare failures invalidate the instance. Prepare an inactive instance
    // when the caller needs to retain a currently published/audible spline.
    if (spline.prepare(nullptr, 5) || spline.valid()) return 5;
    return 0;
}

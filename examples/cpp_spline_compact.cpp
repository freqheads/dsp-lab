// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_spline.hpp>
#include <cfenv>
#include <cstdio>
int main() {
    // Prepare on a thread whose FE_TONEAREST/native precision policy remains
    // in force during all subsequent optional prepare calls.
    if (std::fegetround() != FE_TONEAREST) return 1;
    using Factors = dsp_lab::runtime::UniformNaturalCubicSplineCompactRneFactors<16, double>;
    const Factors factors(Factors::RoundToNearestLifetime{}); // outside processing
    if (!factors.ready()) return 2;
    const double knots[] = {0., 1., 0., 2., 1.};
    dsp_lab::runtime::UniformNaturalCubicSpline<16> spline, ordinary;
    if (!spline.prepareWithCompactRneFactors(factors, knots, 5, 10., .5) ||
        !ordinary.prepare(knots, 5, 10., .5)) return 3;
    for (unsigned order = 0; order <= 2; ++order) {
        double value = 0., expected = 0.;
        if (!spline.evaluate(10.75, value, order) ||
            !ordinary.evaluate(10.75, expected, order) || value != expected) return 4;
    }
    std::printf("Compact RNE spline: %zu knots, tail %zu\n", spline.size(), factors.tailIndex());
}

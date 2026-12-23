// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_lpc_conditioning.hpp>
#include <cmath>
#include <cstdio>

int main() {
    namespace rt = dsp_lab::runtime;
    // A conjugate-pole model with radius .99 and angle .2 radians/sample.
    rt::LpcModel source;
    source.valid = true; source.order = 2; source.predictionError = .125;
    source.a[1] = -2. * .99 * std::cos(.2);
    source.a[2] = .99 * .99;
    rt::LpcModel expanded;
    // The caller chooses a dimensionless pole-radius scale. No Hz/sample-rate
    // mapping, gain normalization, or consumer quality target is implicit.
    if (!rt::expandLpcBandwidth(source, .97, expanded)) return 1;
    std::printf("Expanded LPC order %zu; a1 %.9g; a2 %.9g; original fit error %.9g\n",
                expanded.order, expanded.a[1], expanded.a[2], expanded.predictionError);
    return expanded.predictionError == source.predictionError ? 0 : 2;
}

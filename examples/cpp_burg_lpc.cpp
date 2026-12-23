// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_burg_lpc.hpp>
#include <array>
#include <cmath>
#include <cstdio>

int main() {
    namespace rt = dsp_lab::runtime;
    constexpr std::size_t count = 512;
    std::array<double, count> past{};
    unsigned state = 43;
    for (std::size_t i = 0; i < count; ++i) {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        past[i] = .1 * std::sin(.11 * i) + .03 * (double(state) / 4294967296. - .5);
    }
    // Own once, reuse for every fit; no heap or setup is required. Here the
    // supplied chronological samples have no window and no mean subtraction.
    rt::BurgLpcScratch<count> scratch;
    rt::LpcModel model;
    rt::BurgLpcDiagnostics diagnostics;
    if (!rt::analyzeBurgLpc(past.data(), past.size(), 8, .995, scratch, model, &diagnostics)) return 1;
    std::printf("Burg LPC order %zu; a1 %.6g; recursion variance %.6g; clipped stages %zu\n",
                model.order, model.a[1], model.predictionError, diagnostics.clippedStages);
    // Existing current-model inverse evaluation accepts the same coefficient
    // convention. No error-derived gain or normalization is applied.
    std::array<double, 9> newestFirst{};
    for (std::size_t k = 0; k < newestFirst.size(); ++k) newestFirst[k] = past[count - 1 - k];
    double residual = 0.;
    return rt::evaluateLpcInverse(newestFirst.data(), newestFirst.size(), model, residual) ? 0 : 2;
}

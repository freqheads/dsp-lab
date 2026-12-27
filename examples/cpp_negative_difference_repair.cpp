// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <cmath>
#include <cstddef>
#include <vector>

int main() {
    namespace rt = dsp_lab::runtime;
    using Tracker = rt::NeumaierRollingYin<rt::RollingYinBackend::scalar,
        rt::RollingYinLagUpdate::deferred8>;
    Tracker tracker;
    rt::RollingYinConfig config;
    config.sampleRate = 44100.;       // Hz
    config.minHz = 80.;
    config.maxHz = 1000.;
    config.windowSamples = 128;      // Exact comparison pairs per lag.
    config.estimateCadence = 32;     // Accepted input samples per estimate.
    tracker.prepare(config);        // Setup: may allocate/throw.
    std::vector<rt::RollingYinLiteralLagRepair> scratch(tracker.maximumLag() + 1);
    rt::RollingYinNegativeDifferenceStatistics statistics;
    // Caller choice: at most two entire lag windows of pair reconstruction.
    // This does not bound all O(maxLag + W) preflight/normalization work.
    const std::size_t pairBudget = 2 * config.windowSamples;
    const auto policy = rt::RollingYinNegativeDifferencePolicy::literalWindowRecompute;
    for (std::size_t n = 0; n < 4096; ++n) {
        const double sample = .2 * std::sin(6.283185307179586 * 220. * n / config.sampleRate);
        auto result = tracker.push(sample);
        if (result.updated && !result.voiced)
            result = tracker.applyNegativeDifferencePolicy(policy, statistics,
                scratch.data(), scratch.size(), pairBudget);
        // Consume result here. A repair is allowed to remain unvoiced.
        if (!std::isfinite(result.frequencyHz)) return 1;
    }
    tracker.reset();                // Retains storage; clears analysis state.
    statistics = {};                // Counters are independently caller owned.
}

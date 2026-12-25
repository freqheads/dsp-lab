// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>

int main() {
    namespace rt = dsp_lab::runtime;
    // Keep the consumer's masked-trap, rounding, contraction and denormal
    // policy stable. The tracker does not inspect or change that environment.
    if (std::fegetround() != FE_TONEAREST) return 2;
    using Tracker = rt::NeumaierRollingYin<
        rt::RollingYinBackend::neon4SoA, rt::RollingYinLagUpdate::deferred8,
        rt::RollingYinStartupLagUpdate::deferred8>;
    Tracker tracker;
    rt::RollingYinConfig config;
    config.sampleRate = 48000.;
    config.minHz = 65.; config.maxHz = 1000.;
    config.windowSamples = 768; config.estimateCadence = 32;
    tracker.prepare(config); // Allocation and preparation precede processing.
    std::uint64_t firstReady = 0;
    for (std::size_t n = 0; n < 4096; ++n) {
        const double sample = .125 * std::sin(6.2831853071795864769 * 220. * double(n) / config.sampleRate);
        const auto result = tracker.push(sample);
        if (result.ready && !firstReady) firstReady = result.samplesSeen;
    }
    const auto result = tracker.result();
    std::cout << "{\"required_history_samples\":" << tracker.requiredHistorySamples()
              << ",\"first_ready_sample\":" << firstReady << ",\"samples_seen\":" << result.samplesSeen
              << ",\"voiced\":" << (result.voiced ? "true" : "false")
              << ",\"frequency_hz\":" << result.frequencyHz << "}\n";
    tracker.reset(); // Retains allocation; discards all observed history.
    return result.ready && result.voiced ? 0 : 1;
}

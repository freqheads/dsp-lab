// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <cmath>
#include <cstdio>

int main() {
    namespace rt = dsp_lab::runtime;
    using Tracker = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4SoATwoSumInterleaved4,
        rt::RollingYinLagUpdate::deferred8, rt::RollingYinStartupLagUpdate::deferred8>;
    Tracker tracker;
    rt::RollingYinConfig config;
    config.sampleRate = 44100.; config.minHz = 65.; config.maxHz = 1000.;
    config.windowSamples = 704; config.estimateCadence = 29;
    tracker.prepare(config);
    std::size_t firstReady = 0;
    for (std::size_t block = 0; block < 32; ++block)
        for (std::size_t i = 0; i < 128; ++i) {
            const auto frame = block * 128 + i;
            const auto result = tracker.push(.125 * std::sin(.031 * double(frame)));
            if (result.ready && !firstReady) firstReady = result.samplesSeen;
        }
    std::printf("{\"requested_replay\":%d,\"compiled_replay\":%d,\"first_ready\":%zu,\"required_history\":%zu,\"maximum_pending\":%zu}\n",
        int(Tracker::requestedReplayOrder), int(Tracker::compiledReplayOrder()),
        firstReady, tracker.requiredHistorySamples(), Tracker::maximumPendingSamples);
    return firstReady == tracker.requiredHistorySamples() ? 0 : 1;
}

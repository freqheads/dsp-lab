// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_blocked_yin.hpp>
#include <cfenv>
#include <cmath>
#include <cstdio>

namespace {
// Keep the standalone demonstration in masked RNE and restore its caller.
struct FloatingEnvironment {
    std::fenv_t saved{};
    bool active = false, ready = false;
    FloatingEnvironment() noexcept {
        active = std::feholdexcept(&saved) == 0;
        ready = active && std::fesetround(FE_TONEAREST) == 0;
    }
    bool restore() noexcept {
        if (!active) return false;
        const bool restored = std::fesetenv(&saved) == 0;
        if (restored) active = false;
        return restored;
    }
    ~FloatingEnvironment() { if (active) std::fesetenv(&saved); }
};
}

int main() {
    FloatingEnvironment environment;
    if (!environment.ready) return 2;
    namespace rt = dsp_lab::runtime;
    using Tracker = rt::experimental::BlockedRollingYin8;
    rt::RollingYinConfig config;
    config.sampleRate = 256.; config.minHz = 4.; config.maxHz = 32.;
    config.windowSamples = 256; config.estimateCadence = 7;
    Tracker tracker;
    tracker.prepare(config); // Setup owns all history and accumulator storage.
    std::size_t firstReady = 0, estimates = 0;
    for (std::size_t n = 0; n < 1024; ++n) {
        const int phase = static_cast<int>(n % 16);
        const int level = phase <= 8 ? phase : 16 - phase;
        // A generic 16-sample triangle with exactly representable dyadic levels.
        const double sample = static_cast<double>(level - 4) / 4.;
        const auto result = tracker.push(sample);
        if (result.ready && !firstReady) firstReady = result.samplesSeen;
        if (result.updated) ++estimates;
    }
    const auto result = tracker.result();
    const auto required = tracker.requiredHistorySamples();
    const long long period = std::isfinite(result.periodSamples)
        ? std::llround(result.periodSamples) : 0;
    const bool passed = firstReady == 321 && required == 321 && estimates == 101
        && result.samplesSeen == 1024 && result.ready && result.voiced && period == 16;
    const bool restored = environment.restore();
    // Readiness is analysis history, separate from any consumer audio latency.
    std::printf("{\"schema\":\"dsp-lab-blocked-yin-example-v1\",\"passed\":%s,"
                "\"sample_rate\":256,\"pushes\":1024,\"required_history\":%zu,"
                "\"first_ready\":%zu,\"estimates\":%zu,\"ready\":%s,\"voiced\":%s,"
                "\"rounded_period\":%lld,\"block_size\":%zu,"
                "\"preserves_accumulator_sequence\":%s,\"compiled_lanes\":%u,"
                "\"caller_environment_restored\":%s}\n",
                passed && restored ? "true" : "false", required, firstReady, estimates,
                result.ready ? "true" : "false", result.voiced ? "true" : "false", period,
                Tracker::blockSize, Tracker::preservesAccumulatorSequence ? "true" : "false",
                Tracker::compiledLaneCount(), restored ? "true" : "false");
    return passed && restored ? 0 : 1;
}
